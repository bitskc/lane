#pragma once

#include "types.h"

#include <QString>
#include <QStringList>

namespace Lane
{

Config loadConfig(const QString &path);
bool saveConfig(const QString &path, const Config &config);
QString defaultConfigPath();

// A file someone hands to Import. It is not trusted: it is read once, size
// capped and type checked, and never modified (loadConfig would move an
// unreadable one aside). error is empty when config can be used.
struct ImportedConfig {
    Config config;
    QStringList unknownKeys;
    QString error;
};
ImportedConfig readConfigForImport(const QString &path);
// What the import brings, in plain text, for the user to confirm: counts,
// every command and link rewrite it would install, and rules whose
// destination is not among targets.
QString describeImport(const ImportedConfig &imported, const QList<Target> &targets);
// For text from an imported file that the user is asked to confirm: control and
// direction characters spelled out, and an argument quoted where it needs it.
QString visibleText(const QString &s);
QString quotedArg(QString arg);
// Copies the current file to a timestamped backup beside it, then writes next
// atomically. On failure the current file is untouched and error says why.
bool replaceConfig(const QString &path, const Config &next, QString *backupPath, QString *error);

// One-time migration from the pre-rename config location
// (~/.config/tern/config.json, superseded) to the current one
// (~/.config/lane/config.json). Copies, never moves: the legacy file is
// left untouched so it survives being run more than once and can never
// lose data. Does nothing if the new path already has a file, or if the
// legacy path has none.
void migrateLegacyConfig();

// Same logic as migrateLegacyConfig(), against explicit paths rather than
// the real ~/.config locations. Exists so tests can exercise the actual
// migration behavior (idempotency, never-overwrite-an-existing-file,
// source left intact on every outcome including failure) without ever
// touching a real user's config directory.
void migrateLegacyConfig(const QString &oldPath, const QString &newPath);

QString pickerPolicyToString(PickerPolicy p);
PickerPolicy pickerPolicyFromString(const QString &s);
QString scopeToString(MatchScope s);
MatchScope scopeFromString(const QString &s);
QString locationToString(MatchLocation l);
MatchLocation locationFromString(const QString &s);

} // namespace Lane
