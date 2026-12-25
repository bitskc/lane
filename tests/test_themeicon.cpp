// macOS has no icon theme: every icon the UI names must come from Lane's own
// resources, not fall through to the generic executable icon.

#include <QDirIterator>
#include <QIcon>
#include <QRegularExpression>
#include <QTest>

#include "../src/app/ThemeIconProvider.h"

using namespace Lane;

class ThemeIconTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void qmlIconsResolveWithoutATheme()
    {
        QIcon::setThemeSearchPaths({});
        QIcon::setFallbackSearchPaths({});
        QIcon::setThemeName(QStringLiteral("lane-no-such-theme"));

        ThemeIconProvider provider;
        const auto render = [&provider](const QString &name) {
            return provider.requestPixmap(name + QStringLiteral("?000000"), nullptr, QSize(64, 64)).toImage();
        };
        const QImage generic = render(QStringLiteral("lane-no-such-icon"));
        QVERIFY(!generic.isNull());

        const QRegularExpression quoted(QStringLiteral("\"([a-z][A-Za-z.-]+)\""));
        QStringList missing;
        int seen = 0;
        QDirIterator files(QStringLiteral(LANE_SOURCE_ROOT "/src/qml"), {QStringLiteral("*.qml")},
                           QDir::Files, QDirIterator::Subdirectories);
        while (files.hasNext()) {
            QFile file(files.next());
            QVERIFY(file.open(QIODevice::ReadOnly));
            while (!file.atEnd()) {
                const QString line = QString::fromUtf8(file.readLine());
                const int at = line.indexOf(QLatin1String("iconName: "));
                if (at < 0) {
                    continue;
                }
                auto it = quoted.globalMatch(line, at);
                while (it.hasNext()) {
                    const QString name = it.next().captured(1);
                    ++seen;
                    if (render(name) == generic) {
                        missing << name;
                    }
                }
            }
        }
        QVERIFY(seen > 10);
        QCOMPARE(missing, QStringList());
    }
};

QTEST_MAIN(ThemeIconTest)
#include "test_themeicon.moc"
