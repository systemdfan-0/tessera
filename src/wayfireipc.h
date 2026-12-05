#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QLocalSocket>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

// Асинхронный клиент IPC Wayfire (0.11): сокет из $WAYFIRE_SOCKET.
// Протокол: 4 байта длины (little-endian) + JSON {"method": ..., "data": ...}.
// Используется для чтения и смены раскладки клавиатуры на уровне композитора,
// потому что Wayland отдаёт wl_keyboard.modifiers только сфокусированной поверхности.
class WayfireIpc : public QObject
{
    Q_OBJECT
public:
    struct KeyboardState {
        bool valid = false;
        int layoutIndex = -1;
        QString layout;
        QStringList possibleLayouts;

        bool operator==(const KeyboardState &other) const
        {
            return valid == other.valid && layoutIndex == other.layoutIndex
                && layout == other.layout && possibleLayouts == other.possibleLayouts;
        }
        bool operator!=(const KeyboardState &other) const { return !(*this == other); }
    };

    enum class MessageStatus {
        Incomplete, // заголовок/полезная нагрузка ещё не пришли целиком
        Ok,
        Malformed   // кадр отброшен: битый JSON или недопустимая длина
    };

    explicit WayfireIpc(QObject *parent = nullptr);
    ~WayfireIpc() override;

    void start();
    void stop();
    bool isConnected() const;
    KeyboardState state() const { return m_state; }

    void requestKeyboardState();
    void setKeyboardLayout(int index);

    QString socketPath() const;

    // Чистые функции для модульных тестов
    static QByteArray frameMessage(const QByteArray &payload);
    static QByteArray encodeRequest(const QString &method, const QJsonObject &data = {});
    static MessageStatus takeMessage(QByteArray &buffer, QJsonObject *message);
    static KeyboardState parseKeyboardState(const QJsonObject &message);
    static QString socketPathFromEnv(const QString &wayfireSocketEnv);
    // Полный путь: $WAYFIRE_SOCKET, затем $__WAYFIRE_SOCKET (внутренняя переменная
    // композитора), затем стандартный путь Wayfire 0.11:
    // $XDG_RUNTIME_DIR/wayfire-<WAYLAND_DISPLAY>-.socket.
    static QString deriveSocketPath(const QString &wayfireSocketEnv,
                                    const QString &privateSocketEnv,
                                    const QString &runtimeDir,
                                    const QString &waylandDisplay);

signals:
    void connectionChanged(bool connected);
    void keyboardStateChanged(int layoutIndex, const QString &layout,
                             const QStringList &possibleLayouts);

private:
    void connectToServer();
    void scheduleReconnect();
    void sendRequest(const QString &method, const QJsonObject &data = {});
    void processIncoming();
    void handleMessage(const QJsonObject &message);
    void updateState(const KeyboardState &state);

    QLocalSocket m_socket;
    QByteArray m_buffer;
    QTimer m_reconnectTimer;
    QTimer m_refreshTimer;
    KeyboardState m_state;
    bool m_started = false;
    bool m_watching = false;
    bool m_methodErrorLogged = false;
};
