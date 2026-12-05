#include "wayfireipc.h"

#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QtEndian>

namespace {
// Wayfire отбрасывает сообщения длиннее 1 МиБ (MAX_MESSAGE_LEN в plugins/ipc/ipc.cpp).
constexpr quint32 kMaxMessageLen = 1u << 20;
constexpr int kHeaderLen = 4;
constexpr int kReconnectIntervalMs = 2000;
constexpr int kRefreshIntervalMs = 2500;

QStringList jsonToStringList(const QJsonValue &value)
{
    QStringList result;
    const QJsonArray array = value.toArray();
    for (const QJsonValue &item : array) {
        if (item.isString()) result.append(item.toString());
    }
    return result;
}
} // namespace

WayfireIpc::WayfireIpc(QObject *parent)
    : QObject(parent)
{
    m_reconnectTimer.setSingleShot(true);
    m_reconnectTimer.setInterval(kReconnectIntervalMs);
    connect(&m_reconnectTimer, &QTimer::timeout, this, &WayfireIpc::connectToServer);

    m_refreshTimer.setInterval(kRefreshIntervalMs);
    connect(&m_refreshTimer, &QTimer::timeout, this, [this] {
        // Страховка от пропущенных событий и от смены раскладки, пока задача
        // не получала фокус: композитор — единственный источник истины.
        if (isConnected()) requestKeyboardState();
    });

    connect(&m_socket, &QLocalSocket::connected, this, [this] {
        m_reconnectTimer.stop();
        m_buffer.clear();
        m_watching = false;
        m_methodErrorLogged = false;

        QJsonObject watchData;
        watchData.insert(QStringLiteral("events"),
                         QJsonArray{ QStringLiteral("keyboard-modifier-state-changed") });
        sendRequest(QStringLiteral("window-rules/events/watch"), watchData);
        m_watching = true;
        requestKeyboardState();
        emit connectionChanged(true);
    });

    connect(&m_socket, &QLocalSocket::disconnected, this, [this] {
        m_watching = false;
        m_buffer.clear();
        emit connectionChanged(false);
        scheduleReconnect();
    });

    connect(&m_socket, &QLocalSocket::readyRead, this, &WayfireIpc::processIncoming);

    connect(&m_socket, &QLocalSocket::errorOccurred, this,
            [this](QLocalSocket::LocalSocketError) {
                if (!m_started) return;
                if (m_socket.state() == QLocalSocket::UnconnectedState
                    || m_socket.state() == QLocalSocket::ClosingState) {
                    scheduleReconnect();
                }
            });
}

WayfireIpc::~WayfireIpc()
{
    stop();
}

void WayfireIpc::start()
{
    if (m_started) {
        if (m_socket.state() == QLocalSocket::UnconnectedState && !m_reconnectTimer.isActive())
            connectToServer();
        return;
    }
    m_started = true;
    connectToServer();
    m_refreshTimer.start();
}

void WayfireIpc::stop()
{
    m_started = false;
    m_reconnectTimer.stop();
    m_refreshTimer.stop();
    if (m_socket.state() != QLocalSocket::UnconnectedState)
        m_socket.abort();
    m_buffer.clear();
    m_watching = false;
}

bool WayfireIpc::isConnected() const
{
    return m_socket.state() == QLocalSocket::ConnectedState;
}

QString WayfireIpc::socketPathFromEnv(const QString &wayfireSocketEnv)
{
    const QString path = wayfireSocketEnv.trimmed();
    return path;
}

QString WayfireIpc::deriveSocketPath(const QString &wayfireSocketEnv,
                                     const QString &privateSocketEnv,
                                     const QString &runtimeDir,
                                     const QString &waylandDisplay)
{
    const QString envPath = socketPathFromEnv(wayfireSocketEnv);
    if (!envPath.isEmpty()) return envPath;

    // Wayfire 0.11 публикует сокет в $XDG_RUNTIME_DIR и экспортирует
    // WAYFIRE_SOCKET после инициализации плагина ipc. Команды [autostart]
    // могут стартовать раньше, поэтому путь можно восстановить по WAYLAND_DISPLAY.
    const QString privatePath = privateSocketEnv.trimmed();
    if (!privatePath.isEmpty()) return privatePath;

    const QString runtime = runtimeDir.trimmed();
    const QString display = waylandDisplay.trimmed();
    if (!runtime.isEmpty() && !display.isEmpty())
        return runtime + QStringLiteral("/wayfire-") + display + QStringLiteral("-.socket");
    return {};
}

QString WayfireIpc::socketPath() const
{
    return deriveSocketPath(qEnvironmentVariable("WAYFIRE_SOCKET"),
                            qEnvironmentVariable("_WAYFIRE_SOCKET"),
                            qEnvironmentVariable("XDG_RUNTIME_DIR"),
                            qEnvironmentVariable("WAYLAND_DISPLAY"));
}

void WayfireIpc::connectToServer()
{
    if (!m_started) return;
    if (m_socket.state() != QLocalSocket::UnconnectedState)
        m_socket.abort();

    const QString path = socketPath();
    if (path.isEmpty()) {
        // IPC-плагин не включён или сокет ещё не объявлен — попробуем позже.
        scheduleReconnect();
        return;
    }

    m_buffer.clear();
    m_watching = false;
    m_socket.connectToServer(path);
}

void WayfireIpc::scheduleReconnect()
{
    if (!m_started) return;
    if (!m_reconnectTimer.isActive())
        m_reconnectTimer.start();
}

QByteArray WayfireIpc::frameMessage(const QByteArray &payload)
{
    QByteArray frame;
    frame.resize(kHeaderLen);
    qToLittleEndian<quint32>(static_cast<quint32>(payload.size()),
                             reinterpret_cast<uchar *>(frame.data()));
    frame.append(payload);
    return frame;
}

QByteArray WayfireIpc::encodeRequest(const QString &method, const QJsonObject &data)
{
    QJsonObject request;
    request.insert(QStringLiteral("method"), method);
    request.insert(QStringLiteral("data"), data);
    return frameMessage(QJsonDocument(request).toJson(QJsonDocument::Compact));
}

WayfireIpc::MessageStatus WayfireIpc::takeMessage(QByteArray &buffer, QJsonObject *message)
{
    if (message) *message = QJsonObject();
    if (buffer.size() < kHeaderLen) return MessageStatus::Incomplete;

    const quint32 len = qFromLittleEndian<quint32>(
        reinterpret_cast<const uchar *>(buffer.constData()));
    if (len > kMaxMessageLen) {
        buffer.clear();
        return MessageStatus::Malformed;
    }
    if (static_cast<quint32>(buffer.size() - kHeaderLen) < len)
        return MessageStatus::Incomplete;

    const QByteArray payload = buffer.mid(kHeaderLen, static_cast<int>(len));
    buffer.remove(0, kHeaderLen + static_cast<int>(len));

    QJsonParseError error {};
    const QJsonDocument doc = QJsonDocument::fromJson(payload, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return MessageStatus::Malformed;

    if (message) *message = doc.object();
    return MessageStatus::Ok;
}

WayfireIpc::KeyboardState WayfireIpc::parseKeyboardState(const QJsonObject &message)
{
    KeyboardState state;
    QJsonObject payload = message;
    if (message.value(QStringLiteral("state")).isObject())
        payload = message.value(QStringLiteral("state")).toObject();

    state.layout = payload.value(QStringLiteral("layout")).toString();
    state.layoutIndex = payload.value(QStringLiteral("layout-index")).toInt(-1);
    state.possibleLayouts = jsonToStringList(payload.value(QStringLiteral("possible-layouts")));
    // "unknown" Wayfire отдаёт, когда активной клавиатуры ещё нет. Это не
    // раскладка, иначе индикатор показал бы "UN" вместо прежнего значения.
    const bool knownLayout = !state.layout.isEmpty()
        && state.layout.compare(QLatin1String("unknown"), Qt::CaseInsensitive) != 0;
    state.valid = state.layoutIndex >= 0 || knownLayout;
    return state;
}

void WayfireIpc::sendRequest(const QString &method, const QJsonObject &data)
{
    if (m_socket.state() != QLocalSocket::ConnectedState) return;
    m_socket.write(encodeRequest(method, data));
}

void WayfireIpc::requestKeyboardState()
{
    sendRequest(QStringLiteral("wayfire/get-keyboard-state"));
}

void WayfireIpc::setKeyboardLayout(int index)
{
    if (index < 0) return;
    QJsonObject data;
    data.insert(QStringLiteral("layout-index"), index);
    sendRequest(QStringLiteral("wayfire/set-keyboard-state"), data);
}

void WayfireIpc::processIncoming()
{
    m_buffer.append(m_socket.readAll());
    while (!m_buffer.isEmpty()) {
        QJsonObject message;
        const MessageStatus status = takeMessage(m_buffer, &message);
        if (status == MessageStatus::Ok) {
            handleMessage(message);
        } else if (status == MessageStatus::Incomplete) {
            break;
        }
        // Malformed: кадр уже отброшен, пробуем разобрать следующий.
    }
}

void WayfireIpc::handleMessage(const QJsonObject &message)
{
    if (message.contains(QStringLiteral("event"))) {
        const QString event = message.value(QStringLiteral("event")).toString();
        if (event == QLatin1String("keyboard-modifier-state-changed")) {
            const KeyboardState state = parseKeyboardState(message);
            if (state.valid) updateState(state);
        }
        return;
    }

    if (message.contains(QStringLiteral("error"))) {
        if (!m_methodErrorLogged) {
            m_methodErrorLogged = true;
            qWarning() << "tessera: Wayfire IPC error:" << message.value(QStringLiteral("error")).toString();
        }
        return;
    }

    // Ответ на wayfire/get-keyboard-state: сам объект состояния.
    const KeyboardState state = parseKeyboardState(message);
    if (state.valid) updateState(state);
}

void WayfireIpc::updateState(const KeyboardState &state)
{
    if (state == m_state) return;
    m_state = state;
    emit keyboardStateChanged(m_state.layoutIndex, m_state.layout, m_state.possibleLayouts);
}
