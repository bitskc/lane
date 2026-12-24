#pragma once

#include "types.h"

namespace Lane
{

bool ruleMatches(const Rule &rule, const Click &click);

// The app a link came from, given the parent of the process the click started:
// its executable path and both start times. Empty when that is not certain.
QString senderFromParent(const QString &parentExe, quint64 parentStarted, quint64 childStarted);

// False for a regular expression that can never match: broken, or too long.
bool regexUsable(const QString &pattern);

// True when every link lower matches is certainly matched by upper too. Looks
// at what they match only, not at enabled state, destination or Activity.
bool ruleCovers(const Rule &upper, const Rule &lower);

// Plasma Activity scope gate for a rule. A rule with no activity set is
// in scope everywhere. When no current Activity is known (routing
// disabled, non-Plasma desktop, or the activities service still
// starting up) every rule passes, so behavior matches Lane without
// Activity support. Otherwise a scoped rule is in scope when its
// activity value equals the current Activity's ID or its name.
bool ruleActivityMatches(const Rule &rule, const QString &currentActivityId, const QString &currentActivityName);

} // namespace Lane
