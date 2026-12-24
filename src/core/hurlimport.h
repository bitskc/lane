#pragma once

#include "types.h"

#include <QString>

namespace Lane
{

// The rules of a Hurl settings file (%APPDATA%\Hurl\UserSettings.json,
// https://github.com/U-C-S/Hurl), as additions to a Lane config. The file is
// not trusted: size capped, never modified, and its commands go through the
// same checks as a custom destination typed in Settings.
struct HurlImport {
    bool recognised = false; // the file is a Hurl settings file
    QList<Rule> rules;       // not in the config yet
    QList<Target> customTargets;
    QString summary; // what would be added, and everything that cannot be
};

HurlImport readHurlImport(const QString &path, const Config &current, const QList<Target> &targets);

} // namespace Lane
