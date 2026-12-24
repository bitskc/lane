#include "app/RuleModel.h"

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTest>

using namespace Lane;

class RuleModelTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void appRuleReplacesItsOwnAndGoesAboveBroaderOnes()
    {
        RuleModel m;
        m.addRule(QStringLiteral("a.example"), QStringLiteral("t1"));
        m.addAppRule(QStringLiteral("slack.exe"), QStringLiteral("t1"));
        QCOMPARE(m.rules().size(), 2);
        m.addAppRule(QStringLiteral("Slack.exe"), QStringLiteral("t2"));
        QCOMPARE(m.rules().size(), 2);
        QCOMPARE(m.rules().last().targetId, QStringLiteral("t2"));
        QVERIFY(m.rules().last().location == MatchLocation::ProcessName);

        // A broader program rule above would win for ever.
        m.setPattern(1, QStringLiteral("exe"));
        m.addAppRule(QStringLiteral("slack.exe"), QStringLiteral("t3"));
        QCOMPARE(m.rules().size(), 3);
        QCOMPARE(m.rules().at(1).targetId, QStringLiteral("t3"));
        QCOMPARE(m.rules().at(2).pattern, QStringLiteral("exe"));
    }

    void editsReachTheRules()
    {
        RuleModel m;
        QAbstractItemModelTester tester(&m, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QSignalSpy changed(&m, &RuleModel::rulesChanged);

        m.addRule(QStringLiteral("a.example"), QStringLiteral("t1"));
        m.addRule(QStringLiteral("b.example"), QStringLiteral("t2"));
        QCOMPARE(m.rowCount(), 2);
        QVERIFY(!m.rules().at(0).id.isEmpty());
        QVERIFY(m.rules().at(0).id != m.rules().at(1).id);
        QCOMPARE(m.rules().at(0).scope, MatchScope::Domain);

        m.setPattern(1, QStringLiteral("^/x"));
        m.setScope(1, QStringLiteral("path"));
        m.setRegex(1, true);
        m.setTargetId(1, QStringLiteral("t3"));
        m.setEnabledAt(1, false);
        m.setActivity(1, QStringLiteral("work"));
        QCOMPARE(changed.count(), 8);

        const Rule r = m.rules().at(1);
        QCOMPARE(r.pattern, QStringLiteral("^/x"));
        QCOMPARE(r.scope, MatchScope::Path);
        QVERIFY(r.regex);
        QCOMPARE(r.targetId, QStringLiteral("t3"));
        QVERIFY(!r.enabled);
        QCOMPARE(r.activity, QStringLiteral("work"));
        QCOMPARE(m.data(m.index(1), RuleModel::ScopeRole).toString(), QStringLiteral("path"));

        m.removeAt(0);
        QCOMPARE(m.rowCount(), 1);
        QCOMPARE(m.rules().at(0).id, r.id);
        QCOMPARE(changed.count(), 9);
    }

    void moveKeepsEveryRuleAndItsOrder()
    {
        RuleModel m;
        QAbstractItemModelTester tester(&m, QAbstractItemModelTester::FailureReportingMode::QtTest);
        for (const char *p : {"a", "b", "c"}) {
            m.addRule(QString::fromLatin1(p), QStringLiteral("t"));
        }
        const auto order = [&m] {
            QString s;
            for (const Rule &r : m.rules()) {
                s += r.pattern;
            }
            return s;
        };
        QSignalSpy changed(&m, &RuleModel::rulesChanged);
        QSignalSpy moved(&m, &QAbstractItemModel::rowsMoved);
        m.move(0, 2);
        QCOMPARE(order(), QStringLiteral("bca"));
        m.move(2, 1);
        QCOMPARE(order(), QStringLiteral("bac"));
        QCOMPARE(moved.count(), 2);
        QCOMPARE(changed.count(), 2);
        m.move(0, -1);
        m.move(2, 3);
        m.move(1, 1);
        QCOMPARE(order(), QStringLiteral("bac"));
        QCOMPARE(changed.count(), 2);
    }

    void rowsOutOfRangeChangeNothing()
    {
        RuleModel m;
        m.addRule(QStringLiteral("a.example"), QStringLiteral("t1"));
        QSignalSpy changed(&m, &RuleModel::rulesChanged);
        for (int row : {-1, 1}) {
            m.removeAt(row);
            m.setPattern(row, QStringLiteral("x"));
        }
        QCOMPARE(m.rowCount(), 1);
        QCOMPARE(m.rules().at(0).pattern, QStringLiteral("a.example"));
        QCOMPARE(changed.count(), 0);
    }
};

QTEST_GUILESS_MAIN(RuleModelTest)
#include "test_rulemodel.moc"
