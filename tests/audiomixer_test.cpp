#include "audiomixer.h"

#include <QGuiApplication>
#include <cmath>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);

    const QByteArray sample = R"JSON([
      {
        "id": 10,
        "type": "PipeWire:Interface:Metadata",
        "props": { "metadata.name": "default" },
        "metadata": [
          { "subject": 0, "key": "default.audio.sink", "type": "Spa:String:JSON", "value": { "name": "alsa_output.speakers" } },
          { "subject": 0, "key": "default.audio.source", "type": "Spa:String:JSON", "value": { "name": "alsa_input.mic" } }
        ]
      },
      {
        "id": 48,
        "type": "PipeWire:Interface:Node",
        "info": {
          "props": {
            "media.class": "Audio/Sink",
            "node.name": "alsa_output.speakers",
            "node.description": "Встроенное аудио"
          },
          "params": {
            "Props": [
              { "mute": false, "channelVolumes": [0.027, 0.027] }
            ]
          }
        }
      },
      {
        "id": 49,
        "type": "PipeWire:Interface:Node",
        "info": {
          "props": {
            "media.class": "Audio/Sink",
            "node.name": "bluez_output.headphones",
            "node.description": "Наушники BT"
          },
          "params": {
            "Props": [
              { "mute": true, "channelVolumes": [0.512, 0.512] }
            ]
          }
        }
      },
      {
        "id": 50,
        "type": "PipeWire:Interface:Node",
        "info": {
          "props": {
            "media.class": "Audio/Source",
            "node.name": "alsa_input.mic",
            "node.description": "Микрофон"
          },
          "params": {
            "Props": [
              { "mute": false, "channelVolumes": [1.0, 1.0] }
            ]
          }
        }
      },
      {
        "id": 89,
        "type": "PipeWire:Interface:Node",
        "info": {
          "props": {
            "media.class": "Stream/Output/Audio",
            "application.name": "Firefox",
            "media.name": "YouTube Music",
            "application.process.binary": "firefox"
          },
          "params": {
            "Props": [
              { "mute": false, "channelVolumes": [0.216, 0.216] }
            ]
          }
        }
      },
      {
        "id": 90,
        "type": "PipeWire:Interface:Node",
        "info": {
          "props": {
            "media.class": "Stream/Output/Audio",
            "application.name": "tessera-shell"
          },
          "params": {
            "Props": [
              { "mute": false, "channelVolumes": [1.0, 1.0] }
            ]
          }
        }
      }
    ])JSON";

    const AudioMixer::Snapshot snap = AudioMixer::parsePwDump(sample);
    CHECK(snap.defaultSinkId == 48);
    CHECK(snap.defaultSourceId == 50);
    CHECK(snap.sinks.size() == 2);
    CHECK(snap.sources.size() == 1);
    CHECK(snap.streams.size() == 1);

    const QVariantMap defSink = snap.sinks.at(0).toMap();
    CHECK(defSink.value("id").toInt() == 48);
    CHECK(defSink.value("isDefault").toBool() == true);
    CHECK(std::abs(defSink.value("volume").toDouble() - 0.30) < 0.01);
    CHECK(defSink.value("muted").toBool() == false);

    const QVariantMap secondSink = snap.sinks.at(1).toMap();
    CHECK(secondSink.value("id").toInt() == 49);
    CHECK(secondSink.value("muted").toBool() == true);
    CHECK(std::abs(secondSink.value("volume").toDouble() - 0.80) < 0.01);

    const QVariantMap stream = snap.streams.at(0).toMap();
    CHECK(stream.value("id").toInt() == 89);
    CHECK(stream.value("name").toString() == QStringLiteral("Firefox"));
    CHECK(std::abs(stream.value("volume").toDouble() - 0.60) < 0.01);

    // Некорректный JSON не должен падать
    const AudioMixer::Snapshot bad = AudioMixer::parsePwDump("not json");
    CHECK(bad.sinks.isEmpty());
    CHECK(bad.defaultSinkId == -1);

    return 0;
}
