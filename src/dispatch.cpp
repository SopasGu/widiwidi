#include "dispatch.h"

#include "engine.h"
#include "packs.h"
#include "paths.h"
#include "store.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QStandardPaths>

namespace {

QJsonObject ok(QJsonObject body = {}) {
    body.insert("ok", true);
    return body;
}

QJsonObject error(const QString &message) { return QJsonObject{{"ok", false}, {"error", message}}; }

bool jsonBool(const QJsonValue &value, bool *out) {
    if (value.isBool()) {
        *out = value.toBool();
        return true;
    }
    return false;
}

QJsonValue parseValue(const QString &text) {
    const QJsonDocument document = QJsonDocument::fromJson(text.toUtf8());
    if (!document.isNull())
        return document.isObject() ? QJsonValue(document.object()) : document.array().isEmpty() && text != "[]"
                   ? QJsonDocument::fromJson(text.toUtf8()).isArray() ? QJsonValue() : document.array().isEmpty() ? QJsonValue(text) : QJsonValue()
                   : QJsonValue();
    // A bare token: true, false, a number, or a string.
    if (text == "true")
        return true;
    if (text == "false")
        return false;
    bool number = false;
    const double parsed = text.toDouble(&number);
    if (number && !text.contains(' '))
        return parsed;
    return text;
}

bool launchEnabled() {
    QProcess systemctl;
    systemctl.start("systemctl", {"--user", "is-enabled", "--quiet", "widiwidi.service"});
    return systemctl.waitForFinished(2000) && systemctl.exitCode() == 0;
}

bool serviceActive() {
    QProcess systemctl;
    systemctl.start("systemctl", {"--user", "is-active", "--quiet", "widiwidi.service"});
    return systemctl.waitForFinished(2000) && systemctl.exitCode() == 0;
}

QJsonObject setGeneral(Store &store, Engine *engine, const QString &key, const QJsonValue &value, bool confirm) {
    if (key == "launchAtLogin") {
        bool enabled = false;
        if (!jsonBool(value, &enabled))
            return error("launchAtLogin expects true or false");
        const QString action = enabled ? "enable" : "disable";
        QProcess systemctl;
        systemctl.start("systemctl", {"--user", action, "widiwidi.service"});
        if (!systemctl.waitForFinished(5000) || systemctl.exitCode() != 0)
            return error(QString::fromUtf8(systemctl.readAllStandardError()).trimmed());
        return ok(store.settingsJson());
    }
    if (key == "recordingPreservationPeriod") {
        if (!value.isDouble())
            return error("recordingPreservationPeriod expects seconds");
        int wouldDelete = 0;
        const QString problem = store.setRetention(qint64(value.toDouble()), confirm, &wouldDelete);
        if (!problem.isEmpty())
            return QJsonObject{{"ok", false}, {"error", problem}, {"needsConfirm", !confirm && wouldDelete > 0}, {"wouldDelete", wouldDelete}};
        if (engine)
            engine->refreshHistory();
        return ok(store.settingsJson());
    }
    if (key == "historyEnabled" || key == "autoPasteEnabled" || key == "keepMicrophoneReady" || key == "enableSoundEffects" || key == "showRecordingIndicator") {
        bool enabled = false;
        if (!jsonBool(value, &enabled))
            return error(key + " expects true or false");
        const QString problem = store.setBool(key, enabled);
        if (!problem.isEmpty())
            return error(problem);
        if (engine && key == "historyEnabled")
            engine->refreshHistory();
        if (engine && key == "keepMicrophoneReady")
            engine->applyCapturePolicy();
        return ok(store.settingsJson());
    }
    if (key == "soundEffectVolume") {
        if (!value.isDouble())
            return error("soundEffectVolume expects a number from 0 to 1");
        const QString problem = store.setVolume(value.toDouble());
        return problem.isEmpty() ? ok(store.settingsJson()) : error(problem);
    }
    return error(QString("Unknown setting: %1").arg(key));
}

QJsonArray languageOptions(const QString &modelsDir) {
    QJsonArray options;
    options.append(QJsonObject{{"id", "auto"}, {"label", "Auto"}, {"pack", ""}, {"installed", true}});
    for (const Pack &pack : packs()) {
        const bool installed = QFileInfo(modelsDir + "/" + pack.id + ".tzf").size() > 1000000;
        for (const QString &code : pack.languages) {
            if (code.contains('-') && code.section('-', 0, 0) != code)
                continue;
            options.append(QJsonObject{{"id", code}, {"label", languageLabel(code)}, {"pack", pack.id}, {"installed", installed}});
        }
    }
    return options;
}

QJsonObject handleCommand(Store &store, Engine *engine, const QJsonObject &request) {
    const QString command = request.value("command").toString();
    if (command == "status") {
        if (engine)
            return engine->statusJson();
        const Settings settings = store.settings();
        return ok(QJsonObject{
            {"ready", true},
            {"phase", "idle"},
            {"loadedPack", ""},
            {"language", settings.language},
            {"activeLanguage", ""},
            {"microphone", settings.microphone.isEmpty() ? QString("default") : settings.microphone},
            {"partial", ""},
            {"download", ""},
            {"error", ""},
            {"booting", false},
            {"last", QJsonObject{}},
        });
    }
    if (command == "start")
        return engine ? engine->start(request.value("device").toString()) : error("The dictation service is not running");
    if (command == "stop")
        return engine ? engine->stop() : ok(QJsonObject{{"phase", "idle"}, {"text", ""}});
    if (command == "cancel")
        return engine ? engine->cancel() : ok(QJsonObject{{"phase", "idle"}});
    if (command == "record") {
        if (!engine)
            return error("The dictation service is not running");
        const QString phase = engine->statusJson().value("phase").toString();
        return phase == "recording" ? engine->stop() : engine->start(request.value("device").toString());
    }
    if (command == "read") {
        if (engine) {
            const QJsonObject last = engine->statusJson().value("last").toObject();
            return last.isEmpty() ? ok(QJsonObject{{"text", ""}}) : ok(last);
        }
        if (!store.settings().historyEnabled)
            return ok(QJsonObject{{"text", ""}});
        const QVector<HistoryItem> items = store.history(1, 0);
        if (items.isEmpty())
            return ok(QJsonObject{{"text", ""}});
        return ok(QJsonObject{{"id", items[0].id}, {"text", items[0].text}, {"language", items[0].language}, {"failed", items[0].failed}});
    }
    if (command == "transcribe")
        return engine ? engine->transcribeFile(request.value("path").toString()) : error("The dictation service is not running");
    if (command == "language.show") {
        return ok(QJsonObject{{"language", store.settings().language}, {"options", languageOptions(store.modelsDir())}});
    }
    if (command == "language.set") {
        const QString language = request.value("language").toString().trimmed();
        if (engine) {
            const QString problem = engine->selectLanguage(language);
            if (!problem.isEmpty())
                return error(problem);
        } else if (const QString problem = store.setLanguage(language); !problem.isEmpty()) {
            return error(problem);
        }
        return ok(QJsonObject{{"language", store.settings().language}});
    }
    if (command == "audio.show") {
        QJsonObject body = store.settingsJson();
        body.insert("devices", engine ? engine->microphones() : QJsonArray{});
        body.insert("default", engine ? engine->defaultMicrophone() : QString());
        return ok(body);
    }
    if (command == "audio.select") {
        const QString problem = store.setMicrophone(request.value("device").toString());
        if (!problem.isEmpty())
            return error(problem);
        if (engine)
            engine->applyCapturePolicy();
        return ok(QJsonObject{{"microphone", store.settings().microphone}});
    }
    if (command == "audio.set" || command == "general.set") {
        return setGeneral(store, engine, request.value("key").toString(), request.value("value"), request.value("confirm").toBool());
    }
    if (command == "general.show")
        return ok(store.settingsJson());
    if (command == "vocab.show")
        return ok(QJsonObject{{"replacements", store.settingsJson().value("replacements")}});
    if (command == "vocab.replace") {
        const QString problem = store.replace(request.value("from").toString(), request.value("to").toString());
        return problem.isEmpty() ? ok(QJsonObject{{"replacements", store.settingsJson().value("replacements")}}) : error(problem);
    }
    if (command == "vocab.remove") {
        const QString problem = store.removeReplacement(request.value("from").toString());
        return problem.isEmpty() ? ok(QJsonObject{{"replacements", store.settingsJson().value("replacements")}}) : error(problem);
    }
    if (command == "vocab.preview") {
        const PreviewResult preview = store.preview(request.value("text").toString());
        return ok(QJsonObject{{"input", request.value("text").toString()}, {"output", preview.output}, {"changes", preview.changes}});
    }
    if (command == "history.list") {
        const int limit = request.value("limit").toInt(50);
        const int offset = request.value("offset").toInt(0);
        return ok(store.historyJson(limit, offset));
    }
    if (command == "history.delete") {
        const QString problem = store.deleteHistory(request.value("id").toString(), request.value("confirm").toBool());
        if (!problem.isEmpty())
            return QJsonObject{{"ok", false}, {"error", problem}, {"needsConfirm", !request.value("confirm").toBool()}};
        if (engine)
            engine->refreshHistory();
        return ok(store.historyJson(50, 0));
    }
    if (command == "history.clear") {
        int wouldDelete = 0;
        const QString problem = store.clearHistory(request.value("confirm").toBool(), &wouldDelete);
        if (!problem.isEmpty())
            return QJsonObject{{"ok", false}, {"error", problem}, {"needsConfirm", !request.value("confirm").toBool()}, {"wouldDelete", wouldDelete}};
        if (engine)
            engine->refreshHistory();
        return ok(store.historyJson(50, 0));
    }
    if (command == "history.retry") {
        if (!store.settings().historyEnabled)
            return error("Enable history to save a retry");
        if (!engine)
            return error("The dictation service is not running");
        const HistoryItem item = store.historyItem(request.value("id").toString());
        if (item.id.isEmpty())
            return error("No dictation " + request.value("id").toString());
        if (!item.failed)
            return error("Only a failed dictation can be retried");
        const QVector<float> pcm = store.loadAudio(item.id);
        if (pcm.isEmpty())
            return error("That dictation has no audio to retry");
        const QString wav = store.dataDir() + "/audio/" + item.id + ".wav";
        const QJsonObject transcribed = engine->transcribeFile(wav, item.language);
        if (!transcribed.value("ok").toBool())
            return transcribed;
        if (transcribed.value("text").toString().isEmpty())
            return error("No speech recognized. Recording kept for retry.");
        const QString update = store.updateHistoryText(item.id, transcribed.value("text").toString(),
                                                        transcribed.value("language").toString(), transcribed.value("pack").toString());
        if (!update.isEmpty())
            return error(update);
        return ok(QJsonObject{{"id", item.id}, {"text", transcribed.value("text").toString()}});
    }
    if (command == "doctor") {
        const QJsonObject library = Engine::runtimeLibrary();
        const QJsonObject pack = Engine::englishPack(store.modelsDir());
        const bool active = serviceActive();
        const bool enabled = launchEnabled();
        const bool healthy = library.value("linked").toBool() && pack.value("installed").toBool() && active;
        return QJsonObject{
            {"ok", healthy},
            {"service", QJsonObject{{"active", active}, {"enabled", enabled}, {"unit", "widiwidi.service"}}},
            {"runtime", library},
            {"englishPack", pack},
        };
    }
    return error(command.isEmpty() ? QString("Missing command") : QString("Unknown command: %1").arg(command));
}

} // namespace

QJsonObject dispatch(Store &store, Engine *engine, const QJsonObject &request) {
    QJsonObject reply = handleCommand(store, engine, request);
    if (!reply.value("ok").toBool())
        return reply;

    // The user service manager owns this preference, not settings.json.
    const QString command = request.value("command").toString();
    const bool set = command == "general.set" || command == "audio.set";
    if (set || command == "general.show" || command == "audio.show")
        reply.insert("launchAtLogin", launchEnabled());
    if (engine && (set || command == "language.set" || command == "audio.select"
                   || command == "vocab.replace" || command == "vocab.remove"))
        engine->settingsChanged();
    return reply;
}

QJsonObject commandFromArguments(const QStringList &args, QString *error, bool *local) {
    *local = false;
    if (args.isEmpty()) {
        *error = "Missing command";
        return {};
    }
    const QString command = args[0];
    auto need = [&](int count) {
        if (args.size() < count) {
            *error = QString("Usage: widiwidi %1").arg(command);
            return false;
        }
        return true;
    };
    if (command == "status" || command == "stop" || command == "cancel" || command == "read")
        return QJsonObject{{"command", command}};
    if (command == "record" || command == "start") {
        QJsonObject request{{"command", command}};
        for (int i = 1; i < args.size(); ++i) {
            if (args[i] == "--device" && i + 1 < args.size())
                request.insert("device", args[++i]);
            else {
                *error = "Usage: widiwidi " + command + " [--device NAME]";
                return {};
            }
        }
        return request;
    }
    if (command == "transcribe") {
        if (!need(2))
            return {};
        return QJsonObject{{"command", "transcribe"}, {"path", QFileInfo(args[1]).absoluteFilePath()}};
    }
    if (command == "language" && args.size() >= 2 && args[1] == "show")
        return QJsonObject{{"command", "language.show"}};
    if (command == "language" && args.size() >= 3 && args[1] == "set")
        return QJsonObject{{"command", "language.set"}, {"language", args[2]}};
    if (command == "audio" && args.size() >= 2 && args[1] == "show")
        return QJsonObject{{"command", "audio.show"}};
    if (command == "audio" && args.size() >= 3 && args[1] == "select")
        return QJsonObject{{"command", "audio.select"}, {"device", args[2]}};
    if ((command == "audio" || command == "general") && args.size() >= 4 && args[1] == "set") {
        QJsonObject request{{"command", command + ".set"}, {"key", args[2]}, {"value", parseValue(args[3])}};
        if (args.contains("--confirm"))
            request.insert("confirm", true);
        return request;
    }
    if (command == "general" && args.size() >= 2 && args[1] == "show")
        return QJsonObject{{"command", "general.show"}};
    if (command == "vocab" && args.size() >= 2 && args[1] == "show")
        return QJsonObject{{"command", "vocab.show"}};
    if (command == "vocab" && args.size() >= 4 && args[1] == "replace")
        return QJsonObject{{"command", "vocab.replace"}, {"from", args[2]}, {"to", args[3]}};
    if (command == "vocab" && args.size() >= 3 && args[1] == "remove")
        return QJsonObject{{"command", "vocab.remove"}, {"from", args[2]}};
    if (command == "vocab" && args.size() >= 3 && args[1] == "preview")
        return QJsonObject{{"command", "vocab.preview"}, {"text", args.mid(2).join(' ')}};
    if (command == "history" && args.size() >= 2 && args[1] == "list") {
        QJsonObject request{{"command", "history.list"}};
        for (int i = 2; i < args.size(); ++i) {
            if (args[i] == "--limit" && i + 1 < args.size())
                request.insert("limit", args[++i].toInt());
            else if (args[i] == "--offset" && i + 1 < args.size())
                request.insert("offset", args[++i].toInt());
        }
        return request;
    }
    if (command == "history" && (args.value(1) == "delete" || args.value(1) == "retry" || args.value(1) == "clear")) {
        if (args[1] != "clear" && !need(3))
            return {};
        QJsonObject request{{"command", "history." + args[1]}};
        if (args[1] != "clear")
            request.insert("id", args[2]);
        if (args.contains("--confirm"))
            request.insert("confirm", true);
        return request;
    }
    if (command == "doctor") {
        *local = true;
        return QJsonObject{{"command", "doctor"}};
    }
    *error = "Unknown command: " + command;
    return {};
}
