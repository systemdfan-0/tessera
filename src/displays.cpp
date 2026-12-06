#include "displays.h"
#include "inifile.h"
#include "inputsettings.h"
#include "wayfireconfig.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QSaveFile>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace {

double normalizedRefreshHz(double value)
{
    // wlr-randr 0.5 печатает частоту в герцах (60.000000). Старые сборки
    // и некоторые фикстуры используют миллигерцы — принимаем оба варианта.
    if (value > 1000.0)
        return value / 1000.0;
    return value;
}

QString trimmedString(const QJsonValue &value)
{
    return value.isString() ? value.toString().trimmed() : QString();
}

QString outputDescription(const QJsonObject &object)
{
    QString description = trimmedString(object.value(QStringLiteral("description")));
    if (!description.isEmpty())
        return description;

    QStringList parts;
    const QString make = trimmedString(object.value(QStringLiteral("make")));
    const QString model = trimmedString(object.value(QStringLiteral("model")));
    if (!make.isEmpty()) parts.append(make);
    if (!model.isEmpty()) parts.append(model);
    return parts.join(QLatin1Char(' '));
}

} // namespace

Displays::Displays(QObject *parent)
    : QObject(parent)
{
    m_revertTimer.setInterval(1000);
    connect(&m_revertTimer, &QTimer::timeout, this, [this] {
        if (!m_pendingRevert) {
            m_revertTimer.stop();
            return;
        }
        --m_revertSecondsLeft;
        if (m_revertSecondsLeft <= 0) {
            revert();
            return;
        }
        emit changed();
    });

    refresh();
}

Displays::~Displays()
{
    if (m_process) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(1000);
        delete m_process;
        m_process = nullptr;
    }
}

QVariantList Displays::normalizeModes(const QVariantList &modes)
{
    QList<QVariantMap> unique;
    QSet<QString> seen;

    for (const QVariant &entry : modes) {
        const QVariantMap source = entry.toMap();
        const int width = source.value(QStringLiteral("width")).toInt();
        const int height = source.value(QStringLiteral("height")).toInt();
        if (width <= 0 || height <= 0)
            continue;

        const double hz = normalizedRefreshHz(source.value(QStringLiteral("refresh")).toDouble());
        const int mhz = refreshMilliHz(hz);
        const QString key = QStringLiteral("%1x%2@%3").arg(width).arg(height).arg(mhz);
        if (seen.contains(key))
            continue;
        seen.insert(key);

        QVariantMap mode;
        mode.insert(QStringLiteral("width"), width);
        mode.insert(QStringLiteral("height"), height);
        mode.insert(QStringLiteral("refresh"), hz);
        mode.insert(QStringLiteral("refreshMhz"), mhz);
        mode.insert(QStringLiteral("preferred"), source.value(QStringLiteral("preferred")).toBool());
        mode.insert(QStringLiteral("current"), source.value(QStringLiteral("current")).toBool());
        unique.append(mode);
    }

    std::sort(unique.begin(), unique.end(), [](const QVariantMap &a, const QVariantMap &b) {
        const int aw = a.value(QStringLiteral("width")).toInt();
        const int bw = b.value(QStringLiteral("width")).toInt();
        if (aw != bw)
            return aw > bw;
        const int ah = a.value(QStringLiteral("height")).toInt();
        const int bh = b.value(QStringLiteral("height")).toInt();
        if (ah != bh)
            return ah > bh;
        return a.value(QStringLiteral("refresh")).toDouble()
            > b.value(QStringLiteral("refresh")).toDouble();
    });

    QVariantList result;
    result.reserve(unique.size());
    for (const QVariantMap &mode : unique)
        result.append(mode);
    return result;
}

QVariantList Displays::parseOutputs(const QByteArray &json, bool *ok)
{
    if (ok) *ok = false;

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray())
        return {};

    QVariantList outputs;
    const QJsonArray array = document.array();
    for (const QJsonValue &value : array) {
        if (!value.isObject())
            continue;
        const QJsonObject object = value.toObject();

        const QString name = trimmedString(object.value(QStringLiteral("name")));
        if (name.isEmpty())
            continue;

        QVariantMap output;
        output.insert(QStringLiteral("name"), name);
        output.insert(QStringLiteral("description"), outputDescription(object));
        output.insert(QStringLiteral("make"), trimmedString(object.value(QStringLiteral("make"))));
        output.insert(QStringLiteral("model"), trimmedString(object.value(QStringLiteral("model"))));
        output.insert(QStringLiteral("enabled"), object.value(QStringLiteral("enabled")).toBool(false));

        QVariantList rawModes;
        const QJsonArray jsonModes = object.value(QStringLiteral("modes")).toArray();
        rawModes.reserve(jsonModes.size());
        for (const QJsonValue &modeValue : jsonModes) {
            if (!modeValue.isObject())
                continue;
            const QJsonObject modeObject = modeValue.toObject();
            QVariantMap mode;
            mode.insert(QStringLiteral("width"), modeObject.value(QStringLiteral("width")).toInt());
            mode.insert(QStringLiteral("height"), modeObject.value(QStringLiteral("height")).toInt());
            mode.insert(QStringLiteral("refresh"), modeObject.value(QStringLiteral("refresh")).toDouble());
            mode.insert(QStringLiteral("preferred"), modeObject.value(QStringLiteral("preferred")).toBool(false));
            mode.insert(QStringLiteral("current"), modeObject.value(QStringLiteral("current")).toBool(false));
            rawModes.append(mode);
        }

        const QVariantList modes = normalizeModes(rawModes);
        output.insert(QStringLiteral("modes"), modes);

        QVariantMap current;
        for (const QVariant &modeValue : modes) {
            const QVariantMap mode = modeValue.toMap();
            if (mode.value(QStringLiteral("current")).toBool()) {
                current = mode;
                break;
            }
        }

        // Совместимость с вариантом JSON, где текущий режим вынесен в
        // отдельный объект current_mode (а не помечен внутри modes).
        if (current.isEmpty()) {
            const QJsonObject currentObject = object.value(QStringLiteral("current_mode")).toObject();
            const int width = currentObject.value(QStringLiteral("width")).toInt();
            const int height = currentObject.value(QStringLiteral("height")).toInt();
            if (width > 0 && height > 0) {
                const double hz = normalizedRefreshHz(
                    currentObject.value(QStringLiteral("refresh")).toDouble());
                for (const QVariant &modeValue : modes) {
                    const QVariantMap mode = modeValue.toMap();
                    if (mode.value(QStringLiteral("width")).toInt() == width
                        && mode.value(QStringLiteral("height")).toInt() == height
                        && qAbs(mode.value(QStringLiteral("refresh")).toDouble() - hz) < 0.01) {
                        current = mode;
                        break;
                    }
                }
                if (current.isEmpty()) {
                    current.insert(QStringLiteral("width"), width);
                    current.insert(QStringLiteral("height"), height);
                    current.insert(QStringLiteral("refresh"), hz);
                    current.insert(QStringLiteral("refreshMhz"), refreshMilliHz(hz));
                    current.insert(QStringLiteral("preferred"),
                                   currentObject.value(QStringLiteral("preferred")).toBool(false));
                    current.insert(QStringLiteral("current"), true);
                }
            }
        }
        output.insert(QStringLiteral("current"), current);

        double scale = object.value(QStringLiteral("scale")).toDouble(1.0);
        if (!(scale > 0.0))
            scale = 1.0;
        output.insert(QStringLiteral("scale"), scale);

        QString transform = trimmedString(object.value(QStringLiteral("transform")));
        if (transform.isEmpty())
            transform = QStringLiteral("normal");
        output.insert(QStringLiteral("transform"), transform);

        if (object.contains(QStringLiteral("adaptive_sync"))) {
            output.insert(QStringLiteral("adaptiveSync"),
                          object.value(QStringLiteral("adaptive_sync")).toBool());
        }

        outputs.append(output);
    }

    if (ok) *ok = true;
    return outputs;
}

QString Displays::formatRefresh(double hz)
{
    if (!(hz > 0.0) || !std::isfinite(hz))
        return QStringLiteral("—");

    const double rounded = std::round(hz * 100.0) / 100.0;
    QString number = QString::number(rounded, 'f', 2);
    while (number.endsWith(QLatin1Char('0')))
        number.chop(1);
    if (number.endsWith(QLatin1Char('.')))
        number.chop(1);
    number.replace(QLatin1Char('.'), QLatin1Char(','));
    return number + QStringLiteral(" Гц");
}

int Displays::refreshMilliHz(double hz)
{
    if (!std::isfinite(hz) || hz <= 0.0)
        return 0;
    return static_cast<int>(std::lround(hz * 1000.0));
}

QString Displays::modeArgument(int width, int height, double refreshHz)
{
    QString mode = QStringLiteral("%1x%2").arg(width).arg(height);
    const int mhz = refreshMilliHz(refreshHz);
    if (mhz <= 0)
        return mode;

    const int whole = mhz / 1000;
    const int fraction = mhz % 1000;
    if (fraction == 0)
        return mode + QStringLiteral("@%1").arg(whole);

    QString fractionText = QString::number(fraction).rightJustified(3, QLatin1Char('0'));
    while (fractionText.endsWith(QLatin1Char('0')))
        fractionText.chop(1);
    return mode + QStringLiteral("@%1.%2").arg(whole).arg(fractionText);
}

QString Displays::wayfireTransform(const QString &wlrTransform)
{
    const QString value = wlrTransform.trimmed();
    static const QHash<QString, QString> mapping = {
        { QStringLiteral("normal"), QStringLiteral("normal") },
        { QStringLiteral("90"), QStringLiteral("90") },
        { QStringLiteral("180"), QStringLiteral("180") },
        { QStringLiteral("270"), QStringLiteral("270") },
        { QStringLiteral("flipped"), QStringLiteral("flipped") },
        { QStringLiteral("flipped-90"), QStringLiteral("90_flipped") },
        { QStringLiteral("flipped-180"), QStringLiteral("180_flipped") },
        { QStringLiteral("flipped-270"), QStringLiteral("270_flipped") },
    };
    if (mapping.contains(value))
        return mapping.value(value);
    if (value == QLatin1String("90_flipped") || value == QLatin1String("180_flipped")
        || value == QLatin1String("270_flipped")) {
        return value;
    }
    return QStringLiteral("normal");
}

QString Displays::wlrTransform(const QString &wayfireTransform)
{
    const QString value = wayfireTransform.trimmed();
    static const QHash<QString, QString> mapping = {
        { QStringLiteral("normal"), QStringLiteral("normal") },
        { QStringLiteral("90"), QStringLiteral("90") },
        { QStringLiteral("180"), QStringLiteral("180") },
        { QStringLiteral("270"), QStringLiteral("270") },
        { QStringLiteral("flipped"), QStringLiteral("flipped") },
        { QStringLiteral("90_flipped"), QStringLiteral("flipped-90") },
        { QStringLiteral("180_flipped"), QStringLiteral("flipped-180") },
        { QStringLiteral("270_flipped"), QStringLiteral("flipped-270") },
    };
    if (mapping.contains(value))
        return mapping.value(value);
    if (value == QLatin1String("flipped-90") || value == QLatin1String("flipped-180")
        || value == QLatin1String("flipped-270")) {
        return value;
    }
    return QStringLiteral("normal");
}

QString Displays::updateWayfireOutputSection(const QString &existingIni,
                                             const QString &outputName,
                                             int width, int height,
                                             double refreshHz, double scale,
                                             const QString &transform)
{
    if (outputName.trimmed().isEmpty())
        return existingIni;

    const int mhz = refreshMilliHz(refreshHz);
    const QString mode = QStringLiteral("%1x%2@%3").arg(width).arg(height).arg(mhz);
    QString scaleText = QString::number(scale > 0.0 ? scale : 1.0, 'g', 6);

    // Переиспользуем общий INI-редактор: он сохраняет комментарии,
    // дубликаты секций и переводы строк.
    return IniFile::updateSection(
        existingIni,
        QStringLiteral("output:%1").arg(outputName),
        {
            { QStringLiteral("mode"), mode },
            { QStringLiteral("scale"), scaleText },
            { QStringLiteral("transform"), wayfireTransform(transform) },
        });
}

QVariantMap Displays::findOutput(const QString &name) const
{
    for (const QVariant &entry : m_outputs) {
        const QVariantMap output = entry.toMap();
        if (output.value(QStringLiteral("name")).toString() == name)
            return output;
    }
    return {};
}

void Displays::refresh()
{
    startRefresh();
}

void Displays::startRefresh()
{
    if (m_process) {
        m_refreshQueued = true;
        return;
    }
    startProcess({ QStringLiteral("--json") }, Action::Refresh);
}

void Displays::startProcess(const QStringList &args, Action action)
{
    if (m_process) {
        if (action == Action::Refresh)
            m_refreshQueued = true;
        return;
    }

    auto *process = new QProcess(this);
    m_process = process;
    m_action = action;
    m_busy = true;

    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart && m_process == process) {
            finishProcess(process, -1, QProcess::CrashExit,
                          QStringLiteral("wlr-randr не найден"));
        }
    });
    connect(process, &QProcess::finished, this,
            [this, process](int exitCode, QProcess::ExitStatus status) {
        finishProcess(process, exitCode, status);
    });

    emit changed();
    process->start(QStringLiteral("wlr-randr"), args);
}

void Displays::finishProcess(QProcess *process, int exitCode, QProcess::ExitStatus status,
                             const QString &startError)
{
    if (m_process != process)
        return;

    const QByteArray out = process->readAllStandardOutput();
    const QByteArray err = process->readAllStandardError();

    m_process = nullptr;
    process->deleteLater();

    const Action action = m_action;
    m_action = Action::None;
    m_busy = false;

    const bool queuedRefresh = m_refreshQueued;
    m_refreshQueued = false;
    const bool queuedRevert = m_revertQueued;
    m_revertQueued = false;

    // «Вернуть» нажали, пока ещё шёл refresh/apply: выполняем откат сразу
    // после завершения текущей команды, не теряя запомненное состояние.
    if (queuedRevert && action != Action::Revert) {
        if (!m_savedState.isEmpty())
            startRevertCommand();
        else
            startRefresh();
        return;
    }

    handleResult(action, exitCode, status, out, err, startError);

    if (queuedRefresh && !m_process)
        startRefresh();
}

void Displays::handleResult(Action action, int exitCode, QProcess::ExitStatus status,
                            const QByteArray &out, const QByteArray &err,
                            const QString &startError)
{
    const bool failed = !startError.isEmpty() || status != QProcess::NormalExit || exitCode != 0;
    const QString stderrText = QString::fromUtf8(err).trimmed();

    if (action == Action::Refresh) {
        if (failed) {
            m_available = false;
            // Отсутствие wlr-randr или протокола wlr-output-management —
            // ожидаемая ситуация: страница показывает подсказку, а не сырой stderr.
            const bool expectedUnavailable = !startError.isEmpty()
                || stderrText.contains(QLatin1String("doesn't support"), Qt::CaseInsensitive)
                || stderrText.contains(QLatin1String("failed to connect"), Qt::CaseInsensitive);
            m_error = expectedUnavailable
                ? QString()
                : (stderrText.isEmpty()
                   ? QStringLiteral("Не удалось прочитать настройки экрана")
                   : stderrText);
            emit changed();
            return;
        }

        bool parsed = false;
        const QVariantList outputs = parseOutputs(out, &parsed);
        if (!parsed) {
            m_available = false;
            m_error = QStringLiteral("Не удалось разобрать ответ wlr-randr");
            emit changed();
            return;
        }

        m_outputs = outputs;
        m_available = true;
        m_error.clear();
        emit changed();
        return;
    }

    if (action == Action::Apply) {
        if (failed) {
            m_error = stderrText.isEmpty()
                ? QStringLiteral("Не удалось применить параметры экрана")
                : stderrText;
            clearSavedState();
            emit changed();
            return;
        }

        m_error.clear();
        startRevertCountdown();
        startRefresh();
        return;
    }

    if (action == Action::Revert) {
        m_error = failed
            ? (stderrText.isEmpty() ? QStringLiteral("Не удалось вернуть прежние параметры экрана")
                                    : stderrText)
            : QString();
        clearSavedState();
        startRefresh();
        return;
    }
}

void Displays::apply(const QString &name, int width, int height,
                     double refreshHz, double scale, const QString &transform)
{
    if (m_busy)
        return;

    const QVariantMap output = findOutput(name);
    if (output.isEmpty()) {
        m_error = QStringLiteral("Экран не найден");
        emit changed();
        return;
    }

    const QVariantMap current = output.value(QStringLiteral("current")).toMap();
    if (current.value(QStringLiteral("width")).toInt() <= 0
        || current.value(QStringLiteral("height")).toInt() <= 0) {
        m_error = QStringLiteral("Не удалось определить текущий режим экрана");
        emit changed();
        return;
    }

    double savedRefresh = current.value(QStringLiteral("refresh")).toDouble();
    if (!(savedRefresh > 0.0)) {
        const int mhz = current.value(QStringLiteral("refreshMhz")).toInt();
        if (mhz > 0)
            savedRefresh = mhz / 1000.0;
    }

    m_savedName = name;
    m_savedState.clear();
    m_savedState.insert(QStringLiteral("width"), current.value(QStringLiteral("width")));
    m_savedState.insert(QStringLiteral("height"), current.value(QStringLiteral("height")));
    m_savedState.insert(QStringLiteral("refresh"), savedRefresh);
    m_savedState.insert(QStringLiteral("scale"), output.value(QStringLiteral("scale")));
    m_savedState.insert(QStringLiteral("transform"),
                        wlrTransform(wayfireTransform(output.value(QStringLiteral("transform")).toString())));

    stopRevertCountdown();

    const double requestedScale = scale > 0.0 ? scale : 1.0;
    const QString requestedTransform =
        wlrTransform(wayfireTransform(transform));

    const QStringList args = {
        QStringLiteral("--output"), name,
        QStringLiteral("--mode"), modeArgument(width, height, refreshHz),
        QStringLiteral("--scale"), QString::number(requestedScale, 'g', 10),
        QStringLiteral("--transform"), requestedTransform,
    };

    m_appliedState.clear();
    m_appliedState.insert(QStringLiteral("width"), width);
    m_appliedState.insert(QStringLiteral("height"), height);
    m_appliedState.insert(QStringLiteral("refresh"), refreshHz);
    m_appliedState.insert(QStringLiteral("scale"), requestedScale);
    m_appliedState.insert(QStringLiteral("transform"), requestedTransform);

    startProcess(args, Action::Apply);
}

void Displays::startRevertCountdown()
{
    m_pendingRevert = true;
    m_revertSecondsLeft = 15;
    m_revertTimer.start();
    emit changed();
}

void Displays::stopRevertCountdown()
{
    m_revertTimer.stop();
    m_pendingRevert = false;
    m_revertSecondsLeft = 0;
}

void Displays::clearSavedState()
{
    m_savedName.clear();
    m_savedState.clear();
    m_appliedState.clear();
}

void Displays::keep()
{
    if (m_savedState.isEmpty() && !m_pendingRevert)
        return;

    stopRevertCountdown();
    m_error.clear();

    if (!m_appliedState.isEmpty()) {
        if (InputSettings::instance()->activeCompositor() == QLatin1String("wayfire")) {
            const QString path = WayfireConfig::userIniPath();
            QString existing;
            QFile file(path);
            if (file.exists()) {
                if (!file.open(QIODevice::ReadOnly)) {
                    m_error = QStringLiteral("Не удалось прочитать %1").arg(path);
                } else {
                    existing = QString::fromUtf8(file.readAll());
                }
            }

            if (m_error.isEmpty()) {
                const int width = m_appliedState.value(QStringLiteral("width")).toInt();
                const int height = m_appliedState.value(QStringLiteral("height")).toInt();
                const double refresh = m_appliedState.value(QStringLiteral("refresh")).toDouble();
                const double scale = m_appliedState.value(QStringLiteral("scale")).toDouble();
                const QString transform = m_appliedState.value(QStringLiteral("transform")).toString();

                const QString updated = updateWayfireOutputSection(
                    existing, m_savedName, width, height, refresh, scale, transform);

                QFileInfo info(path);
                info.dir().mkpath(QStringLiteral("."));

                QSaveFile saveFile(path);
                if (!saveFile.open(QIODevice::WriteOnly)) {
                    m_error = QStringLiteral("Не удалось открыть %1 для записи").arg(path);
                } else {
                    const QByteArray bytes = updated.toUtf8();
                    if (saveFile.write(bytes) != bytes.size() || !saveFile.commit())
                        m_error = QStringLiteral("Не удалось сохранить %1").arg(path);
                }
            }
        }
    }

    clearSavedState();

    // Режим уже применён; повторное чтение не нужно. Так ошибка записи
    // wayfire.ini не затрётся успешным refresh и останется видимой.
    emit changed();
}

void Displays::revert()
{
    if (m_savedState.isEmpty()) {
        stopRevertCountdown();
        startRefresh();
        return;
    }

    stopRevertCountdown();
    if (m_process) {
        m_revertQueued = true;
        emit changed();
        return;
    }
    startRevertCommand();
}

void Displays::startRevertCommand()
{
    if (m_savedState.isEmpty()) {
        startRefresh();
        return;
    }

    const QString name = m_savedName;
    const QVariantMap saved = m_savedState;

    const int width = saved.value(QStringLiteral("width")).toInt();
    const int height = saved.value(QStringLiteral("height")).toInt();
    const double refresh = saved.value(QStringLiteral("refresh")).toDouble();
    double scale = saved.value(QStringLiteral("scale")).toDouble();
    if (!(scale > 0.0))
        scale = 1.0;
    const QString transform = wlrTransform(
        wayfireTransform(saved.value(QStringLiteral("transform")).toString()));

    const QStringList args = {
        QStringLiteral("--output"), name,
        QStringLiteral("--mode"), modeArgument(width, height, refresh),
        QStringLiteral("--scale"), QString::number(scale, 'g', 10),
        QStringLiteral("--transform"), transform,
    };
    startProcess(args, Action::Revert);
}
