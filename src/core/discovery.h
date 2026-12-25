#pragma once

#include "types.h"

class QProcess;

namespace Lane
{

struct DiscoveryPaths {
    QStringList applicationDirs;
    QString configHome;
    QString dataHome;
    QString home;
    // macOS only: directories scanned for .app bundles (one level deep,
    // no recursion) and the base for macOS profile-root candidates
    // (~/Library/Application Support). Both stay empty on Linux.
    // `applicationSupport` non-empty is what selects the macOS side of
    // the profile-root table, so the table stays exercisable in Linux
    // tests without a real macOS filesystem.
    QStringList bundleDirs;
    QString applicationSupport;
    // Windows only: registry keys that list installed browsers, and the two
    // AppData folders. A non-empty localAppData selects the Windows side of
    // the profile-root table.
    QStringList browserKeys;
    QString localAppData;
    QString roamingAppData;
};

// Set by tests/sandbox.cpp. A test must never find or open the machine's own browsers.
bool isTestSandbox();
DiscoveryPaths defaultDiscoveryPaths();
QList<Target> discoverTargets(const DiscoveryPaths &paths);
// The Name= of a desktop entry such as "brave-browser.desktop", looked up in
// `dirs`. The id without its suffix when no entry names it.
QString desktopEntryName(const QStringList &dirs, const QString &desktopId);
// Whether a profile's containers were edited since these targets were read.
bool containersChanged(const QList<Target> &targets);

// Brings a container up to date with its profile, so it is opened by the name
// it has now. False when it was deleted: opening its old name would create it.
bool refreshContainer(Target &target);

// Path of the discovered .app for `bundleId`, empty if that id was not
// kept. ThemeIconProvider uses this to resolve `image://laneicon/bundle:<id>`
// through QFileIconProvider without putting the path in the icon key.
QString macBundlePathForId(const QString &bundleId);
QList<Target> applyConfigToTargets(QList<Target> targets, const Config &config);
// The full target order with `ids` moved, as one block in their current order,
// so that the first of them lands at newIndex of the reorderable rows.
QStringList moveIdsAmongSiblings(const QList<Target> &targets, const QStringList &ids, int newIndex);

// Reads a running process's stdout up to maxBytes, killing it if the
// bound or timeout is hit. Used by binary Info.plist conversion so a
// hostile expansion cannot buffer unboundedly in QProcess first.
QByteArray readStdoutBounded(QProcess &proc, qsizetype maxBytes, int timeoutMs);

} // namespace Lane
