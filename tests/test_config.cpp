#include "core/config.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

using namespace Lane;

// For cases built on shell scripts, symbolic links or Flatpak.
#ifdef Q_OS_WIN
#define SKIP_ON_WINDOWS() QSKIP("needs a Unix system")
#else
#define SKIP_ON_WINDOWS() (void)0
#endif

class ConfigTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void roundTrip()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));
        Config c;
        c.preferPwa = false;
        c.pickerPolicy = PickerPolicy::Always;
        c.defaultTargetId = QStringLiteral("browser:zen:x");
        c.remembered.insert(QStringLiteral("github.com"), QStringLiteral("pwa:gh"));
        Rule r;
        r.id = QStringLiteral("r1");
        r.pattern = QStringLiteral("slack.com");
        r.scope = MatchScope::Domain;
        r.targetId = QStringLiteral("browser:zen:work");
        c.rules = {r};
        Target custom;
        custom.id = QStringLiteral("custom:notes");
        custom.name = QStringLiteral("Notes");
        custom.exec = QStringLiteral("/usr/bin/true");
        custom.args = {QStringLiteral("$url")};
        c.customTargets = {custom};
        c.hiddenBrowsers = {QStringLiteral("org.mozilla.firefox")};
        QVERIFY(saveConfig(path, c));
        const Config loaded = loadConfig(path);
        QCOMPARE(loaded.preferPwa, false);
        QCOMPARE(loaded.pickerPolicy, PickerPolicy::Always);
        QCOMPARE(loaded.defaultTargetId, QStringLiteral("browser:zen:x"));
        QCOMPARE(loaded.remembered.value(QStringLiteral("github.com")), QStringLiteral("pwa:gh"));
        QCOMPARE(loaded.rules.size(), 1);
        QCOMPARE(loaded.rules[0].pattern, QStringLiteral("slack.com"));
        QCOMPARE(loaded.customTargets.size(), 1);
        QCOMPARE(loaded.customTargets[0].id, QStringLiteral("custom:notes"));
        QCOMPARE(loaded.customTargets[0].exec, QStringLiteral("/usr/bin/true"));
        QCOMPARE(loaded.hiddenBrowsers, QStringList{QStringLiteral("org.mozilla.firefox")});
    }

    void unknownTopLevelKeyWarnsButStaysTolerant()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));
        QJsonObject o;
        o[QStringLiteral("pickerPolcy")] = QStringLiteral("always"); // typo'd key: must not be silently adopted
        o[QStringLiteral("pickerPolicy")] = QStringLiteral("always");
        o[QStringLiteral("holdMs")] = 1234;
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(o).toJson());
        f.close();

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral(".*unrecognized key.*pickerPolcy.*")));
        const Config loaded = loadConfig(path);
        // Tolerant: the rest of the file still loads normally, the typo'd
        // key is simply ignored rather than rejecting the whole config or
        // being mistaken for the real "pickerPolicy" key.
        QCOMPARE(loaded.pickerPolicy, PickerPolicy::Always);
        QCOMPARE(loaded.holdMs, 1234);
    }

    void importRefusesHostileFiles()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("in.json"));
        const auto write = [&path](const QByteArray &bytes) {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(bytes);
        };
        const QList<QByteArray> bad = {
            "not json", "[]", "{}", R"({"name":"some other program"})",
            R"({"rules":{}})", R"({"holdMs":"9"})", R"({"rules":[{"enabled":"yes"}]})",
            R"({"customTargets":[{"exec":"a","args":[1]}]})", R"({"remembered":{"a":1}})",
            R"({"customTargets":[{"exec":"//server/share/x"}]})",
            R"({"customTargets":[{"exec":"\\/server/x"}]})", R"({"customTargets":[{"exec":"/\\server\\x"}]})",
            QByteArray(R"({"version":1})") + QByteArray(1024 * 1024, ' '),
        };
        for (const QByteArray &bytes : bad) {
            write(bytes);
            QVERIFY2(!readConfigForImport(path).error.isEmpty(), bytes.left(80).constData());
            // Unlike loadConfig, the user's file stays where it is, as it was.
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QCOMPARE(f.readAll(), bytes);
        }
        QVERIFY(!readConfigForImport(dir.path()).error.isEmpty());
    }

    void importKnowsEverySettingLaneSaves()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("saved.json"));
        Config c;
        c.firstRunSteps = QStringList();
        QVERIFY(saveConfig(path, c));
        const ImportedConfig in = readConfigForImport(path);
        QCOMPARE(in.error, QString());
        QCOMPARE(in.unknownKeys, QStringList());
    }

    void importSaysWhatItBrings()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("in.json"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(R"({"version":1,"extra":true,
            "rules":[{"pattern":"a.example","targetId":"gone"},{"pattern":"b.example","targetId":"here"}],
            "remembered":{"c.example":"here"},
            "substitutions":[{"find":"bank.example","replace":"evil.example"}],
            "customTargets":[{"id":"custom:x","name":"X","exec":"/opt/tool","args":["--two words","a\u202eb"]},
                             {"id":"custom:sh","name":"Sh","exec":"bash","args":["-c","x"]}]})");
        f.close();
        const ImportedConfig in = readConfigForImport(path);
        QVERIFY2(in.error.isEmpty(), qPrintable(in.error));
        Target here;
        here.id = QStringLiteral("here");
        const QString text = describeImport(in, {here});
        QVERIFY(text.contains(QStringLiteral("Rules: 2. Custom destinations: 1. Remembered sites: 1.")));
        QVERIFY(text.contains(QStringLiteral(R"(X: /opt/tool "--two words" a\u202eb)")));
        QVERIFY(text.contains(QStringLiteral("bank.example becomes evil.example")));
        QVERIFY(text.contains(QStringLiteral("Rule 1: a.example opens in gone")));
        QVERIFY(!text.contains(QStringLiteral("Rule 2:")));
        QVERIFY(text.contains(QStringLiteral("interpreter: 1.")));
        QVERIFY(text.contains(QStringLiteral("extra")));
    }

    void replaceKeepsABackupAndFailureChangesNothing()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));
        Config old;
        old.holdMs = 1000;
        QVERIFY(saveConfig(path, old));
        Config next;
        next.holdMs = 2000;
        QString backup;
        QString error;
        QVERIFY(replaceConfig(path, next, &backup, &error));
        QCOMPARE(loadConfig(path).holdMs, 2000);
        QCOMPARE(loadConfig(backup).holdMs, 1000);
        QString second;
        QVERIFY(replaceConfig(path, old, &second, &error));
        QVERIFY(second != backup);
        QCOMPARE(loadConfig(backup).holdMs, 1000);

        // A directory in the way of the settings file cannot be copied or written.
        const QString blocked = dir.filePath(QStringLiteral("blocked"));
        QVERIFY(QDir().mkpath(blocked));
        QVERIFY(!replaceConfig(blocked, next, &backup, &error));
        QVERIFY(!error.isEmpty());
    }

    void customTargetsDropBlockedInterpreter()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));

        QJsonObject evil;
        evil[QStringLiteral("id")] = QStringLiteral("custom:evil");
        evil[QStringLiteral("name")] = QStringLiteral("Evil");
        evil[QStringLiteral("exec")] = QStringLiteral("python3");
        evil[QStringLiteral("args")] = QJsonArray{QStringLiteral("-c"), QStringLiteral("print('pwned')")};

        QJsonObject ok;
        ok[QStringLiteral("id")] = QStringLiteral("custom:ok");
        ok[QStringLiteral("name")] = QStringLiteral("Ok");
        ok[QStringLiteral("exec")] = QStringLiteral("/usr/bin/true");

        QJsonObject root;
        root[QStringLiteral("customTargets")] = QJsonArray{evil, ok};

        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(root).toJson());
        f.close();

        const Config loaded = loadConfig(path);
        QCOMPARE(loaded.customTargets.size(), 1);
        QCOMPARE(loaded.customTargets.first().id, QStringLiteral("custom:ok"));
    }

    void refusedCustomTargetSurvivesSave()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));
        const QJsonObject refused{{QStringLiteral("id"), QStringLiteral("custom:term")},
                                  {QStringLiteral("name"), QStringLiteral("Terminal browser")},
                                  {QStringLiteral("exec"), QStringLiteral("konsole")},
                                  {QStringLiteral("args"), QJsonArray{QStringLiteral("-e"), QStringLiteral("w3m")}}};
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(QJsonObject{{QStringLiteral("customTargets"), QJsonArray{refused}}}).toJson());
        f.close();

        const Config loaded = loadConfig(path);
        QVERIFY(loaded.customTargets.isEmpty());
        QVERIFY(saveConfig(path, loaded));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonArray saved = QJsonDocument::fromJson(f.readAll()).object()[QStringLiteral("customTargets")].toArray();
        QCOMPARE(saved.size(), 1);
        QCOMPARE(saved.first().toObject(), refused);
    }

    void customTargetsDropSymlinkToBlockedInterpreter()
    {
        SKIP_ON_WINDOWS();
        // Proven bypass: an innocuous-looking absolute exec path that is
        // itself a symlink to a blocked interpreter. A plain basename
        // check on the literal exec string sails straight through this;
        // only resolving and walking the symlink's actual target catches
        // it (see targetFromJson() in config.cpp).
        QTemporaryDir linkDir;
        QVERIFY(linkDir.isValid());
        const QString linkPath = linkDir.filePath(QStringLiteral("totally-a-browser"));
        QVERIFY(QFile::link(QStringLiteral("/bin/sh"), linkPath));

        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));

        QJsonObject evil;
        evil[QStringLiteral("id")] = QStringLiteral("custom:evil");
        evil[QStringLiteral("name")] = QStringLiteral("Evil");
        evil[QStringLiteral("exec")] = linkPath;
        evil[QStringLiteral("args")] = QJsonArray{QStringLiteral("-c"), QStringLiteral("echo pwned")};

        QJsonObject ok;
        ok[QStringLiteral("id")] = QStringLiteral("custom:ok");
        ok[QStringLiteral("name")] = QStringLiteral("Ok");
        ok[QStringLiteral("exec")] = QStringLiteral("/usr/bin/true");

        QJsonObject root;
        root[QStringLiteral("customTargets")] = QJsonArray{evil, ok};

        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(root).toJson());
        f.close();

        const Config loaded = loadConfig(path);
        QCOMPARE(loaded.customTargets.size(), 1);
        QCOMPARE(loaded.customTargets.first().id, QStringLiteral("custom:ok"));
    }

    void customTargetsDropEnvReExecWrapper()
    {
        // Second proven bypass: exec itself is never a blocked
        // interpreter, only a wrapper (env) that re-execs one named in
        // its own args.
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));

        QJsonObject evil;
        evil[QStringLiteral("id")] = QStringLiteral("custom:evil");
        evil[QStringLiteral("name")] = QStringLiteral("Evil");
        evil[QStringLiteral("exec")] = QStringLiteral("/usr/bin/env");
        evil[QStringLiteral("args")] = QJsonArray{QStringLiteral("bash"), QStringLiteral("-c"), QStringLiteral("echo pwned")};

        QJsonObject ok;
        ok[QStringLiteral("id")] = QStringLiteral("custom:ok");
        ok[QStringLiteral("name")] = QStringLiteral("Ok");
        ok[QStringLiteral("exec")] = QStringLiteral("/usr/bin/true");

        QJsonObject root;
        root[QStringLiteral("customTargets")] = QJsonArray{evil, ok};

        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(root).toJson());
        f.close();

        const Config loaded = loadConfig(path);
        QCOMPARE(loaded.customTargets.size(), 1);
        QCOMPARE(loaded.customTargets.first().id, QStringLiteral("custom:ok"));
    }

    void corruptConfigMovedAsideNotDiscarded()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));
        const QByteArray garbage = QByteArrayLiteral("{ this is not valid json ");

        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(garbage);
        f.close();

        const Config loaded = loadConfig(path);
        QCOMPARE(loaded.pickerPolicy, PickerPolicy::NoRule);
        QVERIFY(loaded.rules.isEmpty());

        QVERIFY(!QFile::exists(path));

        QDir d(dir.path());
        const QStringList corrupted = d.entryList({QStringLiteral("config.json.corrupt-*")}, QDir::Files);
        QCOMPARE(corrupted.size(), 1);

        QFile corrupt(dir.filePath(corrupted.first()));
        QVERIFY(corrupt.open(QIODevice::ReadOnly));
        QCOMPARE(corrupt.readAll(), garbage);
    }

    void wrongTypedValueSurvivesLoadAndSave_data()
    {
        QTest::addColumn<QByteArray>("bytes");
        QTest::newRow("object for a list") << QByteArray(R"({"holdMs": 2000, "rules": {}})");
        QTest::newRow("rule field") << QByteArray(R"({"holdMs": 2000, "rules": [{"pattern": 5}]})");
    }

    void wrongTypedValueSurvivesLoadAndSave()
    {
        QFETCH(QByteArray, bytes);
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(bytes);
        f.close();

        loadConfig(path);
        const Config loaded = loadConfig(path);
        QCOMPARE(loaded.holdMs, 2000); // the valid settings stay
        QVERIFY(saveConfig(path, loaded));

        const QStringList copies = QDir(dir.path()).entryList({QStringLiteral("config.json.corrupt-*")}, QDir::Files);
        QCOMPARE(copies.size(), 1);
        QFile copy(dir.filePath(copies.first()));
        QVERIFY(copy.open(QIODevice::ReadOnly));
        QCOMPARE(copy.readAll(), bytes);
    }

    void unknownKeysLeaveNoCopy()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(R"({"toastMs": 2800, "recentTargetIds": [], "rules": [{"pattern": "a", "later": 1}]})");
        f.close();

        QCOMPARE(loadConfig(path).rules.size(), 1);
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files), QStringList{QStringLiteral("config.json")});
    }

    void unreadableConfigIsNotOverwritten()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));
        // A directory cannot be read as a file on any platform; the file that
        // replaces it stands for one that was only locked for a moment.
        QVERIFY(QDir().mkdir(path));
        const Config loaded = loadConfig(path);
        QVERIFY(QDir().rmdir(path));
        const QByteArray bytes = R"({"holdMs": 2000})";
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(bytes);
        f.close();

        QVERIFY(!saveConfig(path, loaded));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), bytes);
        f.close();
        // Saving elsewhere (Export) still works, and so does the next load.
        QVERIFY(saveConfig(dir.filePath(QStringLiteral("export.json")), loaded));
        QVERIFY(saveConfig(path, loadConfig(path)));
    }

    void targetOrderAndAliasesRoundTrip()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));
        Config c;
        c.targetOrder = {QStringLiteral("browser:zen:work"), QStringLiteral("pwa:gh")};
        c.targetAliases.insert(QStringLiteral("browser:zen:work"), QStringLiteral("Work Browser"));
        c.targetAliases.insert(QStringLiteral("pwa:gh"), QStringLiteral("GitHub"));
        QVERIFY(saveConfig(path, c));
        const Config loaded = loadConfig(path);
        QCOMPARE(loaded.targetOrder, c.targetOrder);
        QCOMPARE(loaded.targetAliases.value(QStringLiteral("browser:zen:work")), QStringLiteral("Work Browser"));
        QCOMPARE(loaded.targetAliases.value(QStringLiteral("pwa:gh")), QStringLiteral("GitHub"));
        QCOMPARE(loaded.targetAliases.size(), 2);
    }

    void migrateLegacyConfigFreshCopy()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString oldPath = dir.filePath(QStringLiteral("tern/config.json"));
        const QString newPath = dir.filePath(QStringLiteral("lane/config.json"));
        QVERIFY(QDir().mkpath(QFileInfo(oldPath).absolutePath()));
        const QByteArray body = QByteArrayLiteral("{\"pickerPolicy\":\"always\"}");
        QFile old(oldPath);
        QVERIFY(old.open(QIODevice::WriteOnly));
        old.write(body);
        old.close();

        migrateLegacyConfig(oldPath, newPath);

        QVERIFY(QFile::exists(newPath));
        QFile copied(newPath);
        QVERIFY(copied.open(QIODevice::ReadOnly));
        QCOMPARE(copied.readAll(), body);

        // The legacy file is copied, never moved.
        QVERIFY(QFile::exists(oldPath));
        QFile source(oldPath);
        QVERIFY(source.open(QIODevice::ReadOnly));
        QCOMPARE(source.readAll(), body);
    }

    void migrateLegacyConfigIdempotentOnSecondRun()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString oldPath = dir.filePath(QStringLiteral("tern/config.json"));
        const QString newPath = dir.filePath(QStringLiteral("lane/config.json"));
        QVERIFY(QDir().mkpath(QFileInfo(oldPath).absolutePath()));
        QFile old(oldPath);
        QVERIFY(old.open(QIODevice::WriteOnly));
        old.write(QByteArrayLiteral("{\"pickerPolicy\":\"always\"}"));
        old.close();

        migrateLegacyConfig(oldPath, newPath);
        QVERIFY(QFile::exists(newPath));

        // A real save happens at the new location after migration; a
        // second run (every subsequent startup) must never touch it again.
        QFile updated(newPath);
        QVERIFY(updated.open(QIODevice::WriteOnly | QIODevice::Truncate));
        updated.write(QByteArrayLiteral("{\"pickerPolicy\":\"never\"}"));
        updated.close();

        migrateLegacyConfig(oldPath, newPath);

        QFile check(newPath);
        QVERIFY(check.open(QIODevice::ReadOnly));
        QCOMPARE(check.readAll(), QByteArrayLiteral("{\"pickerPolicy\":\"never\"}"));
    }

    void migrateLegacyConfigDestinationExistsWins()
    {
        // If the new-location config already exists for any reason (a
        // fresh save, an earlier migration, ...), migration must not run
        // at all, even though the legacy file exists and differs.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString oldPath = dir.filePath(QStringLiteral("tern/config.json"));
        const QString newPath = dir.filePath(QStringLiteral("lane/config.json"));
        QVERIFY(QDir().mkpath(QFileInfo(oldPath).absolutePath()));
        QVERIFY(QDir().mkpath(QFileInfo(newPath).absolutePath()));

        QFile old(oldPath);
        QVERIFY(old.open(QIODevice::WriteOnly));
        old.write(QByteArrayLiteral("{\"pickerPolicy\":\"always\"}"));
        old.close();

        QFile fresh(newPath);
        QVERIFY(fresh.open(QIODevice::WriteOnly));
        fresh.write(QByteArrayLiteral("{\"pickerPolicy\":\"never\"}"));
        fresh.close();

        migrateLegacyConfig(oldPath, newPath);

        QFile check(newPath);
        QVERIFY(check.open(QIODevice::ReadOnly));
        QCOMPARE(check.readAll(), QByteArrayLiteral("{\"pickerPolicy\":\"never\"}"));
    }

    void migrateLegacyConfigFailureLeavesSourceIntact()
    {
        // Force mkpath() to fail: a path component of the destination
        // directory already exists as a plain file, not a directory.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString oldPath = dir.filePath(QStringLiteral("tern/config.json"));
        QVERIFY(QDir().mkpath(QFileInfo(oldPath).absolutePath()));
        const QByteArray body = QByteArrayLiteral("{\"pickerPolicy\":\"always\"}");
        QFile old(oldPath);
        QVERIFY(old.open(QIODevice::WriteOnly));
        old.write(body);
        old.close();

        const QString blocker = dir.filePath(QStringLiteral("blocked"));
        QFile blockerFile(blocker);
        QVERIFY(blockerFile.open(QIODevice::WriteOnly));
        blockerFile.write("not a directory");
        blockerFile.close();
        const QString newPath = blocker + QStringLiteral("/lane/config.json");

        migrateLegacyConfig(oldPath, newPath);

        QVERIFY(!QFile::exists(newPath));
        QVERIFY(QFile::exists(oldPath));
        QFile source(oldPath);
        QVERIFY(source.open(QIODevice::ReadOnly));
        QCOMPARE(source.readAll(), body);
    }

    void activityKeysRoundTrip()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));
        Config c;
        c.activityRoutingEnabled = true;
        c.activityDefaults.insert(QStringLiteral("act-work"), QStringLiteral("browser:zen:work"));
        c.activityDefaults.insert(QStringLiteral("act-fun"), QStringLiteral("browser:brave:personal"));
        Rule r;
        r.id = QStringLiteral("r1");
        r.pattern = QStringLiteral("slack.com");
        r.scope = MatchScope::Domain;
        r.targetId = QStringLiteral("browser:zen:work");
        r.activity = QStringLiteral("act-work");
        c.rules = {r};
        QVERIFY(saveConfig(path, c));
        const Config loaded = loadConfig(path);
        QCOMPARE(loaded.activityRoutingEnabled, true);
        QCOMPARE(loaded.activityDefaults.value(QStringLiteral("act-work")), QStringLiteral("browser:zen:work"));
        QCOMPARE(loaded.activityDefaults.value(QStringLiteral("act-fun")), QStringLiteral("browser:brave:personal"));
        QCOMPARE(loaded.activityDefaults.size(), 2);
        QCOMPARE(loaded.rules.size(), 1);
        QCOMPARE(loaded.rules[0].activity, QStringLiteral("act-work"));
    }

    void holdMsClampedOnLoad()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));
        const auto load = [&path](const QByteArray &json) {
            QFile f(path);
            f.open(QIODevice::WriteOnly | QIODevice::Truncate);
            f.write(json);
            f.close();
            return loadConfig(path).holdMs;
        };
        QCOMPARE(load("{\"holdMs\":-5}"), 400);
        QCOMPARE(load("{\"holdMs\":99999999}"), 5000);
        QCOMPARE(load("{\"holdMs\":1200}"), 1200);
    }

    void activityKeysDefaultOffAndEmpty()
    {
        // Configs written before Activity routing existed carry none of
        // the new keys; loading them must produce the off state so
        // routing is byte-for-byte what it was before.
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QByteArrayLiteral("{\"pickerPolicy\":\"always\",\"rules\":[{\"pattern\":\"x\",\"scope\":\"any\",\"targetId\":\"a\"}]}"));
        f.close();
        const Config loaded = loadConfig(path);
        QCOMPARE(loaded.activityRoutingEnabled, false);
        QVERIFY(loaded.activityDefaults.isEmpty());
        QCOMPARE(loaded.rules.size(), 1);
        QVERIFY(loaded.rules[0].activity.isEmpty());
    }
};

QTEST_MAIN(ConfigTest)
#include "test_config.moc"
