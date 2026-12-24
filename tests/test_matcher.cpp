#include "core/matcher.h"

#include <QElapsedTimer>
#include <QTest>

using namespace Lane;

class MatcherTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void domainSubstring()
    {
        Rule r;
        r.pattern = QStringLiteral("github");
        r.scope = MatchScope::Domain;
        Click c;
        c.matchUrl = QStringLiteral("https://github.com/foo");
        QVERIFY(ruleMatches(r, c));
        c.matchUrl = QStringLiteral("https://example.com/github");
        QVERIFY(!ruleMatches(r, c));
    }

    void pathSubstring()
    {
        Rule r;
        r.pattern = QStringLiteral("github");
        r.scope = MatchScope::Path;
        Click c;
        c.matchUrl = QStringLiteral("https://example.com/github/x");
        QVERIFY(ruleMatches(r, c));
        c.matchUrl = QStringLiteral("https://github.com/foo");
        QVERIFY(!ruleMatches(r, c));
    }

    void regexWholeInput()
    {
        Rule r;
        r.pattern = QStringLiteral(".*hub.*");
        r.regex = true;
        r.scope = MatchScope::Any;
        Click c;
        c.matchUrl = QStringLiteral("https://github.com");
        QVERIFY(ruleMatches(r, c));
        r.pattern = QStringLiteral("hub");
        QVERIFY(!ruleMatches(r, c));
    }

    void processName()
    {
        Rule r;
        r.pattern = QStringLiteral("slack");
        r.location = MatchLocation::ProcessName;
        Click c;
        c.matchUrl = QStringLiteral("https://example.com");
        c.processName = QStringLiteral("slack");
        QVERIFY(ruleMatches(r, c));
        c.processName = QStringLiteral("firefox");
        QVERIFY(!ruleMatches(r, c));
    }

    // The sender is the parent process, and only when that is certainly an app.
    void senderIsKnownOnlyWhenCertain()
    {
        const auto sender = [](const char *path) { return senderFromParent(QString::fromLatin1(path), 100, 200); };
        QCOMPARE(sender("C:\\Users\\a\\AppData\\slack\\slack.exe"), QStringLiteral("slack.exe"));
        QCOMPARE(sender("C:\\Program Files\\Microsoft Office\\OUTLOOK.EXE"), QStringLiteral("OUTLOOK.EXE"));
        // Shells and brokers pass links on for somebody else.
        for (const char *path : {"C:\\Windows\\explorer.exe", "C:\\Windows\\System32\\svchost.exe",
                                 "C:\\Windows\\System32\\RuntimeBroker.exe", "C:\\Windows\\System32\\CMD.EXE",
                                 "C:\\x\\powershell.exe", "C:\\x\\msedgewebview2.exe", "C:\\x\\rundll32.exe",
                                 "C:\\x\\lane.exe", ""}) {
            QVERIFY2(sender(path).isEmpty(), path);
        }
        // A process newer than this one has only taken over the parent's id.
        QVERIFY(senderFromParent(QStringLiteral("C:\\x\\slack.exe"), 300, 200).isEmpty());
        QVERIFY(senderFromParent(QStringLiteral("C:\\x\\slack.exe"), 0, 200).isEmpty());
        QVERIFY(senderFromParent(QStringLiteral("C:\\x\\slack.exe"), 100, 0).isEmpty());
    }

    void emptyPatternNeverMatches()
    {
        // A new rule starts empty; "" is contained in every string.
        Click c;
        c.matchUrl = QStringLiteral("https://example.com/a");
        for (const char *pattern : {"", "   "}) {
            for (MatchScope scope : {MatchScope::Any, MatchScope::Domain, MatchScope::Path}) {
                for (bool regex : {false, true}) {
                    Rule r;
                    r.pattern = QString::fromLatin1(pattern);
                    r.scope = scope;
                    r.regex = regex;
                    QVERIFY(!ruleMatches(r, c));
                }
            }
        }
    }

    void disabled()
    {
        Rule r;
        r.pattern = QStringLiteral("github");
        r.enabled = false;
        Click c;
        c.matchUrl = QStringLiteral("https://github.com");
        QVERIFY(!ruleMatches(r, c));
    }

    void runawayRegexGivesUp()
    {
        Rule r;
        r.pattern = QStringLiteral("(a+)+b");
        r.scope = MatchScope::Any;
        r.regex = true;
        Click c;
        c.matchUrl = QString(4000, QLatin1Char('a'));
        QElapsedTimer timer;
        timer.start();
        QVERIFY(!ruleMatches(r, c));
        QVERIFY(timer.elapsed() < 5000);
    }

    void regexTooLong()
    {
        Rule r;
        r.regex = true;
        r.pattern = QString(200, QLatin1Char('a'));
        Click c;
        c.matchUrl = QStringLiteral("https://github.com");
        QVERIFY(!ruleMatches(r, c));
    }

    void activityGate()
    {
        // ruleActivityMatches is the pure gate; callers pass the current
        // Activity explicitly so no KActivities service is needed here.
        Rule r;
        r.pattern = QStringLiteral("github");
        r.activity = QStringLiteral("act-work");

        // Unscoped rules pass in every Activity and with none at all.
        Rule unscoped;
        QVERIFY(ruleActivityMatches(unscoped, QStringLiteral("act-work"), QStringLiteral("Work")));
        QVERIFY(ruleActivityMatches(unscoped, QString(), QString()));

        // Scoped rules match by ID or by name, only while an Activity is
        // actually known; with no current Activity nothing is filtered,
        // which is what keeps non-Plasma desktops identical to before.
        QVERIFY(ruleActivityMatches(r, QStringLiteral("act-work"), QStringLiteral("Work")));
        QVERIFY(ruleActivityMatches(r, QStringLiteral("act-work"), QString()));
        // The rule value is compared against both the current Activity's
        // ID and its name: matching either one counts, matching neither
        // does not.
        QVERIFY(ruleActivityMatches(r, QStringLiteral("other-id"), QStringLiteral("act-work")));
        QVERIFY(!ruleActivityMatches(r, QStringLiteral("other-id"), QStringLiteral("Work")));
        QVERIFY(!ruleActivityMatches(r, QStringLiteral("act-fun"), QStringLiteral("Personal")));
        QVERIFY(ruleActivityMatches(r, QString(), QString()));
    }

    void activityScopedRuleThroughClick()
    {
        Rule r;
        r.pattern = QStringLiteral("github");
        r.scope = MatchScope::Domain;
        r.activity = QStringLiteral("act-work");
        Click c;
        c.matchUrl = QStringLiteral("https://github.com/foo");

        // Same click, different Activity context: the rule only matches
        // while its Activity is current.
        c.activityId = QStringLiteral("act-work");
        QVERIFY(ruleMatches(r, c));
        c.activityId = QStringLiteral("act-fun");
        QVERIFY(!ruleMatches(r, c));
        c.activityId.clear();
        QVERIFY(ruleMatches(r, c));

        // Name matching: a rule written against the Activity's display
        // name matches when the click carries that name.
        r.activity = QStringLiteral("Work");
        c.activityId = QStringLiteral("act-work");
        c.activityName = QStringLiteral("Work");
        QVERIFY(ruleMatches(r, c));
        c.activityName = QStringLiteral("Personal");
        QVERIFY(!ruleMatches(r, c));
    }
};

QTEST_MAIN(MatcherTest)
#include "test_matcher.moc"
