#include "core/hurlimport.h"
#include "core/matcher.h"
#include "core/pipeline.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace Lane;

class HurlImportTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(dir.isValid());
        for (const char *name : {"chrome.exe", "portable.exe", "python.exe"}) {
            QFile f(dir.filePath(QLatin1String(name)));
            QVERIFY(f.open(QIODevice::WriteOnly));
            QVERIFY(f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        }
        QFile fixture(QStringLiteral(LANE_FIXTURE_ROOT) + QStringLiteral("/hurl/UserSettings.json"));
        QVERIFY(fixture.open(QIODevice::ReadOnly));
        settings = fixture.readAll().replace("@DIR@", dir.path().toUtf8());
    }

    void importsRulesAndListsTheRest()
    {
        auto profile = [&](const QString &id, bool incognito) {
            Target t;
            t.id = id;
            t.name = id;
            t.exec = dir.filePath(QStringLiteral("chrome.exe"));
            t.args = {QStringLiteral("--profile-directory=Profile 1"), QStringLiteral("$url")};
            t.profileDir = QStringLiteral("/data/Profile 1");
            t.incognito = incognito;
            return t;
        };
        const QList<Target> targets{profile(QStringLiteral("work"), false), profile(QStringLiteral("private"), true)};
        const HurlImport got = readHurlImport(write(settings), Config(), targets);
        QVERIFY(got.recognised);

        // Which destination the imported rules send a link to.
        auto destination = [&](const QString &url) {
            const Click click = runPipeline(url, Config());
            for (const Rule &rule : got.rules) {
                if (ruleMatches(rule, click)) {
                    return rule.targetId;
                }
            }
            return QString();
        };
        const QString work = QStringLiteral("work");
        QCOMPARE(destination(QStringLiteral("https://GitHub.com/lane")), work);
        QCOMPARE(destination(QStringLiteral("https://docs.github.com/")), QString());
        QCOMPARE(destination(QStringLiteral("https://notgithub.com/")), QString());
        QCOMPARE(destination(QStringLiteral("https://google.com/")), work);
        QCOMPARE(destination(QStringLiteral("https://maps.google.com/")), work);
        QCOMPARE(destination(QStringLiteral("https://google.com.evil.example/")), QString());
        QCOMPARE(destination(QStringLiteral("https://example.com/Path")), work);
        QCOMPARE(destination(QStringLiteral("https://example.com/path")), QString());
        QCOMPARE(destination(QStringLiteral("https://example.com/Path/more")), QString());
        QCOMPARE(destination(QStringLiteral("https://open.spotify.com/track/1")), work);
        QCOMPARE(destination(QStringLiteral("https://private.example/")), QStringLiteral("private"));

        QCOMPARE(got.rules.size(), 7);
        QVERIFY(got.rules.first().enabled);
        QCOMPARE(got.customTargets.size(), 2);
        QCOMPARE(got.customTargets[0].args, QStringList{QStringLiteral("--app=$url")});
        // Without %URL%, Hurl puts the link before the arguments.
        QCOMPARE(got.customTargets[1].args, (QStringList{QStringLiteral("$url"), QStringLiteral("--new-window")}));
        QCOMPARE(destination(QStringLiteral("https://app.example/")), got.customTargets[0].id);
        QVERIFY(got.summary.contains(QStringLiteral("portable.exe --app=$url")));

        const QString notImported = got.summary.section(QStringLiteral("Not imported:"), 1);
        for (const char *entry : {"Broken: r$(", "Broken: d$", "script.example", "gone.example", "share.example",
                                  "network path", "nobrowser.example", "noalternate.example"}) {
            QVERIFY2(notImported.contains(QLatin1String(entry)), entry);
        }

        // Importing the same file again adds nothing.
        Config after;
        after.rules = got.rules;
        after.customTargets = got.customTargets;
        const HurlImport again = readHurlImport(write(settings), after, targets);
        QVERIFY(again.rules.isEmpty());
        QVERIFY(again.customTargets.isEmpty());
        QVERIFY(again.summary.contains(QStringLiteral("Already in Lane: 7.")));
    }

    void keepsRuleMatchingSwitch()
    {
        QByteArray off = settings;
        off.replace("\"RuleMatching\": true", "\"RuleMatching\": false");
        const HurlImport got = readHurlImport(write("\xef\xbb\xbf" + off), Config(), {});
        QVERIFY(!got.rules.isEmpty());
        QVERIFY(!got.rules.first().enabled);
    }

    void ignoresOtherFiles()
    {
        QVERIFY(!readHurlImport(write(R"({"version":1,"rules":[]})"), Config(), {}).recognised);
        QVERIFY(!readHurlImport(write("not json"), Config(), {}).recognised);
        QVERIFY(!readHurlImport(dir.filePath(QStringLiteral("absent")), Config(), {}).recognised);
    }

private:
    QString write(const QByteArray &data)
    {
        const QString path = dir.filePath(QStringLiteral("UserSettings.json"));
        QFile f(path);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(data);
        }
        return path;
    }

    QTemporaryDir dir;
    QByteArray settings;
};

QTEST_GUILESS_MAIN(HurlImportTest)
#include "test_hurlimport.moc"
