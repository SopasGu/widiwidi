#include "dispatch.h"

#include "backend.h"
#include "engine.h"
#include "indicator.h"
#include "paths.h"
#include "store.h"
#include "theme.h"
#include "translator.h"

#include <LayerShellQt/window.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QKeySequence>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPointer>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSaveFile>
#include <QSocketNotifier>
#include <QThread>
#include <QTimer>

#include <cstdio>
#include <memory>
#include <unistd.h>

namespace {

void printJson(const QJsonObject &object) {
    fprintf(stdout, "%s\n", QJsonDocument(object).toJson(QJsonDocument::Compact).constData());
    fflush(stdout);
}

bool mutatingCommand(const QString &command) {
    return command == "start" || command == "stop" || command == "cancel" || command == "record" || command == "transcribe"
           || command == "language.set" || command == "audio.select" || command == "audio.set" || command == "general.set"
           || command == "vocab.replace" || command == "vocab.remove" || command == "history.delete" || command == "history.clear"
           || command == "history.retry";
}

int installSkill() {
    QFile bundled(":/skill/SKILL.md");
    if (!bundled.open(QIODevice::ReadOnly)) {
        printJson(QJsonObject{{"ok", false}, {"error", "The skill text is not bundled"}});
        return 1;
    }
    const QByteArray text = bundled.readAll();
    const QString home = QDir::homePath();
    QStringList installed;
    const QStringList roots{home + "/.agents/skills", home + "/.claude/skills", home + "/.codex/skills", home + "/.pi/agent/skills"};
    for (int i = 0; i < roots.size(); ++i) {
        const QString root = roots.at(i);
        if (i > 0 && !QDir(root).exists())
            continue;
        const QString dir = root + "/widiwidi";
        QDir().mkpath(dir);
        QSaveFile file(dir + "/SKILL.md");
        file.setDirectWriteFallback(false);
        if (!file.open(QIODevice::WriteOnly) || file.write(text) != text.size() || !file.commit()) {
            printJson(QJsonObject{{"ok", false}, {"error", "Could not write " + dir}});
            return 1;
        }
        installed << dir;
    }
    QJsonArray paths;
    for (const QString &dir : installed)
        paths.append(dir);
    printJson(QJsonObject{{"ok", true}, {"installed", paths}});
    return 0;
}

void printHelp() {
    fputs("widiwidi — dictate with TinyASR\n"
          "\n"
          "  widiwidi status\n"
          "  widiwidi start [--device NAME]\n"
          "  widiwidi stop\n"
          "  widiwidi cancel\n"
          "  widiwidi record\n"
          "  widiwidi read\n"
          "  widiwidi transcribe FILE\n"
          "  widiwidi language show|set ID\n"
          "  widiwidi audio show\n"
          "  widiwidi audio select NAME\n"
          "  widiwidi audio set KEY VALUE [--confirm]\n"
          "  widiwidi general show\n"
          "  widiwidi general set KEY VALUE [--confirm]\n"
          "  widiwidi vocab show|replace FROM TO|remove FROM|preview TEXT\n"
          "  widiwidi history list [--limit N] [--offset N]\n"
          "  widiwidi history delete ID --confirm\n"
          "  widiwidi history clear --confirm\n"
          "  widiwidi history retry ID\n"
          "  widiwidi doctor\n"
          "  widiwidi settings [language|microphone|vocabulary|history]\n"
          "  widiwidi skill install\n"
          "\n"
          "Change settings with these commands. They check the value and apply it\n"
          "immediately. Do not edit Widiwidi's JSON files.\n",
          stdout);
}

bool connectSocket(QLocalSocket *socket) {
    socket->connectToServer(paths::socketPath());
    return socket->waitForConnected(1500);
}

QJsonObject askService(const QJsonObject &request, bool *down) {
    *down = false;
    QLocalSocket socket;
    if (!connectSocket(&socket)) {
        if (qEnvironmentVariableIntValue("WIDIWIDI_NO_SERVICE") != 1) {
            QProcess::execute("systemctl", {"--user", "start", "widiwidi.service"});
            for (int i = 0; i < 40 && !connectSocket(&socket); ++i)
                QThread::msleep(250);
        }
    }
    if (socket.state() != QLocalSocket::ConnectedState) {
        *down = true;
        return QJsonObject{{"ok", false}, {"error", "The dictation service is not running"}};
    }
    socket.write(QJsonDocument(request).toJson(QJsonDocument::Compact) + '\n');
    QByteArray buffer;
    while (!buffer.contains('\n')) {
        if (!socket.waitForReadyRead(600000))
            return QJsonObject{{"ok", false}, {"error", "The dictation service did not answer"}};
        buffer += socket.readAll();
    }
    return QJsonDocument::fromJson(buffer.left(buffer.indexOf('\n'))).object();
}

} // namespace

int runService(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    app.setApplicationName("widiwidi");
    app.setApplicationVersion(WIDIWIDI_VERSION);

    Store store(paths::configDir(), paths::dataDir());
    Engine engine(&store);
    QDir().mkpath(paths::runtimeDir());
    QLocalServer::removeServer(paths::socketPath());
    QLocalServer server;
    if (!server.listen(paths::socketPath())) {
        fprintf(stderr, "Could not listen on %s\n", qPrintable(paths::socketPath()));
        return 1;
    }
    QFile::setPermissions(paths::socketPath(), QFileDevice::ReadOwner | QFileDevice::WriteOwner);

    bool busy = true;
    QObject::connect(&server, &QLocalServer::newConnection, &server, [&] {
        while (QLocalSocket *client = server.nextPendingConnection()) {
            auto buffer = std::make_shared<QByteArray>();
            QPointer<QLocalSocket> weak(client);
            QObject::connect(client, &QLocalSocket::readyRead, client, [weak, buffer, &store, &engine, &busy] {
                if (!weak)
                    return;
                *buffer += weak->readAll();
                int newline = -1;
                while ((newline = buffer->indexOf('\n')) >= 0) {
                    const QJsonObject request = QJsonDocument::fromJson(buffer->left(newline)).object();
                    buffer->remove(0, newline + 1);
                    const QString command = request.value("command").toString();
                    QJsonObject response;
                    if ((busy || engine.downloading()) && mutatingCommand(command)) {
                        response = QJsonObject{{"ok", false}, {"error", "Widiwidi is busy"}};
                    } else {
                        const bool mark = mutatingCommand(command);
                        if (mark)
                            busy = true;
                        // A download pumps the event loop. Ignore this socket until it returns,
                        // so the reply is written to a client that is still in this call.
                        if (weak)
                            weak->blockSignals(true);
                        response = dispatch(store, &engine, request);
                        if (weak)
                            weak->blockSignals(false);
                        if (mark)
                            busy = false;
                    }
                    if (!weak)
                        return;
                    weak->write(QJsonDocument(response).toJson(QJsonDocument::Compact) + '\n');
                    weak->flush();
                }
            });
            QObject::connect(client, &QLocalSocket::disconnected, client, &QLocalSocket::deleteLater);
        }
    });

    QTimer::singleShot(0, &engine, [&] { engine.boot(); busy = false; });
    return app.exec();
}

int runCli(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    app.setApplicationName("widiwidi");
    app.setApplicationVersion(WIDIWIDI_VERSION);
    QStringList args;
    for (int i = 1; i < argc; ++i)
        args << QString::fromLocal8Bit(argv[i]);
    if (args.isEmpty() || args.at(0) == "settings" || args.at(0) == "open")
        return 0;
    if (args.at(0) == "help" || args.at(0) == "--help" || args.at(0) == "-h") {
        printHelp();
        return 0;
    }
    if (args.at(0) == "version" || args.at(0) == "--version" || args.at(0) == "-v") {
        fprintf(stdout, "widiwidi " WIDIWIDI_VERSION "\n");
        return 0;
    }
    if (args.at(0) == "skill" && args.value(1) == "install")
        return installSkill();

    QString problem;
    bool local = false;
    const QJsonObject request = commandFromArguments(args, &problem, &local);
    if (!problem.isEmpty()) {
        printJson(QJsonObject{{"ok", false}, {"error", problem}});
        return 1;
    }
    if (local) {
        Store store(paths::configDir(), paths::dataDir());
        const QJsonObject response = dispatch(store, nullptr, request);
        printJson(response);
        return response.value("ok").toBool() ? 0 : 1;
    }
    bool down = false;
    const QJsonObject response = askService(request, &down);
    const QString command = request.value("command").toString();
    if (down && (command == "stop" || command == "cancel")) {
        printJson(QJsonObject{{"ok", true}, {"phase", "idle"}});
        return 0;
    }
    printJson(response);
    return response.value("ok").toBool() ? 0 : 1;
}

int runIndicator(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("widiwidi");
    QQuickStyle::setStyle("Material");
    Translator translator;
    app.installTranslator(&translator);
    Theme theme;
    IndicatorState indicator;

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("indicator", &indicator);
    engine.load(QUrl("qrc:/Pill.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (qEnvironmentVariable("QT_QPA_PLATFORM") != "offscreen") {
        if (auto *layer = LayerShellQt::Window::get(window)) {
            layer->setAnchors(LayerShellQt::Window::AnchorBottom);
            layer->setLayer(LayerShellQt::Window::LayerOverlay);
            layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
            layer->setExclusiveZone(0);
            layer->setMargins(QMargins(0, 0, 0, 28));
        }
    }
    window->show();

    // Read one available chunk. QFile::readAll on a pipe can wait for EOF.
    auto *notifier = new QSocketNotifier(STDIN_FILENO, QSocketNotifier::Read, &app);
    QByteArray buffer;
    QObject::connect(notifier, &QSocketNotifier::activated, &app, [&] {
        char chunk[4096];
        const auto count = ::read(STDIN_FILENO, chunk, sizeof chunk);
        if (count < 0 && errno == EINTR)
            return;
        if (count <= 0) {
            QCoreApplication::quit();
            return;
        }
        buffer.append(chunk, count);
        int newline = -1;
        while ((newline = buffer.indexOf('\n')) >= 0) {
            indicator.applyLine(buffer.left(newline));
            buffer.remove(0, newline + 1);
        }
    });
    return app.exec();
}

int runGui(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("widiwidi");
    app.setApplicationVersion(WIDIWIDI_VERSION);
    app.setDesktopFileName("widiwidi");
    app.setWindowIcon(QIcon::fromTheme("widiwidi", QIcon(":/widiwidi.svg")));
    QQuickStyle::setStyle("Material");

    Translator translator;
    app.installTranslator(&translator);
    Theme theme;
    Backend backend;

    QString page = "language";
    const QStringList args = app.arguments();
    if (args.size() >= 3 && (args.at(1) == "settings" || args.at(1) == "open"))
        page = args.at(2);

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.rootContext()->setContextProperty("initialPage", page);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }
    return app.exec();
}
