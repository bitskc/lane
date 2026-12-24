#pragma once

#include <QDir>
#include <QStandardPaths>

// Windows ignores the HOME and XDG_* variables the tests point at a
// temporary folder. Qt's test mode moves the paths there, so that a test
// never touches the config of the person who runs it. Lane also finds no
// installed browsers in that mode, so a test cannot open one.
inline void useWindowsSandbox()
{
#ifdef Q_OS_WIN
    QStandardPaths::setTestModeEnabled(true);
    const QString config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    if (!config.contains(QLatin1String("qttest"))) {
        qFatal("the test sandbox is not in effect");
    }
    QDir(config + QStringLiteral("/lane")).removeRecursively(); // left by an earlier test
#endif
}
