#pragma once

#include "pipeline.h"
#include "types.h"

namespace Lane
{

Decision route(Click click, const QList<Target> &targets, const Config &config);
// What a click on url would do, without doing it. Shared by `lane --explain`
// and the "Test a link" field so the two cannot drift. No network access
// unless unshorten is given.
struct Explanation {
    Click click;
    Decision decision;
};
Explanation explainLink(const QString &url, const QList<Target> &targets, const Config &config,
                        const UnshortenFn &unshorten = {}, const QString &activityId = QString(),
                        const QString &activityName = QString(), const QString &sender = QString());
QList<Target> rankForPicker(const Click &click, const QList<Target> &targets, const Config &config);
const Target *findTarget(const QList<Target> &targets, const QString &id);
// Index of a rule above config.rules[row] that means the rule can never
// apply, or -1. Only answers when certain.
int shadowingRule(const QList<Target> &targets, const Config &config, int row);
// Resolves the fallback target. When activityId names the current Plasma
// Activity (non-empty only while Activity routing is active), an entry in
// config.activityDefaults wins over config.defaultTargetId; with an empty
// activityId the lookup is exactly the historic global default.
const Target *defaultTarget(const QList<Target> &targets, const Config &config, const QString &activityId = QString());
QStringList danglingRememberedKeys(const QList<Target> &targets, const Config &config);
// The remembered target for matchUrl: the longest matching key whose target
// exists. A dangling longer key (target uninstalled) never shadows a live
// shorter one. A longer key whose target is hidden stops the walk with no
// result: hiding is deliberate, so a broader key's browser is not borrowed.
// honoredKey, when given, receives the key that won.
// Returns nullptr when no matching key resolves to a visible target.
const Target *firstLiveRemembered(const QList<Target> &targets, const Config &config, const QString &matchUrl,
                                  QString *honoredKey = nullptr);

// Resolves the private/incognito sibling of a target for the picker's
// Alt+P shortcut. Already-incognito targets return themselves. Container
// targets (id suffixed ":container:N") resolve against their base
// profile's sibling. Matching is by exact profile id only
// (id + ":private" for Gecko, id + ":incognito" for Chromium) so a
// same-browser sibling with an unrelated purpose (Brave's ":tor" profile)
// is never mistaken for the counterpart. Any target with no such sibling
// in the list -- a PWA, a custom action, an unmatched browser -- fails
// closed: a default-constructed (empty-id) Target, never a guess.
Target privateCounterpart(const QList<Target> &targets, const Target &t);

} // namespace Lane
