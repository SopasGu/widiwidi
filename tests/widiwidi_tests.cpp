#include <QDateTime>
#include <QDir>
#include <QScopeGuard>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "dispatch.h"
#include "engine.h"
#include "store.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
void clickItem(QWindow *window, QQuickItem *target) {
    const QPoint point = target->mapToScene(QPointF(target->width() / 2, target->height() / 2)).toPoint();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
}

void typeText(QWindow *window, const QString &text) {
    for (const QChar character : text) {
        if (character == QLatin1Char(' '))
            QTest::keyClick(window, Qt::Key_Space);
        else
            QTest::keyClick(window, character.toLatin1());
    }
}

QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class WidiwidiTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }
    void unicodeWords() {
        QCOMPARE(Store::apply("привет приветик", {{"привет", "hello"}}, nullptr), QString("hello приветик"));
    }

    void historyPrivacy() {
        QTemporaryDir config, data;
        Store store(config.path(), data.path());
        QVERIFY(store.settings().historyEnabled);
        QCOMPARE(store.settings().retentionSeconds, 172800);
        HistoryItem item;
        item.text = "saved";
        item.id = "expired";
        item.createdAtMs = QDateTime::currentMSecsSinceEpoch() - 172801000;
        const QVector<float> pcm(1600, 0.5f);
        store.addHistory(item, &pcm);
        QCOMPARE(store.historyCount(), 0);
        QVERIFY(!QFile::exists(data.path() + "/audio/" + item.id + ".wav"));
        item.id = "recent";
        item.createdAtMs += 60000;
        store.addHistory(item, nullptr);
        QVERIFY(store.setBool("historyEnabled", false).isEmpty());
        Store reopened(config.path(), data.path());
        QVERIFY(!reopened.settings().historyEnabled);
        item.id = "private";
        item.failed = true;
        reopened.addHistory(item, &pcm);
        QVERIFY(!QFile::exists(data.path() + "/audio/" + item.id + ".wav"));
        QCOMPARE(reopened.historyCount(), 1);
        QCOMPARE(reopened.history(1, 0).first().id, QString("recent"));
        QVERIFY(dispatch(reopened, nullptr, {{"command", "read"}})["text"].toString().isEmpty());
        QVERIFY(reopened.setRetention(0, false, nullptr).isEmpty());
        QVERIFY(reopened.setBool("historyEnabled", true).isEmpty());
        Store unlimited(config.path(), data.path());
        QCOMPARE(unlimited.settings().retentionSeconds, 0);
        QVERIFY(unlimited.settings().historyEnabled);
    }

    void historyRefreshesStatus() {
        QTemporaryDir config, data, runtime;
        qputenv("WIDIWIDI_RUNTIME", runtime.path().toUtf8());
        Store store(config.path(), data.path());
        QVERIFY(store.setRetention(0, true, nullptr).isEmpty());
        HistoryItem item;
        item.id = "older";
        item.text = "first";
        item.createdAtMs = 1;
        store.addHistory(item, nullptr);
        item.id = "newer";
        item.text = "second";
        store.addHistory(item, nullptr);
        Engine engine(&store);
        auto read = [&] { return dispatch(store, &engine, {{"command", "read"}}).value("text").toString(); };
        QCOMPARE(read(), QString("second"));
        QVERIFY(dispatch(store, &engine, {{"command", "history.delete"}, {"id", "newer"}, {"confirm", true}})["ok"].toBool());
        QCOMPARE(read(), QString("first"));
        QVERIFY(dispatch(store, &engine, {{"command", "general.set"}, {"key", "recordingPreservationPeriod"},
                                         {"value", 60}, {"confirm", true}})["ok"].toBool());
        QVERIFY(read().isEmpty());
        QFile status(runtime.filePath("status.json"));
        QVERIFY(status.open(QIODevice::ReadOnly));
        QVERIFY(QJsonDocument::fromJson(status.readAll()).object()["last"].toObject().isEmpty());
        qunsetenv("WIDIWIDI_RUNTIME");
    }


    void replacementsAreTextOnlyAndIdempotent() {
        QTemporaryDir config, data;
        Store store(config.path(), data.path());
        QJsonArray changes;
        const QString once = Store::apply("oh marchy uses hyprland and superwhisper", store.settings().replacements, &changes);
        QCOMPARE(once, QString("Omarchy uses Hyprland and Superwhisper"));
        QCOMPARE(Store::apply(once, store.settings().replacements, nullptr), once);
        QCOMPARE(Store::apply("a superwhisper note", store.settings().replacements, nullptr), QString("a Superwhisper note"));
        QVERIFY(changes.size() >= 3);
    }

    void historyDeleteRefusesWithoutConfirm() {
        QTemporaryDir config, data;
        Store store(config.path(), data.path());
        int would = 0;
        QVERIFY(store.setRetention(0, false, &would).isEmpty());
        HistoryItem item;
        item.id = "old";
        item.text = "keep me";
        item.createdAtMs = 1;
        item = store.addHistory(item, nullptr);
        QCOMPARE(store.historyCount(), 1);
        QVERIFY(!store.deleteHistory(item.id, false).isEmpty());
        QCOMPARE(store.historyCount(), 1);
        QVERIFY(!store.clearHistory(false, &would).isEmpty());
        QCOMPARE(store.historyCount(), 1);
        QVERIFY(!store.setRetention(60, false, &would).isEmpty());
        QVERIFY(would >= 1);
        QCOMPARE(store.historyCount(), 1);
        QVERIFY(store.deleteHistory(item.id, true).isEmpty());
        QCOMPARE(store.historyCount(), 0);

        const QJsonObject refused = dispatch(store, nullptr, QJsonObject{{"command", "history.clear"}, {"confirm", false}});
        QVERIFY(!refused.value("ok").toBool());
        QVERIFY(refused.value("needsConfirm").toBool());
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language, theme, and service, so the test never depends on the desktop's.
        QTemporaryDir dir, config, data, runtime;
        const QString socket = QString("/tmp/widiwidi-test-%1.sock").arg(QCoreApplication::applicationPid());
        qputenv("WIDIWIDI_CONFIG", config.path().toUtf8());
        qputenv("WIDIWIDI_DATA", data.path().toUtf8());
        qputenv("WIDIWIDI_RUNTIME", runtime.path().toUtf8());
        qputenv("WIDIWIDI_SOCKET", socket.toUtf8());
        qputenv("WIDIWIDI_NO_DOWNLOAD", "1");
        qputenv("WIDIWIDI_NO_SERVICE", "1");

        Store store(config.path(), data.path());
        QLocalServer server;
        QLocalServer::removeServer(socket);
        QVERIFY(server.listen(socket));
        connect(&server, &QLocalServer::newConnection, &server, [&] {
            while (QLocalSocket *client = server.nextPendingConnection()) {
                auto *buffer = new QByteArray;
                connect(client, &QLocalSocket::readyRead, client, [client, buffer, &store] {
                    *buffer += client->readAll();
                    int newline = -1;
                    while ((newline = buffer->indexOf('\n')) >= 0) {
                        const QJsonObject request = QJsonDocument::fromJson(buffer->left(newline)).object();
                        buffer->remove(0, newline + 1);
                        const QJsonObject response = dispatch(store, nullptr, request);
                        client->write(QJsonDocument(response).toJson(QJsonDocument::Compact) + '\n');
                        client->flush();
                    }
                });
                connect(client, &QLocalSocket::disconnected, client, [client, buffer] {
                    delete buffer;
                    client->deleteLater();
                });
            }
        });

        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend;

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("initialPage", "language");
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        QTRY_VERIFY(item(window->contentItem(), "lang-auto"));
        auto *english = item(window->contentItem(), "lang-en");
        QVERIFY(english);
        QTRY_VERIFY(english->height() > 20);
        const auto *automatic = item(window->contentItem(), "lang-auto");
        QTRY_VERIFY(english->y() > automatic->y());
        clickItem(window, english);
        QTRY_COMPARE(backend.language(), QString("en"));

        auto *nav = item(window->contentItem(), "navLanguage");
        QVERIFY(nav);
        QCOMPARE(nav->property("contentItem").value<QQuickItem *>()->property("color").value<QColor>(), theme.accentForeground());

        QTest::keyClick(window, Qt::Key_3, Qt::ControlModifier);
        auto *phrase = item(window->contentItem(), "phraseField");
        auto *replacement = item(window->contentItem(), "replacementField");
        auto *add = item(window->contentItem(), "addReplacement");
        QVERIFY(phrase && replacement && add);
        clickItem(window, phrase);
        typeText(window, "desk name");
        clickItem(window, replacement);
        typeText(window, "Widiwidi");
        clickItem(window, add);
        QTRY_VERIFY(item(window->contentItem(), "rule-desk name"));

        auto *help = window->findChild<QObject *>("help");
        QTest::keyClick(window, Qt::Key_F1);
        QTRY_VERIFY(help->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        QTest::keyClick(window, Qt::Key_D, Qt::ControlModifier | Qt::ShiftModifier);
        auto *confirm = window->findChild<QObject *>("confirm");
        QTRY_VERIFY(confirm->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!confirm->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
        qunsetenv("WIDIWIDI_CONFIG");
        qunsetenv("WIDIWIDI_DATA");
        qunsetenv("WIDIWIDI_RUNTIME");
        qunsetenv("WIDIWIDI_SOCKET");
        qunsetenv("WIDIWIDI_NO_DOWNLOAD");
        qunsetenv("WIDIWIDI_NO_SERVICE");
        QLocalServer::removeServer(socket);
    }

    void failedPreferenceWriteRollsBack() {
        QTemporaryDir dir;
        Store store(dir.filePath("config"), dir.filePath("data"));
        QVERIFY(QFile::rename(dir.filePath("config"), dir.filePath("saved")));
        QVERIFY(write(dir.filePath("config"), "blocked"));
        QVERIFY(!store.setBool("autoPasteEnabled", false).isEmpty());
        QVERIFY(store.settings().autoPaste);
    }

    void liveSettings() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QString root = temp.path();
        const QString binary = QCoreApplication::applicationDirPath() + "/widiwidi";
        const QString models = qEnvironmentVariable("WIDIWIDI_TEST_MODELS", QDir::currentPath() + "/test-models");
        QVERIFY(QDir(root).mkpath("data"));
        QVERIFY(QFile::link(models, root + "/data/models"));
        QVERIFY(QFile::link(binary, root + "/widiwidi"));
        for (const auto &helper : {"pactl", "omarchy-battery-present", "omarchy-notification-send"})
            QVERIFY(QFile::link("/usr/bin/false", root + "/" + helper));
        // Model login state without ever calling the user's service manager.
        const QString manager = root + "/systemctl";
        QVERIFY(write(manager, "#!/bin/sh\ncase $2 in\n"
                               "enable) touch \"$HOME/login\";;\n"
                               "disable) rm -f \"$HOME/login\";;\n"
                               "is-enabled) test -e \"$HOME/login\";;\n"
                               "*) exit 1;;\nesac\n"));
        QVERIFY(QFile::setPermissions(manager, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        QVERIFY(write(root + "/login", ""));
        const auto original = QProcessEnvironment::systemEnvironment();
        const QMap<QByteArray, QString> env{
            {"HOME", root}, {"PATH", root + ":" + original.value("PATH")},
            {"XDG_RUNTIME_DIR", root}, {"WIDIWIDI_RUNTIME", root + "/widiwidi-run"},
            {"WIDIWIDI_CONFIG", root + "/config"}, {"WIDIWIDI_DATA", root + "/data"},
            {"WIDIWIDI_SOCKET", root + "/widiwidi-run/control.sock"},
            {"WIDIWIDI_NO_DOWNLOAD", "1"}, {"WIDIWIDI_NO_SERVICE", "1"}};
        const auto restore = qScopeGuard([&] {
            for (const auto &key : env.keys()) {
                if (original.contains(key))
                    qputenv(key, original.value(key).toUtf8());
                else
                    qunsetenv(key);
            }
        });
        for (auto it = env.begin(); it != env.end(); ++it)
            qputenv(it.key(), it.value().toUtf8());

        QProcess service, panel;
        const auto stop = qScopeGuard([&] {
            for (auto *p : {&panel, &service}) {
                if (p->state() == QProcess::NotRunning) continue;
                p->terminate();
                p->waitForFinished(2000);
            }
        });
        service.start(binary, {"service"});
        QVERIFY(service.waitForStarted());
        QTRY_VERIFY(QFile::exists(root + "/widiwidi-run/status.json"));
        Translator translator(root + "/language");
        Theme theme(root);
        Backend backend;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("initialPage", "microphone");
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        auto *paste = item(window->contentItem(), "autoPaste");
        auto *login = item(window->contentItem(), "launchAtLogin");
        QVERIFY(paste && login);
        QTRY_VERIFY(login->property("checked").toBool());
        QTRY_VERIFY(paste->property("checked").toBool());
        auto cli = [&](const QStringList &args) {
            QProcess process;
            process.start(binary, args);
            if (!process.waitForFinished(5000) || process.exitCode() != 0)
                return QJsonObject{};
            return QJsonDocument::fromJson(process.readAllStandardOutput()).object();
        };
        QVERIFY(cli({"audio", "show"})["launchAtLogin"].toBool());
        QVERIFY(backend.historyEnabled());
        QVERIFY(cli({"general", "set", "historyEnabled", "false"})["ok"].toBool());
        QTRY_VERIFY(!backend.historyEnabled());
        QVERIFY(cli({"general", "set", "historyEnabled", "true"})["ok"].toBool());
        QTRY_VERIFY(backend.historyEnabled());
        const QString harness = qEnvironmentVariable("WIDIWIDI_TEST_PANEL");
        if (!harness.isEmpty()) {
            panel.setProcessChannelMode(QProcess::MergedChannels);
            panel.start("quickshell", {"-p", harness, "--no-color"});
            QVERIFY(panel.waitForStarted());
            QByteArray log;
            QTRY_VERIFY2_WITH_TIMEOUT((log += panel.readAll()).contains("PANEL_READY"), log.constData(), 8000);
        }
        clickItem(window, paste);
        QTRY_VERIFY(!backend.autoPaste());
        QVERIFY(login->property("checked").toBool());
        if (harness.isEmpty()) {
            QVERIFY(cli({"general", "set", "autoPasteEnabled", "true"})["ok"].toBool());
        } else {
            // The open panel sees the app's write and toggles it back.
            QTRY_VERIFY_WITH_TIMEOUT(panel.state() == QProcess::NotRunning, 8000);
            const QByteArray output = panel.readAll();
            QVERIFY2(output.contains("PANEL_SYNCED"), output.constData());
            QTRY_VERIFY(!backend.historyEnabled());
        }
        QTRY_VERIFY(paste->property("checked").toBool());
        QVERIFY(cli({"general", "set", "launchAtLogin", "false"})["ok"].toBool());
        QTRY_VERIFY(!login->property("checked").toBool());
        QVERIFY(cli({"general", "set", "launchAtLogin", "true"})["ok"].toBool());
        QTRY_VERIFY(login->property("checked").toBool());
        QVERIFY(cli({"audio", "select", "test-input"})["ok"].toBool());
        QTRY_COMPARE(backend.microphone(), QString("test-input"));
        QVERIFY(cli({"general", "set", "enableSoundEffects", "false"})["ok"].toBool());
        QTRY_VERIFY(!backend.soundEffects());
        QVERIFY(backend.launchAtLogin());
    }

    void engineLoadsTheEnglishPack() {
        const QString models = qEnvironmentVariable("WIDIWIDI_TEST_MODELS", QDir::currentPath() + "/test-models");
        if (!QFileInfo::exists(models + "/en-ru-uk.tzf") || !QFileInfo::exists(models + "/tinylid.bin")
            || !QFileInfo::exists(models + "/silero_vad.onnx"))
            QFAIL("Run bin/test-models before running tests");

        QTemporaryDir config, data, runtime;
        QVERIFY(QDir(data.path()).mkpath("models"));
        QVERIFY(QFile::link(models + "/en-ru-uk.tzf", data.path() + "/models/en-ru-uk.tzf"));
        QVERIFY(QFile::link(models + "/tinylid.bin", data.path() + "/models/tinylid.bin"));
        QVERIFY(QFile::link(models + "/silero_vad.onnx", data.path() + "/models/silero_vad.onnx"));
        qputenv("WIDIWIDI_RUNTIME", runtime.path().toUtf8());
        qputenv("WIDIWIDI_NO_DOWNLOAD", "1");

        Store store(config.path(), data.path());
        Engine engine(&store);
        engine.boot();
        const QJsonObject status = engine.statusJson();
        QVERIFY2(status.value("ready").toBool(), qPrintable(status.value("error").toString()));
        QCOMPARE(status.value("loadedPack").toString(), QString("en-ru-uk"));
        QCOMPARE(status.value("phase").toString(), QString("idle"));

        HistoryItem silence;
        silence.id = "silence";
        silence.failed = true;
        const QVector<float> pcm(16000, 0.f);
        store.addHistory(silence, &pcm);
        const QJsonObject transcribed = engine.transcribeFile(data.path() + "/audio/silence.wav");
        QVERIFY(transcribed.value("ok").toBool());
        QCOMPARE(transcribed.value("text").toString(), QString());

        const QJsonObject doctor = dispatch(store, nullptr, QJsonObject{{"command", "doctor"}});
        QVERIFY(doctor.value("runtime").toObject().value("linked").toBool());
        QVERIFY(doctor.value("englishPack").toObject().value("installed").toBool());
        qunsetenv("WIDIWIDI_RUNTIME");
        qunsetenv("WIDIWIDI_NO_DOWNLOAD");
    }
};

QTEST_MAIN(WidiwidiTests)
#include "widiwidi_tests.moc"
