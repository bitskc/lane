#include "core/launcher.h"

#include <QFile>
#include <QFileDevice>
#include <QTemporaryDir>
#include <QTest>

using namespace Lane;

// For cases built on shell scripts, symbolic links or Flatpak.
#ifdef Q_OS_WIN
#define SKIP_ON_WINDOWS() QSKIP("needs a Unix system")
#else
#define SKIP_ON_WINDOWS() (void)0
#endif

// Writes a small executable script that dumps its own environment to
// outPath. Invoked directly as target.exec (not via /bin/sh -c), so it is
// not one of the interpreter basenames isBlockedInterpreter() refuses, and
// this exercises the exact QProcess::startDetached() path launchTarget()
// uses for a real destination.
static QString writeDumpEnvScript(const QTemporaryDir &dir, const QString &name, const QString &outPath)
{
    const QString path = dir.filePath(name);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return {};
    }
    // Write then rename: the shell creates a redirect target before env
    // writes into it, so a waiter polling exists() could read an empty
    // file. rename() makes existence imply complete content.
    f.write(QStringLiteral("#!/bin/sh\nenv > '%1.tmp' && mv '%1.tmp' '%1'\n").arg(outPath).toUtf8());
    f.close();
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    return path;
}

class LauncherTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void newWindowKeepsTheUrlLastAndWhole()
    {
        Target t;
        t.id = QStringLiteral("browser:x");
        t.kind = Kind::BrowserProfile;
        const QString url = QStringLiteral("https://example.com/a b?x=1&y=--new-tab");
        const QString flag = QStringLiteral("--new-window");

        t.engine = Engine::Gecko;
        t.args = {QStringLiteral("run"), QStringLiteral("app.zen_browser.zen"), QStringLiteral("--profile"),
                  QStringLiteral("/p"), QStringLiteral("--new-tab"), QStringLiteral("$url")};
        QCOMPARE(expandArgs(newWindowVariant(t), url),
                 (QStringList{QStringLiteral("run"), QStringLiteral("app.zen_browser.zen"), QStringLiteral("--profile"),
                              QStringLiteral("/p"), flag, url}));

        t.engine = Engine::Chromium;
        t.args = {QStringLiteral("--profile-directory=Default"), QStringLiteral("$url")};
        QCOMPARE(expandArgs(newWindowVariant(t), url),
                 (QStringList{QStringLiteral("--profile-directory=Default"), flag, url}));

        t.kind = Kind::Container;
        QVERIFY(newWindowVariant(t).id.isEmpty());
        t.kind = Kind::BrowserProfile;
        for (Engine engine : {Engine::Generic, Engine::Pwa, Engine::Action}) {
            t.engine = engine;
            QVERIFY(newWindowVariant(t).id.isEmpty());
        }
    }

    void expandsUrlPlaceholder()
    {
        Target t;
        t.args = {QStringLiteral("-P"), QStringLiteral("Work"), QStringLiteral("--new-tab"), QStringLiteral("$url")};
        const auto args = expandArgs(t, QStringLiteral("https://example.com"));
        QCOMPARE(args.last(), QStringLiteral("https://example.com"));
        QCOMPARE(args.size(), 4);
    }

    void expandsUrlEncodedPlaceholder()
    {
        Target t;
        t.args = {QStringLiteral("--profile"), QStringLiteral("/prof"), QStringLiteral("--new-tab"),
                   QStringLiteral("ext+container:name=Work&url=$urlEncoded")};
        const auto args = expandArgs(t, QStringLiteral("https://example.com/a b?x=1&y=2"));
        QCOMPARE(args.size(), 4);
        QCOMPARE(args.last(),
                 QStringLiteral("ext+container:name=Work&url=https%3A%2F%2Fexample.com%2Fa%20b%3Fx%3D1%26y%3D2"));
    }

    void urlEncodedPlaceholderEscapesUnicode()
    {
        Target t;
        t.args = {QStringLiteral("--new-tab"), QStringLiteral("ext+container:name=Dev&url=$urlEncoded")};
        const auto args = expandArgs(t, QString::fromUtf8("https://example.com/caf\xc3\xa9"));
        QVERIFY(!args.last().contains(QString::fromUtf8("caf\xc3\xa9")));
        QVERIFY(args.last().contains(QStringLiteral("caf%C3%A9")));
    }

    void urlEncodedPlaceholderNeverInjectsNewline()
    {
        Target t;
        t.args = {QStringLiteral("ext+container:name=Dev&url=$urlEncoded")};
        // Percent-encoding keeps the substitution inside a single argv
        // token rather than letting a raw newline slip through.
        const auto args = expandArgs(t, QStringLiteral("https://example.com/\nrm -rf"));
        QCOMPARE(args.size(), 1);
        QVERIFY(!args.first().contains(QLatin1Char('\n')));
        QVERIFY(!args.first().contains(QLatin1Char(' ')));
    }

    void percentUDoesNotMatchLongerToken()
    {
        Target t;
        t.args = {QStringLiteral("--user-data-dir=%user"), QStringLiteral("%u"), QStringLiteral("--url=%u")};
        const auto args = expandArgs(t, QStringLiteral("https://example.com"));
        QCOMPARE(args.at(0), QStringLiteral("--user-data-dir=%user"));
        QCOMPARE(args.at(1), QStringLiteral("https://example.com"));
        QCOMPARE(args.at(2), QStringLiteral("--url=https://example.com"));
    }

    void appendsWhenMissing()
    {
        Target t;
        t.args = {QStringLiteral("--incognito")};
        const auto args = expandArgs(t, QStringLiteral("https://x.test"));
        QCOMPARE(args, QStringList({QStringLiteral("--incognito"), QStringLiteral("https://x.test")}));
    }

    void pwaUrlFlag()
    {
        Target t;
        t.kind = Kind::Pwa;
        t.args = {QStringLiteral("site"), QStringLiteral("launch"), QStringLiteral("ULID"), QStringLiteral("--url"), QStringLiteral("$url")};
        const auto args = expandArgs(t, QStringLiteral("https://claude.ai/new"));
        QCOMPARE(args.last(), QStringLiteral("https://claude.ai/new"));
    }

    void rejectsShellCustomCommand()
    {
        Target t;
        QString error;
        QVERIFY(!parseCustomCommand(QStringLiteral("bash -c 'rm -rf /'"), &t, &error));
        QVERIFY(!error.isEmpty());
        error.clear();
        QVERIFY(!parseCustomCommand(QStringLiteral("python3 -c 'print(1)'"), &t, &error));
        QVERIFY(!error.isEmpty());
    }

    void rejectedCustomCommandErrorsAreDistinctAndActionable()
    {
        // Controller::addCustomTarget surfaces this string verbatim in the
        // "Add custom app" UI, so it must say something a user can act on,
        // and it must differ per failure reason rather than one generic string.
        Target t;
        QString emptyError;
        QVERIFY(!parseCustomCommand(QStringLiteral("   "), &t, &emptyError));
        QVERIFY(!emptyError.isEmpty());

        QString missingError;
        QVERIFY(!parseCustomCommand(QStringLiteral("this-binary-does-not-exist-anywhere --flag"), &t, &missingError));
        QVERIFY(!missingError.isEmpty());

        QString shellError;
#ifdef Q_OS_WIN // where bash may be missing
        QVERIFY(!parseCustomCommand(QStringLiteral("cmd.exe /c dir"), &t, &shellError));
#else
        QVERIFY(!parseCustomCommand(QStringLiteral("bash -c 'rm -rf /'"), &t, &shellError));
#endif
        QVERIFY(!shellError.isEmpty());

        QVERIFY(emptyError != missingError);
        QVERIFY(missingError != shellError);
        QVERIFY(emptyError != shellError);
    }

    void refusesFileUrlLaunch()
    {
        Target t;
        t.exec = QStringLiteral("/usr/bin/true");
        t.args = {QStringLiteral("$url")};
        QVERIFY(!launchTarget(t, QStringLiteral("file:///etc/passwd")));
        QVERIFY(!launchTarget(t, QStringLiteral("javascript:alert(1)")));
    }

    void launchTargetRejectsBlockedInterpreterEvenWithoutParsing()
    {
        // Built directly on a Target, bypassing parseCustomCommand entirely,
        // e.g. as if loaded straight from a hand-edited config.json.
        Target t;
        t.kind = Kind::Custom;
        t.exec = QStringLiteral("/bin/sh");
        t.args = {QStringLiteral("-c"), QStringLiteral("echo pwned"), QStringLiteral("$url")};
        QVERIFY(!launchTarget(t, QStringLiteral("https://example.com")));
    }

    void launchTargetRejectsSymlinkToBlockedInterpreter()
    {
        SKIP_ON_WINDOWS();
        // Proven bypass: exec's own basename is innocuous, but it is a
        // symlink to a blocked interpreter. isBlockedInterpreter() alone
        // (a plain basename check on t.exec) sails straight through this;
        // only walking the symlink's actual target catches it.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString linkPath = dir.filePath(QStringLiteral("totally-a-browser"));
        QVERIFY(QFile::link(QStringLiteral("/bin/sh"), linkPath));

        Target t;
        t.kind = Kind::Custom;
        t.exec = linkPath;
        t.args = {QStringLiteral("-c"), QStringLiteral("echo pwned"), QStringLiteral("$url")};
        QVERIFY(!launchTarget(t, QStringLiteral("https://example.com")));
    }

    void launchTargetRejectsEnvReExecWrapper()
    {
        // Second proven bypass: exec itself is never a blocked
        // interpreter, only a wrapper (env) that re-execs one named in
        // its own args. Closed by blocking the wrapper binary itself
        // rather than trying to parse argv; see blockedInterpreters() in
        // launcher.cpp for the accepted residual risk.
        Target t;
        t.kind = Kind::Custom;
        t.exec = QStringLiteral("/usr/bin/env");
        t.args = {QStringLiteral("bash"), QStringLiteral("-c"), QStringLiteral("echo pwned"), QStringLiteral("$url")};
        QVERIFY(!launchTarget(t, QStringLiteral("https://example.com")));
    }

    // Reads back what a real detached child saw, rather than trusting that
    // startDetached() honours setProcessEnvironment(). The script is invoked directly
    // (not via /bin/sh, which isBlockedInterpreter() refuses) so this
    // exercises exactly the same launchTarget() path a real browser target
    // would take.
    void launchTargetSetsActivationTokenForDetachedSpawn()
    {
        SKIP_ON_WINDOWS();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString outPath = dir.filePath(QStringLiteral("env-with-token.txt"));
        const QString script = writeDumpEnvScript(dir, QStringLiteral("dump-with-token"), outPath);
        QVERIFY(!script.isEmpty());

        Target t;
        t.kind = Kind::Custom;
        t.exec = script;
        QVERIFY(launchTarget(t, QStringLiteral("https://example.com"), QStringLiteral("proof-token-xyz")));

        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(outPath), 2000);
        QFile f(outPath);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(f.readAll().contains("proof-token-xyz"));
    }

    // No token supplied: the child's environment must be exactly as before,
    // not carrying a stray XDG_ACTIVATION_TOKEN from some earlier launch.
    void launchTargetLeavesEnvironmentUntouchedWithoutToken()
    {
        SKIP_ON_WINDOWS();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString outPath = dir.filePath(QStringLiteral("env-without-token.txt"));
        const QString script = writeDumpEnvScript(dir, QStringLiteral("dump-without-token"), outPath);
        QVERIFY(!script.isEmpty());

        Target t;
        t.kind = Kind::Custom;
        t.exec = script;
        QVERIFY(launchTarget(t, QStringLiteral("https://example.com")));

        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(outPath), 2000);
        QFile f(outPath);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(!f.readAll().contains("XDG_ACTIVATION_TOKEN"));
    }

    // A fake `flatpak` executable: basename "flatpak" is legitimately not
    // in blockedInterpreters() (real browser desktop entries launch
    // through `flatpak run`), so its argv needs its own inspection.
    void launchTargetRejectsFlatpakCommandShell()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString flatpak = writeDumpEnvScript(dir, QStringLiteral("flatpak"),
                                                   dir.filePath(QStringLiteral("out.txt")));
        QVERIFY(!flatpak.isEmpty());

        Target t;
        t.kind = Kind::Custom;
        t.exec = flatpak;
        t.args = {QStringLiteral("run"), QStringLiteral("--command=sh"),
                  QStringLiteral("app.zen_browser.zen"), QStringLiteral("$url")};
        QVERIFY(!launchTarget(t, QStringLiteral("https://example.com")));

        // Same bypass with --command as a separate token.
        t.args = {QStringLiteral("run"), QStringLiteral("--command"), QStringLiteral("bash"),
                  QStringLiteral("app.zen_browser.zen"), QStringLiteral("$url")};
        QVERIFY(!launchTarget(t, QStringLiteral("https://example.com")));
    }

    void launchTargetRejectsFlatpakRunWithoutAppId()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString flatpak = writeDumpEnvScript(dir, QStringLiteral("flatpak"),
                                                   dir.filePath(QStringLiteral("out.txt")));
        QVERIFY(!flatpak.isEmpty());

        Target t;
        t.kind = Kind::Custom;
        t.exec = flatpak;
        t.args = {QStringLiteral("run"), QStringLiteral("--command=zen"), QStringLiteral("$url")};
        QVERIFY(!launchTarget(t, QStringLiteral("https://example.com")));
    }

    void launchTargetAllowsLegitFlatpakRun()
    {
        SKIP_ON_WINDOWS();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString outPath = dir.filePath(QStringLiteral("flatpak-args.txt"));
        const QString script = dir.filePath(QStringLiteral("flatpak"));
        QFile f(script);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
        f.write(QStringLiteral("#!/bin/sh\nprintf '%s\\n' \"$@\" > '%1'\n").arg(outPath).toUtf8());
        f.close();
        QFile::setPermissions(script, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);

        Target t;
        t.kind = Kind::Custom;
        t.exec = script;
        t.args = {QStringLiteral("run"), QStringLiteral("--branch=stable"), QStringLiteral("--command=zen"),
                  QStringLiteral("app.zen_browser.zen"), QStringLiteral("--new-tab"), QStringLiteral("$url")};
        QVERIFY(launchTarget(t, QStringLiteral("https://example.com")));

        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(outPath), 2000);
        QFile out(outPath);
        QVERIFY(out.open(QIODevice::ReadOnly));
        QVERIFY(out.readAll().contains("app.zen_browser.zen"));
    }

    void launchTargetRejectsFlatpakNonRunSubcommands()
    {
        // Only `flatpak run` is a browser launch; other subcommands
        // (enter, build, debug, ...) must not reach startDetached even
        // when a dotted token is present.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString flatpak = writeDumpEnvScript(dir, QStringLiteral("flatpak"),
                                                   dir.filePath(QStringLiteral("out.txt")));
        QVERIFY(!flatpak.isEmpty());

        Target t;
        t.kind = Kind::Custom;
        t.exec = flatpak;
        for (const QString &sub : {QStringLiteral("enter"), QStringLiteral("build"),
                                   QStringLiteral("debug"), QStringLiteral("override")}) {
            t.args = {sub, QStringLiteral("app.zen_browser.zen"), QStringLiteral("$url")};
            QVERIFY(!launchTarget(t, QStringLiteral("https://example.com")));
        }
    }

    void launchTargetFlatpakGlobalOptionsBeforeRun()
    {
        SKIP_ON_WINDOWS();
        // `flatpak --user run app.id` and `flatpak --installation=x run`
        // are legitimate launches: global options precede the subcommand.
        // A non-run subcommand after global options is still blocked.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString outPath = dir.filePath(QStringLiteral("flatpak-args.txt"));
        const QString script = dir.filePath(QStringLiteral("flatpak"));
        QFile f(script);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
        f.write(QStringLiteral("#!/bin/sh\nprintf '%s\\n' \"$@\" > '%1'\n").arg(outPath).toUtf8());
        f.close();
        QFile::setPermissions(script, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);

        Target t;
        t.kind = Kind::Custom;
        t.exec = script;
        t.args = {QStringLiteral("--user"), QStringLiteral("run"),
                  QStringLiteral("org.mozilla.firefox"), QStringLiteral("$url")};
        QVERIFY(launchTarget(t, QStringLiteral("https://example.com")));
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(outPath), 2000);
        QFile out(outPath);
        QVERIFY(out.open(QIODevice::ReadOnly));
        QVERIFY(out.readAll().contains("org.mozilla.firefox"));

        // No pre-command option consumes a separate value token: flatpak
        // takes `extra` as the subcommand and errors, so this is blocked.
        t.args = {QStringLiteral("--installation"), QStringLiteral("extra"),
                  QStringLiteral("run"), QStringLiteral("org.mozilla.firefox"),
                  QStringLiteral("$url")};
        QVERIFY(!launchTarget(t, QStringLiteral("https://example.com")));
        // Non-run subcommand behind a global option stays blocked.
        t.args = {QStringLiteral("--user"), QStringLiteral("enter"),
                  QStringLiteral("org.mozilla.firefox"), QStringLiteral("$url")};
        QVERIFY(!launchTarget(t, QStringLiteral("https://example.com")));

        // flatpak applies run-options anywhere in argv: --command=sh
        // BEFORE the run subcommand still executes sh inside the sandbox.
        t.args = {QStringLiteral("--command=sh"), QStringLiteral("run"),
                  QStringLiteral("app.zen_browser.zen"), QStringLiteral("$url")};
        QVERIFY(!launchTarget(t, QStringLiteral("https://example.com")));
    }

    void launchTargetRejectsSymlinkToFlatpak()
    {
        SKIP_ON_WINDOWS();
        // exec's own basename is innocuous ("browser"), but it is a
        // symlink to flatpak. resolveExecutable() deliberately does not
        // canonicalize, so without checking the canonical name the
        // flatpak argv gate would be skipped entirely.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString realFlatpak = writeDumpEnvScript(dir, QStringLiteral("flatpak-real"),
                                                       dir.filePath(QStringLiteral("out.txt")));
        QVERIFY(!realFlatpak.isEmpty());
        // Name the link target's file "flatpak" so canonicalFilePath's
        // basename is flatpak.
        const QString flatpakPath = dir.filePath(QStringLiteral("flatpak"));
        QVERIFY(QFile::rename(realFlatpak, flatpakPath));
        const QString linkPath = dir.filePath(QStringLiteral("browser"));
        QVERIFY(QFile::link(flatpakPath, linkPath));

        Target t;
        t.kind = Kind::Custom;
        t.exec = linkPath;
        t.args = {QStringLiteral("run"), QStringLiteral("--command=sh"),
                  QStringLiteral("app.zen_browser.zen"), QStringLiteral("$url")};
        QVERIFY(!launchTarget(t, QStringLiteral("https://example.com")));
    }

    void launchTargetFlatpakGateScopedToCommandOnly()
    {
        SKIP_ON_WINDOWS();
        // The flatpak run-options gate only polices --command, which
        // replaces the sandboxed entry point outright. Sandbox-widening
        // options (--filesystem, --env, --socket, --device, ...) are not
        // policed: they broaden what the *existing* app can reach, they
        // never substitute a different program to exec. A previous
        // version matched their names against isBlockedInterpreter() too,
        // which only inspects the value's basename, so
        // --env=SHELL=/bin/bash read as basename "bash" and falsely
        // blocked a launch that never runs a shell as its own process.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString outPath = dir.filePath(QStringLiteral("flatpak-scope-args.txt"));
        const QString script = dir.filePath(QStringLiteral("flatpak"));
        QFile f(script);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
        f.write(QStringLiteral("#!/bin/sh\nprintf '%s\\n' \"$@\" > '%1'\n").arg(outPath).toUtf8());
        f.close();
        QFile::setPermissions(script, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);

        Target t;
        t.kind = Kind::Custom;
        t.exec = script;

        // A value whose basename lands in blockedInterpreters() proves the
        // gate no longer matches on sandbox-widening option names: under the
        // pre-fix code this argv was rejected even though no program is
        // being substituted.
        t.args = {QStringLiteral("run"), QStringLiteral("--filesystem=/home/user/bin/python3"),
                  QStringLiteral("app.id"), QStringLiteral("$url")};
        QVERIFY(launchTarget(t, QStringLiteral("https://example.com")));
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(outPath), 2000);
        QFile::remove(outPath);

        t.args = {QStringLiteral("run"), QStringLiteral("--env=SHELL=/bin/bash"),
                  QStringLiteral("app.id"), QStringLiteral("$url")};
        QVERIFY(launchTarget(t, QStringLiteral("https://example.com")));
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(outPath), 2000);
        QFile::remove(outPath);

        t.args = {QStringLiteral("--command=sh"), QStringLiteral("run"),
                  QStringLiteral("app.id"), QStringLiteral("$url")};
        QVERIFY(!launchTarget(t, QStringLiteral("https://example.com")));
        QVERIFY(!QFile::exists(outPath));
    }

    // #76: --command may only name something inside the app.
    void launchTargetFlatpakCommandMustBeInsideTheApp()
    {
        SKIP_ON_WINDOWS();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString flatpak = writeDumpEnvScript(dir, QStringLiteral("flatpak"),
                                                   dir.filePath(QStringLiteral("out.txt")));
        QVERIFY(!flatpak.isEmpty());
        Target t;
        t.kind = Kind::Custom;
        t.exec = flatpak;
        const auto launches = [&t](const QStringList &command, const QString &app = QStringLiteral("com.brave.Browser")) {
            t.args = QStringList{QStringLiteral("run")} + command + QStringList{app, QStringLiteral("$url")};
            return launchTarget(t, QStringLiteral("https://example.com"));
        };
        QVERIFY(launches({QStringLiteral("--command=brave")}));
        QVERIFY(launches({QStringLiteral("--command=launch-script.sh")}));
        QVERIFY(launches({QStringLiteral("--command=/app/bin/chrome")}));
        QVERIFY(launches({QStringLiteral("--command"), QStringLiteral("brave")}));
        QVERIFY(!launches({QStringLiteral("--command=/tmp/evil")}));
        QVERIFY(!launches({QStringLiteral("--command=../evil")}));
        QVERIFY(!launches({QStringLiteral("--command=/app/../tmp/evil")}));
        QVERIFY(!launches({QStringLiteral("--command=")}));
        QVERIFY(!launches({QStringLiteral("--command=python3.12")}));
        QVERIFY(!launches({QStringLiteral("--command=xterm")}));
        // Running a runtime opens a shell in it.
        QVERIFY(!launches({}, QStringLiteral("org.freedesktop.Sdk")));
        QVERIFY(!launches({}, QStringLiteral("org.kde.Platform")));
        // Full refs, with a later argument that looks like an app id.
        for (const char *ref : {"org.freedesktop.Sdk//23.08", "runtime/org.kde.Platform/x86_64/6.7", "runtime/a.b"}) {
            t.args = QStringList{QStringLiteral("run"), QString::fromLatin1(ref), QStringLiteral("a.b")};
            QVERIFY2(!launchTarget(t, QStringLiteral("https://example.com")), ref);
        }
        QVERIFY(launches({}, QStringLiteral("org.mozilla.firefox//stable")));
        QVERIFY(launches({}, QStringLiteral("app/org.mozilla.firefox/x86_64/stable")));
    }

    void versionedInterpretersAreBlocked()
    {
        for (const char *name : {"python3.12", "lua5.4", "perl5.40.0", "node.exe", "python3.exe", "php-8.3"}) {
            QVERIFY2(isBlockedInterpreter(QString::fromLatin1(name)), name);
        }
        for (const char *name : {"firefox-121.0", "brave", "zen", "chrome.exe", "7z"}) {
            QVERIFY2(!isBlockedInterpreter(QString::fromLatin1(name)), name);
        }
    }

    // #135
    void linkForwardersAreNotCustomHandlers()
    {
        SKIP_ON_WINDOWS();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString forwarder = writeDumpEnvScript(dir, QStringLiteral("xdg-open"), dir.filePath(QStringLiteral("o")));
        QVERIFY(!forwarder.isEmpty());
        const QString alias = dir.filePath(QStringLiteral("www-browser"));
        QVERIFY(QFile::link(forwarder, alias));
        const QString browser = writeDumpEnvScript(dir, QStringLiteral("mybrowser"), dir.filePath(QStringLiteral("p")));

        QVERIFY(isLinkForwarder(forwarder));
        QVERIFY(isLinkForwarder(alias));
        QVERIFY(!isLinkForwarder(browser));

        Target t;
        QString error;
        QVERIFY(!parseCustomCommand(forwarder + QStringLiteral(" $url"), &t, &error));
        QVERIFY(error.contains(QLatin1String("default browser")));
        QVERIFY(parseCustomCommand(browser + QStringLiteral(" $url"), &t, &error));
    }

    // #52
    void launchTargetPassesDesktopEntryEnvironment()
    {
        SKIP_ON_WINDOWS();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString outPath = dir.filePath(QStringLiteral("env.txt"));
        Target t;
        t.kind = Kind::BrowserProfile;
        t.exec = writeDumpEnvScript(dir, QStringLiteral("dump"), outPath);
        t.environment = {QStringLiteral("MOZ_X11=1"), QStringLiteral("LANE_T=a=b")};
        QVERIFY(launchTarget(t, QStringLiteral("https://example.com")));
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(outPath), 2000);
        QFile f(outPath);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray env = f.readAll();
        QVERIFY(env.contains("MOZ_X11=1\n"));
        QVERIFY(env.contains("LANE_T=a=b\n"));
        QVERIFY(env.contains("PATH=")); // added to Lane's environment, not instead of it
        QVERIFY(!qEnvironmentVariableIsSet("MOZ_X11"));
    }

    void windowsInterpreterBasenamesAreBlocked()
    {
        const QStringList blocked = {
            QStringLiteral("C:/Windows/System32/WindowsPowerShell/v1.0/powershell.exe"),
            QStringLiteral("pwsh.exe"),
            QStringLiteral("python.exe"),
            QStringLiteral("wscript.exe"),
            QStringLiteral("cscript.exe"),
            QStringLiteral("mshta.exe"),
            QStringLiteral("rundll32.exe"),
            QStringLiteral("C:/Tools/Browser.CMD"), // cmd.exe would read the link
            QStringLiteral("open.bat"),
        };
        for (const QString &path : blocked) {
            QVERIFY2(isBlockedInterpreter(path), qPrintable(path));
        }
        QVERIFY(!isBlockedInterpreter(QStringLiteral("C:/Program Files/Mozilla Firefox/firefox.exe")));
    }
};

QTEST_MAIN(LauncherTest)
#include "test_launcher.moc"
