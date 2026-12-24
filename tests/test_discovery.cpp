#include "core/discovery.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <algorithm>
#include <QFile>
#include <QStandardPaths>
#include <QTest>

using namespace Lane;

// For cases built on shell scripts, symbolic links or Flatpak.
#ifdef Q_OS_WIN
#define SKIP_ON_WINDOWS() QSKIP("needs a Unix system")
#else
#define SKIP_ON_WINDOWS() (void)0
#endif

static QString fixtureRoot()
{
    return QStringLiteral(LANE_FIXTURE_ROOT);
}

// Recursively mirrors `src` into `dst`, overwriting any existing files.
// Used to stage a whole Gecko profile tree (profiles.ini plus each
// profile's directory, so directory-existence and prefs.js checks in
// geckoProfiles() see real files) into a synthesized configHome.
static void copyTree(const QString &src, const QString &dst)
{
    const QDir srcDir(src);
    QDir().mkpath(dst);
    const auto entries = srcDir.entryList(QDir::NoDotAndDotDot | QDir::AllEntries);
    for (const auto &entry : entries) {
        const QString srcPath = src + QLatin1Char('/') + entry;
        const QString dstPath = dst + QLatin1Char('/') + entry;
        if (QFileInfo(srcPath).isDir()) {
            copyTree(srcPath, dstPath);
        } else {
            QFile::remove(dstPath);
            QFile::copy(srcPath, dstPath);
        }
    }
}

class DiscoveryTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void discoversProfilesAndPwas()
    {
        DiscoveryPaths p;
        p.home = fixtureRoot();
        p.configHome = fixtureRoot() + QStringLiteral("/config");
        p.dataHome = fixtureRoot() + QStringLiteral("/pwa");
        p.applicationDirs = {fixtureRoot() + QStringLiteral("/desktop")};

        // Stage full Gecko profile trees (profiles.ini plus each profile's
        // directory and prefs.js) into a synthesized configHome, the way a
        // real ~/.config/zen or ~/.config/mozilla/firefox looks.
        QDir().mkpath(p.configHome + QStringLiteral("/BraveSoftware/Brave-Browser/Default"));
        copyTree(fixtureRoot() + QStringLiteral("/gecko/zen"), p.configHome + QStringLiteral("/zen"));
        copyTree(fixtureRoot() + QStringLiteral("/gecko/firefox"), p.configHome + QStringLiteral("/mozilla/firefox"));
        QFile::remove(p.configHome + QStringLiteral("/BraveSoftware/Brave-Browser/Local State"));
        QFile::copy(fixtureRoot() + QStringLiteral("/chromium/BraveSoftware/Brave-Browser/Local State"),
                    p.configHome + QStringLiteral("/BraveSoftware/Brave-Browser/Local State"));

        const auto targets = discoverTargets(p);
        QStringList ids;
        QStringList names;
        for (const auto &t : targets) {
            ids << t.id;
            names << t.displayName();
        }

        QVERIFY(ids.contains(QStringLiteral("pwa:01KV62HYP6YRMPPPBMVTRA23HX")));
        QVERIFY(ids.contains(QStringLiteral("action:copy")));
        QVERIFY(!ids.filter(QStringLiteral("app.lane")).size());

        const bool hasZen = std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.browserName == QLatin1String("Zen") && !t.incognito;
        });
        QVERIFY(hasZen);

        const bool hasBravePersonal = std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.browserName == QLatin1String("Brave") && t.name == QLatin1String("Personal") && !t.incognito;
        });
        QVERIFY(hasBravePersonal);

        const bool skippedBackup = std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.profileDir.contains(QLatin1String("backup"));
        });
        QVERIFY(!skippedBackup);

        const bool qboDesktopName = std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.id == QLatin1String("pwa:01KT1N5RHR7DYJ54DWPBWAY5V4") && t.name == QLatin1String("QBO");
        });
        QVERIFY(qboDesktopName);

        // Zen has three real, initialized profiles in the fixture (Default
        // Profile, Default (release), and Work); "missing-profile" is listed
        // in profiles.ini but has no directory on disk and must be skipped.
        const qsizetype zenProfileCount = std::count_if(targets.begin(), targets.end(), [](const Target &t) {
            return t.browserName == QLatin1String("Zen") && t.kind == Kind::BrowserProfile && !t.incognito;
        });
        QCOMPARE(zenProfileCount, 3);
        QVERIFY(!std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.profileDir.contains(QLatin1String("missing-profile"));
        }));

        // Two desktop files (zen.desktop, zen-browser.desktop) resolve to the
        // same Zen install and profile store; they must not double the list,
        // and the deterministic tie-break must not pick the also-installed
        // duplicate's icon.
        QVERIFY(!std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.icon == QLatin1String("zen-browser-duplicate");
        }));

        // Zen's Install-default profile (an internal name like
        // "Default (release)") is labelled plain "Default", not the raw
        // profiles.ini name.
        const auto zenDefault = std::find_if(targets.begin(), targets.end(), [](const Target &t) {
            return t.browserName == QLatin1String("Zen") && t.isBrowserDefault && !t.incognito;
        });
        QVERIFY(zenDefault != targets.end());
        QCOMPARE(zenDefault->displayName(), QStringLiteral("Zen · Default"));

        // Launch args identify the profile by its absolute directory via
        // --profile, not the internal "-P <name>" form (Zen's internal names
        // have spaces and parentheses that don't round-trip through -P).
        QCOMPARE(zenDefault->args.size(), 4);
        QCOMPARE(zenDefault->args.at(0), QStringLiteral("--profile"));
        QCOMPARE(zenDefault->args.at(1), zenDefault->profileDir);
        QVERIFY(QDir::isAbsolutePath(zenDefault->args.at(1)));
        QCOMPARE(zenDefault->args.at(2), QStringLiteral("--new-tab"));

        // A profile whose folder-name suffix ("Work") is more human than its
        // generic profiles.ini Name ("default-release") is labelled with the
        // suffix instead.
        const bool hasWorkProfile = std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.browserName == QLatin1String("Zen") && t.name == QLatin1String("Work") && !t.incognito;
        });
        QVERIFY(hasWorkProfile);

        // Classic Firefox (no Install section) still honours the legacy
        // per-profile Default=1 marker and gives it the same "Default" label.
        const bool hasFirefoxDefault = std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.browserName == QLatin1String("Firefox") && t.name == QLatin1String("Default") && !t.incognito;
        });
        QVERIFY(hasFirefoxDefault);
    }

    void discoversGeckoContainers()
    {
        DiscoveryPaths p;
        p.home = fixtureRoot();
        p.configHome = fixtureRoot() + QStringLiteral("/config");
        p.dataHome = fixtureRoot() + QStringLiteral("/pwa");
        p.applicationDirs = {fixtureRoot() + QStringLiteral("/desktop")};

        copyTree(fixtureRoot() + QStringLiteral("/gecko/zen"), p.configHome + QStringLiteral("/zen"));
        copyTree(fixtureRoot() + QStringLiteral("/gecko/firefox"), p.configHome + QStringLiteral("/mozilla/firefox"));

        const auto targets = discoverTargets(p);

        // The install-default Zen profile ships a protocol-handler extension
        // (Open URL in Container) in its extensions.json fixture, so its
        // public containers become targets.
        const auto work = std::find_if(targets.begin(), targets.end(), [](const Target &t) {
            return t.kind == Kind::Container && t.browserName.contains(QLatin1String("Zen"))
                && t.containerName == QLatin1String("Work");
        });
        QVERIFY(work != targets.end());
        QVERIFY(work->id.startsWith(QLatin1String("browser:")));
        QVERIFY(work->id.contains(QLatin1String(":container:2")));
        QVERIFY(work->displayName().contains(QLatin1String("Work")));
        QVERIFY(work->args.contains(QStringLiteral("--new-tab")));
        const bool hasUrlEncodedArg = std::any_of(work->args.begin(), work->args.end(), [](const QString &a) {
            return a.contains(QLatin1String("$urlEncoded"));
        });
        QVERIFY(hasUrlEncodedArg);
        const bool hasContainerArg = std::any_of(work->args.begin(), work->args.end(), [](const QString &a) {
            return a.contains(QLatin1String("ext+container:name=Work"));
        });
        QVERIFY(hasContainerArg);
        QCOMPARE(work->containerId, 2);
        QVERIFY(!work->incognito);

        const bool hasDev = std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.kind == Kind::Container && t.containerName == QLatin1String("Dev");
        });
        QVERIFY(hasDev);

        // The fixture carries a second "Dev" (id 7), a duplicate Zen leaves
        // behind: discovery keeps the first and records the other as its
        // alias. The lowercase "work" (id 8) is the user's own container,
        // not a copy of the built-in "Work", so both stay.
        const auto devCount = std::count_if(targets.begin(), targets.end(), [](const Target &t) {
            return t.kind == Kind::Container && t.containerName.compare(QLatin1String("Dev"), Qt::CaseInsensitive) == 0;
        });
        QCOMPARE(devCount, 1);
        const auto dev = std::find_if(targets.begin(), targets.end(), [](const Target &t) {
            return t.kind == Kind::Container && t.containerName == QLatin1String("Dev");
        });
        QVERIFY(dev != targets.end());
        QCOMPARE(dev->containerId, 6);
        QCOMPARE(dev->aliasIds.size(), 1);
        QVERIFY(dev->aliasIds.first().endsWith(QLatin1String(":container:7")));
        const auto workCount = std::count_if(targets.begin(), targets.end(), [](const Target &t) {
            return t.kind == Kind::Container && t.containerName.compare(QLatin1String("Work"), Qt::CaseInsensitive) == 0;
        });
        QCOMPARE(workCount, 2);

        // The internal placeholder identity (public: false) never becomes a target.
        const bool hasInternal = std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.kind == Kind::Container && t.name.startsWith(QLatin1String("userContextIdInternal"));
        });
        QVERIFY(!hasInternal);

        // No container target is ever incognito; containers never mix with
        // private-window rows.
        const bool anyIncognitoContainer = std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.kind == Kind::Container && t.incognito;
        });
        QVERIFY(!anyIncognitoContainer);

        // The second Zen profile (qq35x6ld.Default Profile) only has the
        // four stock l10n containers and no protocol-handler extension: it
        // must not grow any container targets.
        const bool secondProfileHasContainers = std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.kind == Kind::Container && t.profileDir.contains(QLatin1String("qq35x6ld"));
        });
        QVERIFY(!secondProfileHasContainers);

        // Firefox profiles in the fixture have no containers.json at all.
        const bool firefoxHasContainers = std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.kind == Kind::Container && t.browserName.contains(QLatin1String("Firefox"));
        });
        QVERIFY(!firefoxHasContainers);
    }

    void discoversFlatpakZenProfile()
    {
        // Regression for: a Zen install packaged as a Flatpak has a
        // desktop entry Lane can find, but its real profile store lives
        // under ~/.var/app/<app-id>/.zen rather than ~/.config/zen or
        // ~/.zen, and its Exec= line runs "flatpak run ... <app-id>"
        // rather than the browser binary directly.
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString root = tmp.path();

        QDir().mkpath(root + QStringLiteral("/apps"));
        QFile desktop(root + QStringLiteral("/apps/app.zen_browser.zen.desktop"));
        QVERIFY(desktop.open(QIODevice::WriteOnly));
        desktop.write(QByteArrayLiteral(
            "[Desktop Entry]\n"
            "Name=Zen Browser\n"
            "Exec=/usr/bin/flatpak run --branch=stable --arch=x86_64 --command=zen app.zen_browser.zen %u\n"
            "Icon=app.zen_browser.zen\n"
            "Type=Application\n"
            "Categories=Network;WebBrowser;\n"
            "MimeType=x-scheme-handler/http;x-scheme-handler/https;\n"));
        desktop.close();

        copyTree(fixtureRoot() + QStringLiteral("/gecko/zen"),
                  root + QStringLiteral("/home/.var/app/app.zen_browser.zen/.zen"));

        DiscoveryPaths p;
        p.home = root + QStringLiteral("/home");
        p.configHome = root + QStringLiteral("/config");
        p.dataHome = root + QStringLiteral("/data");
        p.applicationDirs = {root + QStringLiteral("/apps")};

        const auto targets = discoverTargets(p);

        // The real profiles under .var/app were found (three, same as the
        // native-install fixture), not the synthetic ":default" fallback
        // discovery emits when profiles.ini can't be located at all.
        const qsizetype zenProfileCount = std::count_if(targets.begin(), targets.end(), [](const Target &t) {
            return t.browserName == QLatin1String("Zen") && t.kind == Kind::BrowserProfile && !t.incognito;
        });
        QCOMPARE(zenProfileCount, 3);
        QVERIFY(!std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.id == QLatin1String("browser:app.zen_browser.zen:default");
        }));

        const auto zenDefault = std::find_if(targets.begin(), targets.end(), [](const Target &t) {
            return t.browserName == QLatin1String("Zen") && t.isBrowserDefault && !t.incognito;
        });
        QVERIFY(zenDefault != targets.end());
        QVERIFY(zenDefault->profileDir.contains(QLatin1String("/.var/app/app.zen_browser.zen/.zen")));

        // The argv is the Flatpak wrapper's own tokens followed by Lane's
        // profile args, not "flatpak --profile ..." (which would silently
        // fail: flatpak has no --profile option of its own). The --profile
        // dir is the in-sandbox spelling: inside the sandbox the profile
        // store is mounted at ~/.zen, not at the host's
        // ~/.var/app/<app-id>/.zen path, and the running instance's
        // remoting name is derived from that spelling. Passing the host
        // path makes Zen report "already running but not responding".
        const QString sandboxProfileDir =
            QString(zenDefault->profileDir).replace(root + QStringLiteral("/home/.var/app/app.zen_browser.zen/"),
                                                    root + QStringLiteral("/home/"));
        QVERIFY(sandboxProfileDir != zenDefault->profileDir);
        QCOMPARE(zenDefault->exec, QStringLiteral("/usr/bin/flatpak"));
        QCOMPARE(zenDefault->args,
                 QStringList({QStringLiteral("run"), QStringLiteral("--branch=stable"), QStringLiteral("--arch=x86_64"),
                              QStringLiteral("--command=zen"), QStringLiteral("app.zen_browser.zen"), QStringLiteral("--profile"),
                              sandboxProfileDir, QStringLiteral("--new-tab"), QStringLiteral("$url")}));

        // Containers still come through for the Flatpak profile store,
        // carrying the same Flatpak argv prefix.
        const auto work = std::find_if(targets.begin(), targets.end(), [](const Target &t) {
            return t.kind == Kind::Container && t.browserName.contains(QLatin1String("Zen")) && t.containerName == QLatin1String("Work");
        });
        QVERIFY(work != targets.end());
        QCOMPARE(work->exec, QStringLiteral("/usr/bin/flatpak"));
        QVERIFY(work->args.contains(QStringLiteral("app.zen_browser.zen")));
        QVERIFY(work->args.contains(QStringLiteral("--profile")));
        QVERIFY(!work->args.contains(zenDefault->profileDir));
        QVERIFY(work->args.contains(sandboxProfileDir));
    }

    void stripsFlatpakFileForwardingMarkersFromExecPrefix()
    {
        // Regression for: flatpak's exporter rewrites Exec= for apps that
        // register as URL handlers to wrap the %u field code in a
        // file-forwarding span, "@@u %u @@" (this is the real Exec= line
        // flathub's app.zen_browser.zen desktop entry ships). The opening
        // marker is "@@u", not bare "@@"; treating only exact "@@" as a
        // field code left "@@u" in Lane's argv prefix, where it corrupts
        // flatpak run's own argv parsing (flatpak itself reads "@@u ... @@"
        // as a forwarding span). "--file-forwarding" and the app id are
        // real flatpak run arguments and must survive, only the "@@u",
        // "%u", and "@@" markers are stripped.
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString root = tmp.path();

        QDir().mkpath(root + QStringLiteral("/apps"));
        QFile desktop(root + QStringLiteral("/apps/app.zen_browser.zen.desktop"));
        QVERIFY(desktop.open(QIODevice::WriteOnly));
        desktop.write(QByteArrayLiteral(
            "[Desktop Entry]\n"
            "Name=Zen Browser\n"
            "Exec=/usr/bin/flatpak run --branch=stable --arch=x86_64 --command=launch-script.sh "
            "--file-forwarding app.zen_browser.zen @@u %u @@\n"
            "Icon=app.zen_browser.zen\n"
            "Type=Application\n"
            "Categories=Network;WebBrowser;\n"
            "MimeType=x-scheme-handler/http;x-scheme-handler/https;\n"));
        desktop.close();

        copyTree(fixtureRoot() + QStringLiteral("/gecko/zen"),
                  root + QStringLiteral("/home/.var/app/app.zen_browser.zen/.zen"));

        DiscoveryPaths p;
        p.home = root + QStringLiteral("/home");
        p.configHome = root + QStringLiteral("/config");
        p.dataHome = root + QStringLiteral("/data");
        p.applicationDirs = {root + QStringLiteral("/apps")};

        const auto targets = discoverTargets(p);
        const auto zenDefault = std::find_if(targets.begin(), targets.end(), [](const Target &t) {
            return t.browserName == QLatin1String("Zen") && t.isBrowserDefault && !t.incognito;
        });
        QVERIFY(zenDefault != targets.end());

        QVERIFY(!std::any_of(zenDefault->args.begin(), zenDefault->args.end(), [](const QString &a) {
            return a.startsWith(QLatin1String("@@"));
        }));
        QCOMPARE(zenDefault->exec, QStringLiteral("/usr/bin/flatpak"));
        QCOMPARE(zenDefault->args,
                 QStringList({QStringLiteral("run"), QStringLiteral("--branch=stable"), QStringLiteral("--arch=x86_64"),
                              QStringLiteral("--command=launch-script.sh"), QStringLiteral("--file-forwarding"),
                              QStringLiteral("app.zen_browser.zen"), QStringLiteral("--profile"),
                              QString(zenDefault->profileDir).replace(root + QStringLiteral("/home/.var/app/app.zen_browser.zen/"),
                                                                      root + QStringLiteral("/home/")),
                              QStringLiteral("--new-tab"), QStringLiteral("$url")}));
    }

    void discoversFlatpakChromiumProfile()
    {
        // Same bug class as discoversFlatpakZenProfile() but for a
        // Chromium-based browser: its profile store lives under
        // ~/.var/app/<app-id>/config/... instead of ~/.config/....
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString root = tmp.path();

        QDir().mkpath(root + QStringLiteral("/apps"));
        QFile desktop(root + QStringLiteral("/apps/com.brave.Browser.desktop"));
        QVERIFY(desktop.open(QIODevice::WriteOnly));
        desktop.write(QByteArrayLiteral(
            "[Desktop Entry]\n"
            "Name=Brave Browser\n"
            "Exec=/usr/bin/flatpak run --branch=stable --arch=x86_64 --command=brave com.brave.Browser %u\n"
            "Icon=com.brave.Browser\n"
            "Type=Application\n"
            "Categories=Network;WebBrowser;\n"
            "MimeType=x-scheme-handler/http;x-scheme-handler/https;\n"));
        desktop.close();

        const QString flatpakBraveDir =
            root + QStringLiteral("/home/.var/app/com.brave.Browser/config/BraveSoftware/Brave-Browser");
        QDir().mkpath(flatpakBraveDir);
        QFile::copy(fixtureRoot() + QStringLiteral("/chromium/BraveSoftware/Brave-Browser/Local State"),
                    flatpakBraveDir + QStringLiteral("/Local State"));

        DiscoveryPaths p;
        p.home = root + QStringLiteral("/home");
        p.configHome = root + QStringLiteral("/config");
        p.dataHome = root + QStringLiteral("/data");
        p.applicationDirs = {root + QStringLiteral("/apps")};

        const auto targets = discoverTargets(p);

        const auto personal = std::find_if(targets.begin(), targets.end(), [](const Target &t) {
            return t.browserName == QLatin1String("Brave") && t.name == QLatin1String("Personal") && !t.incognito;
        });
        QVERIFY(personal != targets.end());
        QVERIFY(personal->profileDir.contains(QLatin1String("/.var/app/com.brave.Browser/config/BraveSoftware/Brave-Browser")));
        QCOMPARE(personal->exec, QStringLiteral("/usr/bin/flatpak"));
        QCOMPARE(personal->args,
                 QStringList({QStringLiteral("run"), QStringLiteral("--branch=stable"), QStringLiteral("--arch=x86_64"),
                              QStringLiteral("--command=brave"), QStringLiteral("com.brave.Browser"),
                              QStringLiteral("--profile-directory=Default"), QStringLiteral("--new-tab"), QStringLiteral("$url")}));
    }

    void discoversSnapProfiles()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString root = tmp.path();
        QDir().mkpath(root + QStringLiteral("/apps"));
        auto entry = [&](const QString &file, const QByteArray &name, const QByteArray &exec) {
            QFile f(root + QStringLiteral("/apps/") + file);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("[Desktop Entry]\nName=" + name + "\nExec=" + exec
                    + "\nType=Application\nCategories=Network;WebBrowser;\n");
        };
        // snapd up to at least 2.60 wraps Exec= in env; newer snapd does not.
        entry(QStringLiteral("firefox_firefox.desktop"), "Firefox",
              "env BAMF_DESKTOP_FILE_HINT=/var/lib/snapd/desktop/applications/firefox_firefox.desktop "
              "/snap/bin/firefox %u");
        entry(QStringLiteral("chromium_chromium.desktop"), "Chromium", "/snap/bin/chromium %U");
        entry(QStringLiteral("firefox.desktop"), "Firefox", "/usr/lib/firefox-bin/firefox %u");
        entry(QStringLiteral("org.mozilla.firefox.desktop"), "Firefox",
              "/usr/bin/flatpak run --command=firefox org.mozilla.firefox %u");

        const QString snapFirefox = root + QStringLiteral("/home/snap/firefox/common/.mozilla/firefox");
        const QString nativeFirefox = root + QStringLiteral("/config/mozilla/firefox");
        const QString flatpakFirefox = root + QStringLiteral("/home/.var/app/org.mozilla.firefox/.mozilla/firefox");
        for (const QString &dir : {snapFirefox, nativeFirefox, flatpakFirefox}) {
            copyTree(fixtureRoot() + QStringLiteral("/gecko/firefox"), dir);
        }
        const QString snapChromium = root + QStringLiteral("/home/snap/chromium/common/chromium");
        QDir().mkpath(snapChromium + QStringLiteral("/Default"));
        QDir().mkpath(snapChromium + QStringLiteral("/Profile 1"));
        QFile state(snapChromium + QStringLiteral("/Local State"));
        QVERIFY(state.open(QIODevice::WriteOnly));
        state.write(R"({"profile":{"info_cache":{"Default":{"name":"Me"},"Profile 1":{"name":"Work"}}}})");
        state.close();

        DiscoveryPaths p;
        p.home = root + QStringLiteral("/home");
        p.configHome = root + QStringLiteral("/config");
        p.dataHome = root + QStringLiteral("/data");
        p.applicationDirs = {root + QStringLiteral("/apps")};
        const auto targets = discoverTargets(p);

        auto defaultOf = [&](const QString &app) {
            const auto it = std::find_if(targets.begin(), targets.end(), [&](const Target &t) {
                return t.id.startsWith(QLatin1String("browser:") + app + QLatin1Char(':')) && t.isBrowserDefault;
            });
            return it == targets.end() ? Target() : *it;
        };
        const Target snap = defaultOf(QStringLiteral("firefox_firefox"));
        QVERIFY(snap.profileDir.startsWith(snapFirefox));
        QCOMPARE(snap.exec, QStringLiteral("/snap/bin/firefox"));
        QCOMPARE(snap.args, QStringList({QStringLiteral("--profile"), snap.profileDir,
                                         QStringLiteral("--new-tab"), QStringLiteral("$url")}));
        QCOMPARE(snap.aliasIds, QStringList{QStringLiteral("browser:firefox_firefox:default")});
        QVERIFY(defaultOf(QStringLiteral("firefox")).profileDir.startsWith(nativeFirefox));
        QVERIFY(defaultOf(QStringLiteral("firefox")).aliasIds.isEmpty());
        QVERIFY(defaultOf(QStringLiteral("org.mozilla.firefox")).profileDir.startsWith(flatpakFirefox));

        const auto work = std::find_if(targets.begin(), targets.end(), [](const Target &t) {
            return t.id == QLatin1String("browser:chromium_chromium:Profile 1");
        });
        QVERIFY(work != targets.end());
        QCOMPARE(work->name, QStringLiteral("Work"));
        QCOMPARE(work->exec, QStringLiteral("/snap/bin/chromium"));
        QCOMPARE(work->profileDir, snapChromium + QStringLiteral("/Profile 1"));
    }

    void listsFirefoxProfileGroups()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString root = tmp.path();
        auto write = [](const QString &path, const QByteArray &data) {
            QDir().mkpath(QFileInfo(path).path());
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(data);
        };
        write(root + QStringLiteral("/apps/firefox.desktop"),
              "[Desktop Entry]\nName=Firefox\nExec=/usr/lib/firefox-bin/firefox %u\nType=Application\n"
              "Categories=Network;WebBrowser;\n");

        const QString data = root + QStringLiteral("/config/mozilla/firefox");
        for (const char *dir : {"aaaa.default-release", "Profiles/bbbb.work", "cccc.play", "eeee.extra", "../outside"}) {
            write(data + QLatin1Char('/') + QLatin1String(dir) + QStringLiteral("/prefs.js"), "");
        }
        // profiles.ini names one profile of the group: the one last in use.
        auto writeIni = [&](const QByteArray &current, const QByteArray &storeId = "1a2b3c4d") {
            write(data + QStringLiteral("/profiles.ini"),
                  "[Profile0]\nName=default-release\nIsRelative=1\nPath=" + current + "\nDefault=1\nStoreID=" + storeId
                      + "\n\n[Profile1]\nName=extra\nIsRelative=1\nPath=eeee.extra\n\n[Install4F96]\nDefault="
                      + current + "\n");
        };
        writeIni("aaaa.default-release");

        const QString groupDir = data + QStringLiteral("/Profile Groups");
        const QString dbFile = groupDir + QStringLiteral("/1a2b3c4d.sqlite");
        QDir().mkpath(groupDir);
        const QString writer = QStringLiteral("test-writer");
        auto openWriter = [&] {
            QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), writer);
            db.setDatabaseName(dbFile);
            QVERIFY(db.open());
        };
        auto sql = [&](const QString &statement) {
            QSqlQuery q(QSqlDatabase::database(writer));
            QVERIFY2(q.exec(statement), qPrintable(statement));
        };
        auto closeWriter = [&] { QSqlDatabase::removeDatabase(writer); };
        auto add = [&](const QString &path, const QString &name) {
            sql(QStringLiteral("INSERT INTO Profiles(path, name) VALUES('%1', '%2')").arg(path, name));
        };
        openWriter();
        sql(QStringLiteral("PRAGMA journal_mode=WAL"));
        sql(QStringLiteral("CREATE TABLE Profiles(id INTEGER PRIMARY KEY, path TEXT NOT NULL UNIQUE, name TEXT NOT NULL)"));
        add(QStringLiteral("aaaa.default-release"), QStringLiteral("Personal"));
        add(QDir::toNativeSeparators(QStringLiteral("Profiles/bbbb.work")), QStringLiteral("Work"));
        add(QStringLiteral("cccc.play"), QStringLiteral("Play"));
        add(QStringLiteral("../outside"), QStringLiteral("Escape"));
        add(root + QStringLiteral("/config/mozilla/outside"), QStringLiteral("Absolute"));
        add(QStringLiteral("gone"), QStringLiteral("Gone"));
        closeWriter();

        DiscoveryPaths p;
        p.home = root + QStringLiteral("/home");
        p.configHome = root + QStringLiteral("/config");
        p.dataHome = root + QStringLiteral("/data");
        p.applicationDirs = {root + QStringLiteral("/apps")};
        // "id=name" of each normal profile row, the default marked.
        auto rows = [&] {
            QStringList out;
            for (const auto &t : discoverTargets(p)) {
                if (t.id.startsWith(QLatin1String("browser:firefox:")) && !t.incognito && t.containerName.isEmpty()) {
                    out << t.id.mid(16) + QLatin1Char('=') + t.name + (t.isBrowserDefault ? QStringLiteral("*") : QString());
                }
            }
            return out;
        };
        auto files = [&] { return QDir(groupDir).entryList(QDir::Files | QDir::Hidden, QDir::Name); };

        // Firefox not running, in a folder that cannot be written. Apple's
        // SQLite keeps the log files on close; Firefox's removes them.
        QFile::remove(dbFile + QStringLiteral("-wal"));
        QFile::remove(dbFile + QStringLiteral("-shm"));
        const auto before = files();
        QCOMPARE(before, QStringList{QStringLiteral("1a2b3c4d.sqlite")});
        const auto permissions = QFile::permissions(groupDir);
        QFile::setPermissions(groupDir, QFile::ReadOwner | QFile::ExeOwner);
        const QStringList all{QStringLiteral("aaaa.default-release=Personal*"), QStringLiteral("bbbb.work=Work"),
                              QStringLiteral("cccc.play=Play"), QStringLiteral("eeee.extra=extra")};
        const auto readOnly = rows();
        QFile::setPermissions(groupDir, permissions);
        QCOMPARE(readOnly, all);
        QCOMPARE(files(), before); // nothing created
        const auto targets = discoverTargets(p);
        QVERIFY(std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.id == QLatin1String("browser:firefox:cccc.play:private");
        }));

        // Switching profile in Firefox rewrites profiles.ini: same ids, same order.
        writeIni("Profiles/bbbb.work");
        QCOMPARE(rows(), (QStringList{QStringLiteral("aaaa.default-release=Personal"), QStringLiteral("bbbb.work=Work*"),
                                      all[2], all[3]}));
        writeIni("aaaa.default-release");

        // Firefox running: changes still in the write-ahead log show up.
        openWriter();
        sql(QStringLiteral("PRAGMA wal_autocheckpoint=0"));
        sql(QStringLiteral("UPDATE Profiles SET name='Job' WHERE name='Work'"));
        QVERIFY(QFile::exists(dbFile + QStringLiteral("-wal")));
        QCOMPARE(rows()[1], QStringLiteral("bbbb.work=Job"));
        sql(QStringLiteral("UPDATE Profiles SET name='Work' WHERE name='Job'")); // not left locked
        QCOMPARE(rows(), all);
        closeWriter();
        QFile::remove(dbFile + QStringLiteral("-wal"));
        QFile::remove(dbFile + QStringLiteral("-shm"));

        // Anything unreadable falls back to what profiles.ini says.
        const QStringList iniOnly{QStringLiteral("aaaa.default-release=Original profile*"), QStringLiteral("eeee.extra=extra")};
        writeIni("aaaa.default-release", "../1a2b3c4d");
        QCOMPARE(rows().size(), 2);
        writeIni("aaaa.default-release");
        write(dbFile, "not a database, but long enough to have a header to reject");
        QCOMPARE(rows().size(), 2);
        QVERIFY(QFile::remove(dbFile));
        const auto missing = rows();
        QCOMPARE(missing.size(), 2);
        QCOMPARE(missing[0].section(QLatin1Char('='), 0, 0), iniOnly[0].section(QLatin1Char('='), 0, 0));
        QCOMPARE(missing[1], iniOnly[1]);
        QVERIFY(files().isEmpty());
    }

    void containerIsReadAgainBeforeItIsOpened()
    {
        QTemporaryDir dir;
        const auto write = [&dir](const QByteArray &content) {
            QFile f(dir.filePath(QStringLiteral("containers.json")));
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(content);
        };
        Target read;
        read.kind = Kind::Container;
        read.profileDir = dir.path();
        read.containerId = 2;
        read.containerName = QStringLiteral("Work");
        read.args = {QStringLiteral("--new-tab"), QStringLiteral("ext+container:name=Work&url=$urlEncoded")};
        read.containersStamp = QStringLiteral("as scanned");
        QVERIFY(containersChanged({read}));

        write(R"({"identities":[{"userContextId":2,"public":true,"name":"Day job"}]})");
        Target renamed = read;
        QVERIFY(refreshContainer(renamed));
        QCOMPARE(renamed.containerName, QStringLiteral("Day job"));
        QCOMPARE(renamed.args.last(), QStringLiteral("ext+container:name=Day%20job&url=$urlEncoded"));

        // Half written: the last list that could be read still counts.
        write("{\"identities\":[{\"userCont"); // moc cannot read this as a raw string
        Target half = read;
        QVERIFY(refreshContainer(half));
        QCOMPARE(half.containerName, QStringLiteral("Day job"));

        write(R"({"identities":[{"userContextId":3,"public":true,"name":"Work"}]})");
        Target deleted = read;
        QVERIFY(!refreshContainer(deleted));
    }

    // Choices saved against an id a row used to have (a snap's single
    // ":default" entry) still apply to it.
    void savedChoicesFollowFormerIds()
    {
        const QString old = QStringLiteral("browser:firefox_firefox:default");
        Target profile;
        profile.id = QStringLiteral("browser:firefox_firefox:abc.default");
        profile.aliasIds = {old};
        Target other;
        other.id = QStringLiteral("browser:other:Default");
        const QList<Target> targets{other, profile};

        Config cfg;
        cfg.hiddenTargetIds = {old};
        cfg.targetAliases.insert(old, QStringLiteral("Mine"));
        cfg.targetOrder = {old, other.id};
        const auto result = applyConfigToTargets(targets, cfg);
        QCOMPARE(result.first().id, profile.id);
        QVERIFY(result.first().hidden);
        QCOMPARE(result.first().customName, QStringLiteral("Mine"));

        // What was saved for the real id wins over the former one.
        cfg.targetAliases.insert(profile.id, QStringLiteral("Newer"));
        QCOMPARE(applyConfigToTargets(targets, cfg).first().customName, QStringLiteral("Newer"));

        // A merged duplicate container is different: it was a second row, and
        // turning only that one off did not turn off the one that is kept.
        Target kept;
        kept.id = QStringLiteral("browser:zen:def:container:6");
        kept.aliasIds = {QStringLiteral("browser:zen:def:container:7")};
        Config dup;
        dup.hiddenTargetIds = kept.aliasIds;
        QVERIFY(!applyConfigToTargets({kept}, dup).first().hidden);
    }

    void findsProfilesOfMoreBrowsers_data()
    {
        QTest::addColumn<bool>("mac");
        QTest::addColumn<QString>("app"); // desktop id, or the bundle's display name
        QTest::addColumn<QString>("bundleId");
        QTest::addColumn<QString>("dataDir"); // under configHome, or Application Support
        const auto row = [](const char *tag, bool mac, const char *app, const char *bundleId, const char *dir) {
            QTest::newRow(tag) << mac << QString::fromLatin1(app) << QString::fromLatin1(bundleId) << QString::fromLatin1(dir);
        };
        row("helium", false, "helium", "", "net.imput.helium");
        row("yandex", false, "yandex-browser", "", "yandex-browser");
        row("chrome beta", false, "google-chrome-beta", "", "google-chrome-beta");
        row("chrome dev", false, "google-chrome-unstable", "", "google-chrome-unstable");
        row("chrome canary", false, "google-chrome-canary", "", "google-chrome-canary");
        row("edge beta", false, "microsoft-edge-beta", "", "microsoft-edge-beta");
        row("edge dev", false, "microsoft-edge-dev", "", "microsoft-edge-dev");
        row("mac edge beta", true, "Microsoft Edge Beta", "com.microsoft.edgemac.Beta", "Microsoft Edge Beta");
        row("mac edge dev", true, "Microsoft Edge Dev", "com.microsoft.edgemac.Dev", "Microsoft Edge Dev");
        row("mac edge canary", true, "Microsoft Edge Canary", "com.microsoft.edgemac.Canary", "Microsoft Edge Canary");
        row("mac helium", true, "Helium", "net.imput.helium", "net.imput.helium");
        row("mac yandex", true, "Yandex", "ru.yandex.desktop.yandex-browser", "Yandex/YandexBrowser");
        row("mac chrome beta", true, "Google Chrome Beta", "com.google.Chrome.beta", "Google/Chrome Beta");
        row("mac chrome dev", true, "Google Chrome Dev", "com.google.Chrome.dev", "Google/Chrome Dev");
        row("mac chrome canary", true, "Google Chrome Canary", "com.google.Chrome.canary", "Google/Chrome Canary");
        row("mac opera gx", true, "Opera GX", "com.operasoftware.OperaGX", "com.operasoftware.OperaGX");
    }

    void findsProfilesOfMoreBrowsers()
    {
        QFETCH(bool, mac);
        QFETCH(QString, app);
        QFETCH(QString, bundleId);
        QFETCH(QString, dataDir);
        if (mac) {
            SKIP_ON_WINDOWS(); // app bundles need the Unix execute bit
        }
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString root = tmp.path();
        auto write = [](const QString &path, const QByteArray &data) {
            QDir().mkpath(QFileInfo(path).path());
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(data);
        };

        DiscoveryPaths p;
        p.home = root + QStringLiteral("/home");
        p.configHome = root + QStringLiteral("/config");
        p.dataHome = root + QStringLiteral("/data");
        QString base = p.configHome;
        if (mac) {
            base = p.applicationSupport = root + QStringLiteral("/support");
            p.bundleDirs = {root + QStringLiteral("/bundles")};
            const QString contents = root + QStringLiteral("/bundles/") + app + QStringLiteral(".app/Contents");
            write(contents + QStringLiteral("/Info.plist"),
                  QStringLiteral("<?xml version=\"1.0\"?><plist version=\"1.0\"><dict>"
                                 "<key>CFBundleIdentifier</key><string>%1</string>"
                                 "<key>CFBundleName</key><string>%2</string>"
                                 "<key>CFBundleExecutable</key><string>run</string>"
                                 "<key>CFBundleURLTypes</key><array><dict><key>CFBundleURLSchemes</key>"
                                 "<array><string>https</string></array></dict></array></dict></plist>")
                      .arg(bundleId, app).toUtf8());
            write(contents + QStringLiteral("/MacOS/run"), "");
            QVERIFY(QFile::setPermissions(contents + QStringLiteral("/MacOS/run"),
                                          QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        } else {
            p.applicationDirs = {root + QStringLiteral("/apps")};
            write(root + QStringLiteral("/apps/") + app + QStringLiteral(".desktop"),
                  QStringLiteral("[Desktop Entry]\nName=Browser\nExec=/usr/bin/%1 %U\nCategories=WebBrowser;\n")
                      .arg(app).toUtf8());
        }
        const QString profile = base + QLatin1Char('/') + dataDir + QStringLiteral("/Profile 1");
        QDir().mkpath(profile);
        write(base + QLatin1Char('/') + dataDir + QStringLiteral("/Local State"),
              R"({"profile":{"info_cache":{"Profile 1":{"name":"Work"}}}})");

        const auto targets = discoverTargets(p);
        QVERIFY(std::any_of(targets.begin(), targets.end(), [&](const Target &t) {
            return t.name == QLatin1String("Work") && t.profileDir == profile;
        }));
        // Edge's private flag is its own, in every channel.
        if (mac && bundleId.startsWith(QLatin1String("com.microsoft."))) {
            QVERIFY(std::any_of(targets.begin(), targets.end(), [](const Target &t) {
                return t.args.contains(QStringLiteral("--inprivate"));
            }));
        }
    }

    void fingerprintPrefersRicherGeckoDataDir()
    {
        // Regression for: when more than one Gecko data-dir candidate has a
        // profiles.ini (e.g. a stale ~/.config/zen left over next to a real
        // ~/.zen), the candidate whose Profile* entries actually resolve to
        // directories on disk must win, not just whichever is checked first.
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString root = tmp.path();

        QDir().mkpath(root + QStringLiteral("/apps"));
        QFile desktop(root + QStringLiteral("/apps/zen.desktop"));
        QVERIFY(desktop.open(QIODevice::WriteOnly));
        desktop.write(QByteArrayLiteral(
            "[Desktop Entry]\n"
            "Name=Zen Browser\n"
            "Exec=/opt/zen-browser-bin/zen-bin %u\n"
            "Icon=zen-browser\n"
            "Type=Application\n"
            "Categories=Network;WebBrowser;\n"
            "MimeType=x-scheme-handler/http;x-scheme-handler/https;\n"));
        desktop.close();

        // configHome/zen: profiles.ini exists but its one entry points at a
        // directory that was never created (score 0).
        QDir().mkpath(root + QStringLiteral("/config/zen"));
        QFile sparse(root + QStringLiteral("/config/zen/profiles.ini"));
        QVERIFY(sparse.open(QIODevice::WriteOnly));
        sparse.write(QByteArrayLiteral(
            "[Profile0]\nName=Sparse\nIsRelative=1\nPath=sparse-profile\n"));
        sparse.close();

        // home/.zen: profiles.ini with two entries whose directories really
        // exist (score 2). This is the one actually in use.
        QDir().mkpath(root + QStringLiteral("/home/.zen/rich1"));
        QDir().mkpath(root + QStringLiteral("/home/.zen/rich2"));
        QVERIFY(QFile(root + QStringLiteral("/home/.zen/rich1/prefs.js")).open(QIODevice::WriteOnly));
        QVERIFY(QFile(root + QStringLiteral("/home/.zen/rich2/prefs.js")).open(QIODevice::WriteOnly));
        QFile rich(root + QStringLiteral("/home/.zen/profiles.ini"));
        QVERIFY(rich.open(QIODevice::WriteOnly));
        rich.write(QByteArrayLiteral(
            "[Profile0]\nName=Rich1\nIsRelative=1\nPath=rich1\n\n"
            "[Profile1]\nName=Rich2\nIsRelative=1\nPath=rich2\n"));
        rich.close();

        DiscoveryPaths p;
        p.home = root + QStringLiteral("/home");
        p.configHome = root + QStringLiteral("/config");
        p.dataHome = root + QStringLiteral("/data");
        p.applicationDirs = {root + QStringLiteral("/apps")};

        const auto targets = discoverTargets(p);
        const qsizetype zenProfileCount = std::count_if(targets.begin(), targets.end(), [](const Target &t) {
            return t.browserName == QLatin1String("Zen") && t.kind == Kind::BrowserProfile && !t.incognito;
        });
        QCOMPARE(zenProfileCount, 2);
        QVERIFY(!std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.name == QLatin1String("Sparse");
        }));
    }

    void applyConfigAliasesAndOrder()
    {
        QList<Target> targets;
        Target a;
        a.id = QStringLiteral("browser:zen:def");
        a.kind = Kind::BrowserProfile;
        a.name = QStringLiteral("Default");
        a.browserName = QStringLiteral("Zen");
        Target b;
        b.id = QStringLiteral("browser:brave:personal");
        b.kind = Kind::BrowserProfile;
        b.name = QStringLiteral("Personal");
        b.browserName = QStringLiteral("Brave");
        Target c;
        c.id = QStringLiteral("pwa:gh");
        c.kind = Kind::Pwa;
        c.name = QStringLiteral("GitHub");
        targets = {a, b, c};

        Config cfg;
        cfg.targetOrder = {QStringLiteral("pwa:gh"), QStringLiteral("browser:brave:personal")};
        cfg.targetAliases.insert(QStringLiteral("browser:zen:def"), QStringLiteral("My Browser"));

        const auto result = applyConfigToTargets(targets, cfg);

        // Alias applied
        const bool hasAlias = std::any_of(result.begin(), result.end(), [](const Target &t) {
            return t.id == QLatin1String("browser:zen:def") && t.customName == QLatin1String("My Browser");
        });
        QVERIFY(hasAlias);

        // Order: listed ids first in listed order, then remaining in original order
        QCOMPARE(result.at(0).id, QStringLiteral("pwa:gh"));
        QCOMPARE(result.at(1).id, QStringLiteral("browser:brave:personal"));
        QCOMPARE(result.at(2).id, QStringLiteral("browser:zen:def"));

        // displayName uses alias
        const bool displayNameUsesAlias = std::any_of(result.begin(), result.end(), [](const Target &t) {
            return t.id == QLatin1String("browser:zen:def") && t.displayName() == QLatin1String("My Browser");
        });
        QVERIFY(displayNameUsesAlias);
    }

    void applyConfigHiddenFlagIsIdempotentAcrossReapplication()
    {
        // Controller::hideTarget()/renameTarget()/moveTarget() reapply
        // config onto the already-applied m_targets list instead of a
        // freshly discovered one (to skip re-scanning everything on a
        // purely cosmetic change), so applyConfigToTargets() must be safe
        // to call more than once on the same list: hiding a target and
        // then un-hiding it must actually clear the flag again, not leave
        // it stuck true from the first call.
        QList<Target> targets;
        Target a;
        a.id = QStringLiteral("browser:zen:def");
        a.kind = Kind::BrowserProfile;
        a.name = QStringLiteral("Default");
        a.browserName = QStringLiteral("Zen");
        targets = {a};

        Config cfg;
        cfg.hiddenTargetIds = {QStringLiteral("browser:zen:def")};
        auto result = applyConfigToTargets(targets, cfg);
        QVERIFY(result.at(0).hidden);

        // Un-hide, then reapply onto the *result* of the first call, the
        // way Controller does.
        cfg.hiddenTargetIds.clear();
        result = applyConfigToTargets(result, cfg);
        QVERIFY(!result.at(0).hidden);
    }

    void applyConfigCustomTargetsAppendAndRemoveOnReapplication()
    {
        // Controller::addCustomTarget()/removeCustomTarget() reapply config
        // onto the already-applied m_targets list instead of a freshly
        // discovered one (to skip re-scanning everything when a custom
        // target is added or removed), so applyConfigToTargets() must
        // append a newly-added custom target when reapplied onto an
        // already-applied list, and must not resurrect a custom target
        // that was removed from config after Controller erased it from the
        // list by id.
        QList<Target> targets;
        Target a;
        a.id = QStringLiteral("browser:zen:def");
        a.kind = Kind::BrowserProfile;
        a.name = QStringLiteral("Default");
        a.browserName = QStringLiteral("Zen");
        targets = {a};

        Config cfg;
        Target c1;
        c1.id = QStringLiteral("custom:first");
        c1.kind = Kind::Custom;
        c1.name = QStringLiteral("First");
        c1.exec = QStringLiteral("/usr/bin/first");
        cfg.customTargets = {c1};

        auto result = applyConfigToTargets(targets, cfg);
        QCOMPARE(result.size(), 2);
        QCOMPARE(result.at(1).id, QStringLiteral("custom:first"));

        // addCustomTarget: append a fresh custom target to config, reapply
        // onto the *result* of the previous call, the way Controller does.
        Target c2;
        c2.id = QStringLiteral("custom:second");
        c2.kind = Kind::Custom;
        c2.name = QStringLiteral("Second");
        c2.exec = QStringLiteral("/usr/bin/second");
        cfg.customTargets.append(c2);
        result = applyConfigToTargets(result, cfg);
        QCOMPARE(result.size(), 3);
        QCOMPARE(result.at(2).id, QStringLiteral("custom:second"));

        // removeCustomTarget: drop the entry from config and erase it from
        // the list by id, then reapply; the removed target must not come
        // back and the remaining entries must be untouched.
        cfg.customTargets = {c2};
        QList<Target> remaining;
        for (const auto &t : result) {
            if (t.id != QLatin1String("custom:first")) {
                remaining.append(t);
            }
        }
        result = applyConfigToTargets(remaining, cfg);
        QCOMPARE(result.size(), 2);
        QCOMPARE(result.at(0).id, QStringLiteral("browser:zen:def"));
        QCOMPARE(result.at(1).id, QStringLiteral("custom:second"));
    }

    void applyConfigHiddenSurvivesFreshDiscoveryForCustomTargets()
    {
        // A hidden custom target must stay hidden after a daemon restart /
        // Rediscover, where applyConfigToTargets runs over a freshly
        // discovered list that does not yet contain the custom target.
        // Regression: the hidden pass used to run before the custom-target
        // merge, so the flag never landed and the row reappeared.
        QList<Target> targets; // fresh discovery: no custom targets yet
        Config cfg;
        Target c1;
        c1.id = QStringLiteral("custom:work");
        c1.kind = Kind::Custom;
        c1.name = QStringLiteral("Work thing");
        c1.exec = QStringLiteral("/usr/bin/thing");
        cfg.customTargets = {c1};
        cfg.hiddenTargetIds = {QStringLiteral("custom:work")};

        const auto result = applyConfigToTargets(targets, cfg);
        QCOMPARE(result.size(), 1);
        QCOMPARE(result.at(0).id, QStringLiteral("custom:work"));
        QVERIFY(result.at(0).hidden);
    }

    void applyConfigEmptyOrderKeepsDiscoveryOrder()
    {
        QList<Target> targets;
        Target a;
        a.id = QStringLiteral("browser:zen:def");
        a.kind = Kind::BrowserProfile;
        a.name = QStringLiteral("Default");
        a.browserName = QStringLiteral("Zen");
        Target b;
        b.id = QStringLiteral("browser:brave:personal");
        b.kind = Kind::BrowserProfile;
        b.name = QStringLiteral("Personal");
        b.browserName = QStringLiteral("Brave");
        targets = {a, b};

        Config cfg;
        const auto result = applyConfigToTargets(targets, cfg);
        QCOMPARE(result.at(0).id, QStringLiteral("browser:zen:def"));
        QCOMPARE(result.at(1).id, QStringLiteral("browser:brave:personal"));
    }

    void applyConfigOrderSkipsMissingIds()
    {
        QList<Target> targets;
        Target a;
        a.id = QStringLiteral("browser:zen:def");
        a.kind = Kind::BrowserProfile;
        a.name = QStringLiteral("Default");
        a.browserName = QStringLiteral("Zen");
        Target b;
        b.id = QStringLiteral("browser:brave:personal");
        b.kind = Kind::BrowserProfile;
        b.name = QStringLiteral("Personal");
        b.browserName = QStringLiteral("Brave");
        targets = {a, b};

        Config cfg;
        cfg.targetOrder = {QStringLiteral("browser:brave:personal"), QStringLiteral("nonexistent:id")};
        const auto result = applyConfigToTargets(targets, cfg);
        QCOMPARE(result.at(0).id, QStringLiteral("browser:brave:personal"));
        QCOMPARE(result.at(1).id, QStringLiteral("browser:zen:def"));
    }

    void moveIdsAmongSiblingsSkipsIncognito()
    {
        QList<Target> targets;
        Target zen;
        zen.id = QStringLiteral("zen");
        zen.kind = Kind::BrowserProfile;
        zen.incognito = false;
        Target zenPrivate;
        zenPrivate.id = QStringLiteral("zen-private");
        zenPrivate.kind = Kind::BrowserProfile;
        zenPrivate.incognito = true;
        Target brave;
        brave.id = QStringLiteral("brave");
        brave.kind = Kind::BrowserProfile;
        brave.incognito = false;
        targets = {zen, zenPrivate, brave};

        const auto result = moveIdsAmongSiblings(targets, {QStringLiteral("brave")}, 0);
        QCOMPARE(result, QStringList({QStringLiteral("brave"), QStringLiteral("zen-private"), QStringLiteral("zen")}));
    }

    void moveIdsAmongSiblingsCrossesKinds()
    {
        // The reorderable set is every non-incognito, non-Action target,
        // so a browser dragged to the top lands above web apps while an
        // Action landmark keeps its slot in the id list.
        QList<Target> targets;
        Target zen;
        zen.id = QStringLiteral("zen");
        zen.kind = Kind::BrowserProfile;
        Target pwa;
        pwa.id = QStringLiteral("pwa:gh");
        pwa.kind = Kind::Pwa;
        Target action;
        action.id = QStringLiteral("action:copy");
        action.kind = Kind::Action;
        Target brave;
        brave.id = QStringLiteral("brave");
        brave.kind = Kind::BrowserProfile;
        targets = {zen, pwa, action, brave};

        const auto result = moveIdsAmongSiblings(targets, {QStringLiteral("brave")}, 0);
        QCOMPARE(result, QStringList({QStringLiteral("brave"),
                                      QStringLiteral("zen"),
                                      QStringLiteral("action:copy"),
                                      QStringLiteral("pwa:gh")}));
    }

    void moveIdsAmongSiblingsUnknownId()
    {
        QList<Target> targets;
        Target zen;
        zen.id = QStringLiteral("zen");
        zen.kind = Kind::BrowserProfile;
        Target brave;
        brave.id = QStringLiteral("brave");
        brave.kind = Kind::BrowserProfile;
        targets = {zen, brave};

        const auto result = moveIdsAmongSiblings(targets, {QStringLiteral("nonexistent")}, 0);
        QCOMPARE(result, QStringList({QStringLiteral("zen"), QStringLiteral("brave")}));
    }

    void moveIdsAmongSiblingsClampsIndex()
    {
        QList<Target> targets;
        Target zen;
        zen.id = QStringLiteral("zen");
        zen.kind = Kind::BrowserProfile;
        Target brave;
        brave.id = QStringLiteral("brave");
        brave.kind = Kind::BrowserProfile;
        Target firefox;
        firefox.id = QStringLiteral("firefox");
        firefox.kind = Kind::BrowserProfile;
        targets = {zen, brave, firefox};

        const auto result = moveIdsAmongSiblings(targets, {QStringLiteral("zen")}, 99);
        QCOMPARE(result, QStringList({QStringLiteral("brave"), QStringLiteral("firefox"), QStringLiteral("zen")}));
    }

    void moveIdsAmongSiblingsMovesABlock_data()
    {
        QTest::addColumn<QString>("ids");
        QTest::addColumn<int>("index");
        QTest::addColumn<QString>("expected");
        // "p" is incognito and "x" an action: both keep their slots.
        QTest::newRow("bottom to top") << QStringLiteral("d e") << 0 << QStringLiteral("d e p a x b c");
        QTest::newRow("apart, gathered in current order") << QStringLiteral("e a") << 1 << QStringLiteral("b a p e x c d");
        QTest::newRow("index past the end") << QStringLiteral("a b") << 99 << QStringLiteral("c d p e x a b");
        QTest::newRow("negative index") << QStringLiteral("c") << -4 << QStringLiteral("c a p b x d e");
        QTest::newRow("landmarks and unknown ids ignored") << QStringLiteral("p x nope b") << 0 << QStringLiteral("b a p c x d e");
        QTest::newRow("nothing to move") << QStringLiteral("nope") << 0 << QStringLiteral("a b p c x d e");
    }

    void moveIdsAmongSiblingsMovesABlock()
    {
        QFETCH(QString, ids);
        QFETCH(int, index);
        QFETCH(QString, expected);
        QList<Target> targets;
        for (const QString &id : QStringLiteral("a b p c x d e").split(QLatin1Char(' '))) {
            Target t;
            t.id = id;
            t.incognito = id == QLatin1String("p");
            t.kind = id == QLatin1String("x") ? Kind::Action : Kind::BrowserProfile;
            targets << t;
        }
        QCOMPARE(moveIdsAmongSiblings(targets, ids.split(QLatin1Char(' ')), index).join(QLatin1Char(' ')), expected);
    }

    // A turned-off browser hides every row it has, by browserId and not by
    // parsing ids, and keeps its rows' places out of a reorder.
    void hiddenBrowserHidesItsRowsAndKeepsTheirSlots()
    {
        const auto row = [](const char *id, const char *browser) {
            Target t;
            t.id = QString::fromLatin1(id);
            t.browserId = QString::fromLatin1(browser);
            return t;
        };
        const QList<Target> targets = {row("browser:macapp:x:default", "macapp:x"), row("browser:ff:a", "ff"),
                                       row("browser:ff:a:container:1", "ff"), row("browser:ch:Default", "ch")};
        Config cfg;
        cfg.hiddenBrowsers = {QStringLiteral("ff")};
        cfg.hiddenTargetIds = {QStringLiteral("browser:ch:Default")};
        auto result = applyConfigToTargets(targets, cfg);
        QVERIFY(!result.at(0).hidden);
        QVERIFY(result.at(1).hidden && result.at(1).browserHidden);
        QVERIFY(result.at(2).hidden && result.at(2).browserHidden);
        QVERIFY(result.at(3).hidden && !result.at(3).browserHidden);

        // Index 1 counts only the rows the list shows.
        QCOMPARE(moveIdsAmongSiblings(result, {QStringLiteral("browser:macapp:x:default")}, 1),
                 (QStringList{QStringLiteral("browser:ch:Default"), QStringLiteral("browser:ff:a"),
                              QStringLiteral("browser:ff:a:container:1"), QStringLiteral("browser:macapp:x:default")}));

        cfg.hiddenBrowsers.clear();
        result = applyConfigToTargets(result, cfg);
        QVERIFY(!result.at(1).hidden && !result.at(2).hidden && !result.at(1).browserHidden);
        QVERIFY(result.at(3).hidden);
    }

    void nativeExecFlagsDoNotLeakIntoArgv()
    {
        // Regression for issue #12: a native Exec= line's own flags must
        // not be prepended to Lane's argv. For
        // "Exec=/usr/bin/firefox --new-window %u" the rebuilt argv used to
        // start with "--new-window", which then ate "--profile" as the
        // URL to open. Only Flatpak entries keep their Exec= prefix.
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString root = tmp.path();

        QDir().mkpath(root + QStringLiteral("/apps"));
        QFile desktop(root + QStringLiteral("/apps/firefox.desktop"));
        QVERIFY(desktop.open(QIODevice::WriteOnly));
        desktop.write(QByteArrayLiteral(
            "[Desktop Entry]\n"
            "Name=Firefox\n"
            "Exec=/usr/bin/firefox --new-window %u\n"
            "Icon=firefox\n"
            "Type=Application\n"
            "Categories=Network;WebBrowser;\n"
            "MimeType=x-scheme-handler/http;x-scheme-handler/https;\n"));
        desktop.close();

        copyTree(fixtureRoot() + QStringLiteral("/gecko/firefox"),
                  root + QStringLiteral("/config/mozilla/firefox"));

        DiscoveryPaths p;
        p.home = root + QStringLiteral("/home");
        p.configHome = root + QStringLiteral("/config");
        p.dataHome = root + QStringLiteral("/data");
        p.applicationDirs = {root + QStringLiteral("/apps")};

        const auto targets = discoverTargets(p);
        const auto def = std::find_if(targets.begin(), targets.end(), [](const Target &t) {
            return t.browserName == QLatin1String("Firefox") && t.kind == Kind::BrowserProfile && !t.incognito;
        });
        QVERIFY(def != targets.end());
        QCOMPARE(def->exec, QStringLiteral("/usr/bin/firefox"));
        QVERIFY(!def->args.contains(QStringLiteral("--new-window")));
        QVERIFY(def->args.contains(QStringLiteral("--new-tab")));
    }

    void envWrappedExecUnwrapsToRealProgram()
    {
        // "Exec=env MOZ_X11=1 firefox %u" must discover as firefox, not as
        // exec=env (which the launcher's interpreter blocklist rejects, so
        // the target would appear in settings but fail on every launch).
        // An Exec= that unwraps to no program at all is dropped entirely.
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString root = tmp.path();

        QDir().mkpath(root + QStringLiteral("/apps"));
        QFile desktop(root + QStringLiteral("/apps/firefox.desktop"));
        QVERIFY(desktop.open(QIODevice::WriteOnly));
        desktop.write(QByteArrayLiteral(
            "[Desktop Entry]\n"
            "Name=Firefox\n"
            "Exec=env MOZ_X11=1 firefox %u\n"
            "Icon=firefox\n"
            "Type=Application\n"
            "Categories=Network;WebBrowser;\n"
            "MimeType=x-scheme-handler/http;x-scheme-handler/https;\n"));
        desktop.close();

        QFile dead(root + QStringLiteral("/apps/dead.desktop"));
        QVERIFY(dead.open(QIODevice::WriteOnly));
        dead.write(QByteArrayLiteral(
            "[Desktop Entry]\n"
            "Name=Dead\n"
            "Exec=env MOZ_X11=1\n"
            "Type=Application\n"
            "Categories=Network;WebBrowser;\n"
            "MimeType=x-scheme-handler/http;\n"));
        dead.close();

        copyTree(fixtureRoot() + QStringLiteral("/gecko/firefox"),
                  root + QStringLiteral("/config/mozilla/firefox"));

        DiscoveryPaths p;
        p.home = root + QStringLiteral("/home");
        p.configHome = root + QStringLiteral("/config");
        p.dataHome = root + QStringLiteral("/data");
        p.applicationDirs = {root + QStringLiteral("/apps")};

        const auto targets = discoverTargets(p);
        const auto def = std::find_if(targets.begin(), targets.end(), [](const Target &t) {
            return t.browserName == QLatin1String("Firefox") && t.kind == Kind::BrowserProfile && !t.incognito;
        });
        QVERIFY(def != targets.end());
        QCOMPARE(def->exec, QStringLiteral("firefox"));
        QVERIFY(!def->args.contains(QStringLiteral("MOZ_X11=1")));
        QCOMPARE(def->environment, QStringList{QStringLiteral("MOZ_X11=1")});
        QVERIFY(!std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.id.contains(QLatin1String("dead"));
        }));
    }

    void envWrappedExecSkipsEnvOptionFlags()
    {
        // `env -i firefox`, `env -u FOO firefox`, `env -C / firefox`,
        // `env -- firefox`, `env -a NAME firefox` (--argv0), and bundled
        // short options like `env -iu FOO firefox` must all unwrap to
        // firefox: env's own option flags, and any value they consume,
        // are not the program. Previously `env -i` unwrapped to
        // program=-i, a dead target that could never launch.
        //
        // `env -S '...'` takes a single shell-syntax string this parser
        // does not interpret; guessing at its tokens could pick one of
        // its words as the program, so the whole entry is dropped
        // instead.
        //
        // Each fixture is discovered on its own (its own applicationDirs
        // entry) rather than all together: discoverTargets() groups
        // desktop files that resolve to the same browser+profile-store
        // signature into one canonical target, which would silently hide
        // a broken unwrap in any but the "most canonical" desktop file.
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString root = tmp.path();

        copyTree(fixtureRoot() + QStringLiteral("/gecko/firefox"),
                  root + QStringLiteral("/config/mozilla/firefox"));

        struct Entry {
            QString id;
            QByteArray execLine; // "%EXEC%" stands in for the real program token
            QString expectedExec; // empty means the entry must not appear at all
        };
        const QList<Entry> entries = {
            {QStringLiteral("firefox"), QByteArrayLiteral("env -i %EXEC% %u"), QStringLiteral("firefox")},
            {QStringLiteral("firefox2"), QByteArrayLiteral("env -u MOZ_X11 %EXEC% %u"), QStringLiteral("firefox")},
            {QStringLiteral("firefox3"), QByteArrayLiteral("env --chdir=/ MOZ_X11=1 %EXEC% %u"), QStringLiteral("firefox")},
            {QStringLiteral("firefox4"), QByteArrayLiteral("env -- MOZ_X11=1 %EXEC% %u"), QStringLiteral("firefox")},
            {QStringLiteral("argv0"), QByteArrayLiteral("env -a myname %EXEC% %u"), QStringLiteral("firefox")},
            {QStringLiteral("bundledShortOpts"), QByteArrayLiteral("env -iu MOZ_X11 %EXEC% %u"), QStringLiteral("firefox")},
            {QStringLiteral("splitString"), QByteArrayLiteral("env -S '%EXEC% --kiosk' %u"), QString()},
            {QStringLiteral("dead"), QByteArrayLiteral("env -i"), QString()},
            {QStringLiteral("bareDashTerminator"), QByteArrayLiteral("env - %EXEC% %u"), QStringLiteral("firefox")},
            // Distinguishes correct "-" terminator handling from just
            // silently no-op'ing on the empty short-opt cluster: once
            // option scanning is over, GNU env treats the next token as
            // the program even if it looks like a flag (verified against
            // real `env - --debug ... prog`, which tries to exec
            // "--debug" and fails). If "-" wrongly kept option scanning
            // alive, "--verbose" would be recognized and skipped, and
            // this would resolve to firefox instead of the literal "--verbose" token.
            {QStringLiteral("bareDashThenFlagLikeToken"), QByteArrayLiteral("env - --verbose %EXEC% %u"), QStringLiteral("--verbose")},
            {QStringLiteral("listSignalHandling"), QByteArrayLiteral("env --list-signal-handling %EXEC% %u"), QStringLiteral("firefox")},
            {QStringLiteral("blockDefaultIgnoreSignal"),
             QByteArrayLiteral("env --block-signal --default-signal=INT --ignore-signal %EXEC% %u"), QStringLiteral("firefox")},
            {QStringLiteral("chdirEquals"), QByteArrayLiteral("env --chdir=/tmp %EXEC% %u"), QStringLiteral("firefox")},
            {QStringLiteral("chdirSpace"), QByteArrayLiteral("env --chdir /tmp %EXEC% %u"), QStringLiteral("firefox")},
            {QStringLiteral("verboseWithValue"), QByteArrayLiteral("env --verbose=x %EXEC% %u"), QString()},
            // GNU env declares --list-signal-handling no_argument, so the
            // =value form must fail closed like --verbose=x does.
            {QStringLiteral("listSignalHandlingWithValue"), QByteArrayLiteral("env --list-signal-handling=x %EXEC% %u"), QString()},
            {QStringLiteral("chdirNoProgram"), QByteArrayLiteral("env --chdir=/tmp %u"), QString()},
            // --default-signal etc. already resolve via exact match
            // (envLongOptOptionalValue); this fixture just pins that the
            // standalone case (not combined with --block-signal/
            // --ignore-signal as blockDefaultIgnoreSignal exercises) also
            // unwraps correctly.
            {QStringLiteral("defaultSignalStandalone"), QByteArrayLiteral("env --default-signal=PIPE %EXEC% %u"), QStringLiteral("firefox")},
            // getopt_long-style unambiguous long-option abbreviations:
            // "--ignore-env" is a prefix of exactly one known option
            // (--ignore-environment), so it resolves the same as the full
            // name would.
            {QStringLiteral("ignoreEnvAbbrev"), QByteArrayLiteral("env --ignore-env %EXEC% %u"), QStringLiteral("firefox")},
            // "--chd" is a prefix of exactly one known option (--chdir,
            // value-taking), and the value ("/tmp") must still be consumed
            // as that option's argument, not mistaken for the program.
            {QStringLiteral("chdirAbbrev"), QByteArrayLiteral("env --chd /tmp %EXEC% %u"), QStringLiteral("firefox")},
            // Not a prefix of any known option at all: must fail closed
            // like any other unrecognized long option.
            {QStringLiteral("bogusLongOpt"), QByteArrayLiteral("env --bogus %EXEC% %u"), QString()},
            // "--i" is a prefix of two known options (--ignore-environment
            // and --ignore-signal): real getopt_long treats that as an
            // ambiguous-option error, so this parser must fail closed
            // exactly like an unrecognized option rather than guessing
            // between them.
            {QStringLiteral("ambiguousIPrefix"), QByteArrayLiteral("env --i %EXEC% %u"), QString()},
            // --verbose is not a real GNU env option (env's -v/--debug
            // covers verbose/debug output); now that it has been dropped
            // from the no-value allowlist, it must fail closed like any
            // other unrecognized long option instead of being silently
            // accepted.
            {QStringLiteral("verboseNoLongerRecognized"), QByteArrayLiteral("env --verbose %EXEC% %u"), QString()},
        };

        for (const auto &entry : entries) {
            QByteArray execLine = entry.execLine;
            execLine.replace("%EXEC%", "firefox");

            const QString appsDir = root + QStringLiteral("/apps-") + entry.id;
            QDir().mkpath(appsDir);
            QFile desktop(appsDir + QStringLiteral("/app.desktop"));
            QVERIFY(desktop.open(QIODevice::WriteOnly));
            desktop.write(QByteArrayLiteral("[Desktop Entry]\nName=Firefox\nIcon=firefox\nType=Application\n"
                                             "Categories=Network;WebBrowser;\n"
                                             "MimeType=x-scheme-handler/http;x-scheme-handler/https;\nExec=")
                          + execLine + QByteArrayLiteral("\n"));
            desktop.close();

            DiscoveryPaths p;
            p.home = root + QStringLiteral("/home");
            p.configHome = root + QStringLiteral("/config");
            p.dataHome = root + QStringLiteral("/data");
            p.applicationDirs = {appsDir};

            const auto targets = discoverTargets(p);
            const auto found = std::find_if(targets.begin(), targets.end(), [](const Target &t) {
                return t.browserName == QLatin1String("Firefox") && t.kind == Kind::BrowserProfile && !t.incognito;
            });

            if (entry.expectedExec.isEmpty()) {
                QVERIFY2(found == targets.end(), qPrintable(entry.id));
            } else {
                QVERIFY2(found != targets.end(), qPrintable(entry.id));
                QCOMPARE(found->exec, entry.expectedExec);
            }
        }
    }

    void execPrefixHonorsQuotedArgs()
    {
        // A quoted argument in Exec= must survive as one argv token:
        // --command="zen browser" is a single flatpak argument, not two.
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString root = tmp.path();

        QDir().mkpath(root + QStringLiteral("/apps"));
        QFile desktop(root + QStringLiteral("/apps/app.zen_browser.zen.desktop"));
        QVERIFY(desktop.open(QIODevice::WriteOnly));
        desktop.write(QByteArrayLiteral(
            "[Desktop Entry]\n"
            "Name=Zen Browser\n"
            "Exec=/usr/bin/flatpak run --command=\"zen browser\" app.zen_browser.zen %u\n"
            "Icon=app.zen_browser.zen\n"
            "Type=Application\n"
            "Categories=Network;WebBrowser;\n"
            "MimeType=x-scheme-handler/http;x-scheme-handler/https;\n"));
        desktop.close();

        copyTree(fixtureRoot() + QStringLiteral("/gecko/zen"),
                  root + QStringLiteral("/home/.var/app/app.zen_browser.zen/.zen"));

        DiscoveryPaths p;
        p.home = root + QStringLiteral("/home");
        p.configHome = root + QStringLiteral("/config");
        p.dataHome = root + QStringLiteral("/data");
        p.applicationDirs = {root + QStringLiteral("/apps")};

        const auto targets = discoverTargets(p);
        const auto zenDefault = std::find_if(targets.begin(), targets.end(), [](const Target &t) {
            return t.browserName == QLatin1String("Zen") && t.isBrowserDefault && !t.incognito;
        });
        QVERIFY(zenDefault != targets.end());
        QVERIFY(zenDefault->args.contains(QStringLiteral("--command=zen browser")));
        QVERIFY(!zenDefault->args.contains(QStringLiteral("browser\"")));
        QVERIFY(zenDefault->args.contains(QStringLiteral("app.zen_browser.zen")));
    }

    void chromiumSkipsMissingProfileDirs()
    {
        // Regression: info_cache entries whose profile directory no longer
        // exists must not become dead targets. "Default" is exempt because
        // chromium creates it on first launch.
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString root = tmp.path();

        QDir().mkpath(root + QStringLiteral("/apps"));
        QFile desktop(root + QStringLiteral("/apps/brave-browser.desktop"));
        QVERIFY(desktop.open(QIODevice::WriteOnly));
        desktop.write(QByteArrayLiteral(
            "[Desktop Entry]\n"
            "Name=Brave Browser\n"
            "Exec=/usr/bin/brave %u\n"
            "Icon=brave\n"
            "Type=Application\n"
            "Categories=Network;WebBrowser;\n"
            "MimeType=x-scheme-handler/http;x-scheme-handler/https;\n"));
        desktop.close();

        const QString dataDir = root + QStringLiteral("/config/BraveSoftware/Brave-Browser");
        QDir().mkpath(dataDir);
        QFile localState(dataDir + QStringLiteral("/Local State"));
        QVERIFY(localState.open(QIODevice::WriteOnly));
        localState.write(QByteArrayLiteral(
            "{\"profile\":{\"info_cache\":{"
            "\"Default\":{\"name\":\"Person 1\"},"
            "\"Profile 9\":{\"name\":\"Ghost\"}"
            "}}}"));
        localState.close();

        DiscoveryPaths p;
        p.home = root + QStringLiteral("/home");
        p.configHome = root + QStringLiteral("/config");
        p.dataHome = root + QStringLiteral("/data");
        p.applicationDirs = {root + QStringLiteral("/apps")};

        const auto targets = discoverTargets(p);
        QVERIFY(std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.browserName == QLatin1String("Brave") && t.profileKey == QLatin1String("Default");
        }));
        QVERIFY(!std::any_of(targets.begin(), targets.end(), [](const Target &t) {
            return t.profileKey == QLatin1String("Profile 9") || t.name == QLatin1String("Ghost");
        }));
    }

    // A converter that floods stdout past the bound must be killed and
    // return empty. Waiting for exit then checking size would let the
    // flood sit in QProcess buffers first; this is the regression the
    // stream-bounded path exists to catch.
    void readStdoutBoundedKillsPastLimit()
    {
        SKIP_ON_WINDOWS();
        QProcess flood;
        flood.setProcessChannelMode(QProcess::SeparateChannels);
        // ~64 KiB of 'x' per write, well over a 4 KiB test bound.
        // `yes` floods stdout forever; available on Linux and macOS CI.
        flood.start(QStringLiteral("yes"), {QStringLiteral("x")});
        QVERIFY(flood.waitForStarted(2000));
        const QByteArray got = readStdoutBounded(flood, 4096, 5000);
        QVERIFY(got.isEmpty());
        QCOMPARE(flood.state(), QProcess::NotRunning);
    }

    void readStdoutBoundedKeepsSmallOutput()
    {
        SKIP_ON_WINDOWS();
        QProcess echo;
        echo.setProcessChannelMode(QProcess::SeparateChannels);
        echo.start(QStringLiteral("/bin/echo"), {QStringLiteral("-n"), QStringLiteral("ok")});
        QVERIFY(echo.waitForStarted(2000));
        QCOMPARE(readStdoutBounded(echo, 4096, 5000), QByteArrayLiteral("ok"));
    }
};

QTEST_MAIN(DiscoveryTest)
#include "test_discovery.moc"
