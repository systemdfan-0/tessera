#include "wayfireipc.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QtEndian>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main()
{
    // Формат кадра Wayfire: 4 байта длины little-endian + JSON.
    const QByteArray payload = QByteArrayLiteral("{\"method\":\"wayfire/get-keyboard-state\",\"data\":{}}");
    const QByteArray frame = WayfireIpc::frameMessage(payload);
    CHECK(frame.size() == payload.size() + 4);
    CHECK(frame.at(0) == char(payload.size() & 0xff));
    CHECK(frame.at(1) == char((payload.size() >> 8) & 0xff));
    CHECK(frame.at(2) == 0);
    CHECK(frame.at(3) == 0);
    CHECK(frame.mid(4) == payload);

    const QByteArray request = WayfireIpc::encodeRequest(QStringLiteral("wayfire/get-keyboard-state"));
    const quint32 requestLen = qFromLittleEndian<quint32>(
        reinterpret_cast<const uchar *>(request.constData()));
    CHECK(requestLen == static_cast<quint32>(request.size() - 4));
    const QJsonObject requestObject = QJsonDocument::fromJson(request.mid(4)).object();
    CHECK(requestObject.value(QStringLiteral("method")).toString()
          == QStringLiteral("wayfire/get-keyboard-state"));
    CHECK(requestObject.value(QStringLiteral("data")).isObject());

    // Запрос смены раскладки несёт layout-index в поле data.
    const QByteArray setRequest = WayfireIpc::encodeRequest(
        QStringLiteral("wayfire/set-keyboard-state"),
        QJsonObject{ { QStringLiteral("layout-index"), 1 } });
    const QJsonObject setObject = QJsonDocument::fromJson(setRequest.mid(4)).object();
    CHECK(setObject.value(QStringLiteral("method")).toString()
          == QStringLiteral("wayfire/set-keyboard-state"));
    CHECK(setObject.value(QStringLiteral("data")).toObject()
              .value(QStringLiteral("layout-index")).toInt(-1) == 1);

    // Неполный кадр не должен ничего съедать.
    QByteArray partial;
    QJsonObject parsed;
    CHECK(WayfireIpc::takeMessage(partial, &parsed) == WayfireIpc::MessageStatus::Incomplete);
    partial = QByteArray::fromHex("050000");
    CHECK(WayfireIpc::takeMessage(partial, &parsed) == WayfireIpc::MessageStatus::Incomplete);
    CHECK(partial == QByteArray::fromHex("050000"));
    partial = QByteArray::fromHex("05000000") + "ab";
    const QByteArray before = partial;
    CHECK(WayfireIpc::takeMessage(partial, &parsed) == WayfireIpc::MessageStatus::Incomplete);
    CHECK(partial == before);

    // Два кадра подряд разбираются по одному.
    const QByteArray first = QByteArrayLiteral("{\"result\":\"ok\"}");
    const QByteArray second = QByteArrayLiteral("{\"layout\":\"ru\",\"layout-index\":1}");
    QByteArray stream = WayfireIpc::frameMessage(first) + WayfireIpc::frameMessage(second);
    CHECK(WayfireIpc::takeMessage(stream, &parsed) == WayfireIpc::MessageStatus::Ok);
    CHECK(parsed.value(QStringLiteral("result")).toString() == QStringLiteral("ok"));
    CHECK(WayfireIpc::takeMessage(stream, &parsed) == WayfireIpc::MessageStatus::Ok);
    CHECK(parsed.value(QStringLiteral("layout")).toString() == QStringLiteral("ru"));
    CHECK(stream.isEmpty());

    // Битый JSON отбрасывается вместе с кадром.
    QByteArray malformed = WayfireIpc::frameMessage(QByteArrayLiteral("not-json"));
    CHECK(WayfireIpc::takeMessage(malformed, &parsed) == WayfireIpc::MessageStatus::Malformed);
    CHECK(malformed.isEmpty());

    // Недопустимая длина (больше 1 МиБ) отбрасывается.
    QByteArray tooLong(4, '\0');
    qToLittleEndian<quint32>(0xffffffffu, reinterpret_cast<uchar *>(tooLong.data()));
    tooLong.append("tail");
    CHECK(WayfireIpc::takeMessage(tooLong, &parsed) == WayfireIpc::MessageStatus::Malformed);
    CHECK(tooLong.isEmpty());

    // Разбор состояния: ответ метода и событие с вложенным state.
    const QJsonObject direct{
        { QStringLiteral("layout"), QStringLiteral("ru") },
        { QStringLiteral("layout-index"), 1 },
        { QStringLiteral("possible-layouts"), QJsonArray{ QStringLiteral("us"), QStringLiteral("ru") } }
    };
    const WayfireIpc::KeyboardState directState = WayfireIpc::parseKeyboardState(direct);
    CHECK(directState.valid);
    CHECK(directState.layoutIndex == 1);
    CHECK(directState.layout == QStringLiteral("ru"));
    CHECK((directState.possibleLayouts == QStringList{ QStringLiteral("us"), QStringLiteral("ru") }));

    const QJsonObject event{
        { QStringLiteral("event"), QStringLiteral("keyboard-modifier-state-changed") },
        { QStringLiteral("state"), direct }
    };
    const WayfireIpc::KeyboardState eventState = WayfireIpc::parseKeyboardState(event);
    CHECK(eventState == directState);

    const WayfireIpc::KeyboardState invalid = WayfireIpc::parseKeyboardState(
        QJsonObject{ { QStringLiteral("result"), QStringLiteral("ok") } });
    CHECK(!invalid.valid);
    // "unknown" без индекса — ещё нет активной клавиатуры, не раскладка.
    const WayfireIpc::KeyboardState unknown = WayfireIpc::parseKeyboardState(
        QJsonObject{ { QStringLiteral("layout"), QStringLiteral("unknown") } });
    CHECK(!unknown.valid);

    // Путь к сокету: WAYFIRE_SOCKET, внутренняя переменная или стандартный путь.
    CHECK(WayfireIpc::socketPathFromEnv(QStringLiteral(" /run/user/1000/wayfire-wayland-1.socket "))
          == QStringLiteral("/run/user/1000/wayfire-wayland-1.socket"));
    CHECK(WayfireIpc::socketPathFromEnv({}).isEmpty());
    CHECK(WayfireIpc::deriveSocketPath(QStringLiteral("/run/wf.socket"), {}, {}, {})
          == QStringLiteral("/run/wf.socket"));
    CHECK(WayfireIpc::deriveSocketPath({}, QStringLiteral("/tmp/_wf.socket"), {}, {})
          == QStringLiteral("/tmp/_wf.socket"));
    CHECK(WayfireIpc::deriveSocketPath({}, {}, QStringLiteral("/run/user/1000"),
                                       QStringLiteral("wayland-3"))
          == QStringLiteral("/run/user/1000/wayfire-wayland-3-.socket"));
    CHECK(WayfireIpc::deriveSocketPath({}, {}, {}, {}).isEmpty());
    // Без runtime-каталога путь не угадывается, даже если есть WAYLAND_DISPLAY.
    CHECK(WayfireIpc::deriveSocketPath({}, {}, {}, QStringLiteral("wayland-3")).isEmpty());

    return 0;
}
