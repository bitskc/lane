#include "../src/app/TargetModel.h"

#include <QTest>

using namespace Lane;

class TargetModelTest : public QObject
{
    Q_OBJECT

private:
    static Target browser(const QString &id, bool incognito = false)
    {
        Target t;
        t.id = id;
        t.engine = Engine::Chromium;
        t.name = id;
        t.incognito = incognito;
        return t;
    }

private Q_SLOTS:
    // #65: Brave's Tor row follows Brave in the Private windows list, using
    // the id shapes discovery really produces.
    void torFollowsItsBrowser()
    {
        TargetModel m;
        m.setTargets({browser(QStringLiteral("browser:brave:Default")),
                      browser(QStringLiteral("browser:chrome:Default")),
                      browser(QStringLiteral("browser:chrome:Default:incognito"), true),
                      browser(QStringLiteral("browser:brave:Default:incognito"), true),
                      browser(QStringLiteral("browser:brave:tor"), true)});
        QStringList ids;
        for (const QVariant &v : m.incognitoTargets()) {
            ids << v.toMap().value(QStringLiteral("targetId")).toString();
        }
        QCOMPARE(ids, (QStringList{QStringLiteral("browser:brave:Default:incognito"),
                                   QStringLiteral("browser:brave:tor"),
                                   QStringLiteral("browser:chrome:Default:incognito")}));
    }
};

QTEST_MAIN(TargetModelTest)
#include "test_targetmodel.moc"
