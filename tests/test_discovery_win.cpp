// The browsers Windows registers, read through QSettings. Elsewhere the same
// keys come from a settings file, so this runs on every OS.

#include "core/discovery.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <algorithm>

using namespace Lane;

class DiscoveryWinTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_tmp;
    QString m_key;

    void writeFile(const QString &path, const QByteArray &content = "x")
    {
        QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(content);
    }

    QString program(const QString &relative)
    {
        const QString path = m_tmp.path() + QLatin1Char('/') + relative;
        writeFile(path);
        return path;
    }

    void registerBrowser(const QString &key, const QString &name, const QString &command)
    {
        QSettings s(m_key, QSettings::NativeFormat);
        s.setValue(key + QStringLiteral("/Default"), name);
        s.setValue(key + QStringLiteral("/shell/open/command/Default"), command);
    }

    static QString quoted(const QString &path) { return QLatin1Char('"') + path + QLatin1Char('"'); }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_tmp.isValid());
#ifdef Q_OS_WIN
        m_key = QStringLiteral("HKEY_CURRENT_USER\\Software\\LaneTest%1").arg(QCoreApplication::applicationPid());
#else
        m_key = m_tmp.filePath(QStringLiteral("registry.plist"));
#endif
    }

    void cleanupTestCase()
    {
#ifdef Q_OS_WIN
        QSettings(QStringLiteral("HKEY_CURRENT_USER\\Software"), QSettings::NativeFormat)
            .remove(QStringLiteral("LaneTest%1").arg(QCoreApplication::applicationPid()));
#endif
    }

#ifdef Q_OS_WIN
    void testModeHidesInstalledBrowsers()
    {
        // Only the paths are read here; nothing scans the registry.
        const QByteArray sandbox = qgetenv("LANE_TEST_SANDBOX");
        qunsetenv("LANE_TEST_SANDBOX");
        QStandardPaths::setTestModeEnabled(true);
        QVERIFY(defaultDiscoveryPaths().browserKeys.isEmpty());
        QStandardPaths::setTestModeEnabled(false);
        QVERIFY(!defaultDiscoveryPaths().browserKeys.isEmpty());
        qputenv("LANE_TEST_SANDBOX", sandbox);
    }
#endif

    void findsRegisteredBrowsers()
    {
        // The user folder is called zendaya, which must not make Chrome a Zen.
        const QString chrome = program(QStringLiteral("zendaya/Chrome/chrome.exe"));
        const QString zen = program(QStringLiteral("Zen Browser/zen.exe"));
        const QString edge = program(QStringLiteral("Edge/msedge.exe"));
        const QString beta = program(QStringLiteral("Beta/chrome.exe"));
        registerBrowser(QStringLiteral("Google Chrome"), QStringLiteral("Google Chrome"), quoted(chrome));
        registerBrowser(QStringLiteral("Google Chrome Beta"), QStringLiteral("Google Chrome Beta"), quoted(beta));
        const QString nightly = program(QStringLiteral("Nightly/brave.exe"));
        registerBrowser(QStringLiteral("Brave Nightly"), QStringLiteral("Brave Nightly"), quoted(nightly));
        // Zen registers under Firefox's key name. No quotes, as old programs do.
        registerBrowser(QStringLiteral("Firefox-F0DC299D809B9700"), QStringLiteral("Zen Browser"), zen);
        registerBrowser(QStringLiteral("Microsoft Edge"), QStringLiteral("Microsoft Edge"), quoted(edge));
        registerBrowser(QStringLiteral("IEXPLORE.EXE"), QStringLiteral("Internet Explorer"),
                        program(QStringLiteral("IE/iexplore.exe")));
        registerBrowser(QStringLiteral("Lane"), QStringLiteral("Lane"), quoted(program(QStringLiteral("Lane/lane.exe"))));
        registerBrowser(QStringLiteral("Gone"), QStringLiteral("Gone"), quoted(m_tmp.filePath(QStringLiteral("gone.exe"))));

        DiscoveryPaths p;
        p.browserKeys = {m_key, m_key}; // per user and per machine: the same browser twice
        p.localAppData = m_tmp.filePath(QStringLiteral("Local"));
        p.roamingAppData = m_tmp.filePath(QStringLiteral("Roaming"));
        const QByteArray localState = R"({"profile":{"info_cache":{"Default":{"name":"Home"},"Profile 1":{"name":"Work"}}}})";
        for (const QString &dir : {QStringLiteral("/Google/Chrome/User Data"), QStringLiteral("/Microsoft/Edge/User Data"),
                                   QStringLiteral("/BraveSoftware/Brave-Browser/User Data")}) {
            writeFile(p.localAppData + dir + QStringLiteral("/Local State"), localState);
            QVERIFY(QDir().mkpath(p.localAppData + dir + QStringLiteral("/Default")));
            QVERIFY(QDir().mkpath(p.localAppData + dir + QStringLiteral("/Profile 1")));
        }
        writeFile(p.roamingAppData + QStringLiteral("/zen/Profiles/abc.default/prefs.js"));
        writeFile(p.roamingAppData + QStringLiteral("/zen/profiles.ini"),
                  "[Profile0]\nName=default\nIsRelative=1\nPath=Profiles/abc.default\nDefault=1\n");

        const auto targets = discoverTargets(p);
        auto count = [&targets](auto matches) { return std::count_if(targets.begin(), targets.end(), matches); };
        auto isNamed = [](const char *browser) {
            return [browser](const Target &t) { return t.browserName == QLatin1String(browser) && !t.incognito; };
        };

        QCOMPARE(count([&](const Target &t) { return t.exec == chrome && !t.incognito; }), 2);
        QCOMPARE(count(isNamed("Edge")), 2);
        QCOMPARE(count(isNamed("Zen")), 1);
        QCOMPARE(count([](const Target &t) { return t.browserName == QLatin1String("Firefox"); }), 0);
        QCOMPARE(count([&](const Target &t) { return t.exec == zen && !t.incognito && t.args.contains(t.profileDir); }), 1);
        QCOMPARE(count([&](const Target &t) { return t.exec == edge && t.args.contains(QStringLiteral("--inprivate")); }), 2);
        // Another channel is offered, but without the stable one's profiles.
        QVERIFY(count([&](const Target &t) { return t.exec == beta; }) >= 1);
        QCOMPARE(count([&](const Target &t) {
                     return (t.exec == beta || t.exec == nightly) && t.args.join(QLatin1Char(' ')).contains(QLatin1String("Profile 1"));
                 }), 0);
        QCOMPARE(count([](const Target &t) {
                     return t.exec.endsWith(QLatin1String("iexplore.exe")) || t.exec.endsWith(QLatin1String("lane.exe"))
                         || t.exec.endsWith(QLatin1String("gone.exe"));
                 }), 0);
    }

    void findsEachChannelsOwnProfiles()
    {
        // The key is removed so that the browsers above do not add to these.
        QSettings(m_key, QSettings::NativeFormat).clear();
        DiscoveryPaths p;
        p.browserKeys = {m_key};
        p.localAppData = m_tmp.filePath(QStringLiteral("Channels/Local"));
        p.roamingAppData = m_tmp.filePath(QStringLiteral("Channels/Roaming"));
        const QList<std::pair<const char *, const char *>> browsers = {
            {"Google Chrome Beta", "Google/Chrome Beta/User Data"},
            {"Google Chrome Dev", "Google/Chrome Dev/User Data"},
            {"Google Chrome Canary", "Google/Chrome SxS/User Data"},
            {"Microsoft Edge Beta", "Microsoft/Edge Beta/User Data"},
            {"Microsoft Edge Dev", "Microsoft/Edge Dev/User Data"},
            {"Microsoft Edge Canary", "Microsoft/Edge SxS/User Data"},
            {"Helium", "imput/Helium/User Data"},
            {"Yandex", "Yandex/YandexBrowser/User Data"},
        };
        QHash<QString, QString> expected; // exec -> data dir
        for (const auto &[name, dir] : browsers) {
            const QString exe = program(QLatin1String(name) + QStringLiteral("/browser.exe"));
            registerBrowser(QLatin1String(name), QLatin1String(name), quoted(exe));
            const QString data = p.localAppData + QLatin1Char('/') + QLatin1String(dir);
            writeFile(data + QStringLiteral("/Local State"), R"({"profile":{"info_cache":{"Profile 1":{"name":"Work"}}}})");
            QVERIFY(QDir().mkpath(data + QStringLiteral("/Profile 1")));
            expected.insert(exe, data);
        }
        // Opera GX has no confirmed folder here: one entry, and never
        // another browser's store.
        const QString gx = program(QStringLiteral("GX/opera.exe"));
        registerBrowser(QStringLiteral("Opera GXStable"), QStringLiteral("Opera GX"), quoted(gx));

        const auto targets = discoverTargets(p);
        for (auto it = expected.cbegin(); it != expected.cend(); ++it) {
            QVERIFY2(std::any_of(targets.begin(), targets.end(),
                                 [&](const Target &t) {
                                     return t.exec == it.key() && t.profileDir == it.value() + QStringLiteral("/Profile 1");
                                 }),
                     qPrintable(it.key()));
        }
        QCOMPARE(std::count_if(targets.begin(), targets.end(), [&](const Target &t) {
                     return t.exec == gx && t.profileDir.isEmpty();
                 }), 1);
        QCOMPARE(std::count_if(targets.begin(), targets.end(), [&](const Target &t) { return t.exec == gx; }), 1);
    }
};

QTEST_GUILESS_MAIN(DiscoveryWinTest)
#include "test_discovery_win.moc"
