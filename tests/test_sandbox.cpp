// Fails if a test could find a browser installed on the machine that runs it,
// and so open a link in it. Runs without any setup of its own on purpose.

#include "core/discovery.h"

#include <QTest>

using namespace Lane;

class SandboxTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void findsNoInstalledBrowser()
    {
        QVERIFY(isTestSandbox());
        const DiscoveryPaths paths = defaultDiscoveryPaths();
        QVERIFY(paths.bundleDirs.isEmpty());
        QVERIFY(paths.browserKeys.isEmpty());
        for (const QString &dir : paths.applicationDirs) {
            QVERIFY2(!dir.startsWith(QLatin1String("/var/lib/")), qPrintable(dir));
        }
        for (const Target &t : discoverTargets(paths)) {
            QVERIFY2(t.kind == Kind::Action, qPrintable(t.id));
        }
    }
};

QTEST_GUILESS_MAIN(SandboxTest)

#include "test_sandbox.moc"
