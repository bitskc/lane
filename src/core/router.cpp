#include "router.h"

#include "destination.h"
#include "matcher.h"
#include "urlutil.h"

#include <QSet>
#include <algorithm>

namespace Lane
{

const Target *findTarget(const QList<Target> &targets, const QString &id)
{
    for (const auto &t : targets) {
        if (t.id == id) {
            return &t;
        }
    }
    for (const auto &t : targets) {
        if (t.aliasIds.contains(id)) {
            return &t;
        }
    }
    return nullptr;
}

Target privateCounterpart(const QList<Target> &targets, const Target &t)
{
    if (t.incognito) {
        return t;
    }
    // Only Gecko and Chromium profiles ever get a private/incognito
    // sibling generated for them (see geckoProfiles()/chromiumProfiles()
    // in discovery.cpp); Generic, Pwa, and Action targets never do, so
    // they fail closed here without a lookup.
    if (t.engine != Engine::Gecko && t.engine != Engine::Chromium) {
        return Target();
    }
    QString baseId = t.id;
    if (t.kind == Kind::Container) {
        const int idx = baseId.lastIndexOf(QStringLiteral(":container:"));
        if (idx >= 0) {
            baseId = baseId.left(idx);
        }
    }
    const QString candidateId = baseId + (t.engine == Engine::Gecko ? QStringLiteral(":private") : QStringLiteral(":incognito"));
    const Target *candidate = findTarget(targets, candidateId);
    return candidate ? *candidate : Target();
}

QStringList danglingRememberedKeys(const QList<Target> &targets, const Config &config)
{
    QStringList out;
    for (auto it = config.remembered.begin(); it != config.remembered.end(); ++it) {
        if (!findTarget(targets, it.value())) {
            out.append(it.key());
        }
    }
    return out;
}

const Target *firstLiveRemembered(const QList<Target> &targets, const Config &config, const QString &matchUrl,
                                  QString *honoredKey)
{
    // The longest matching key wins. If its target no longer exists, no
    // reload path auto-prunes it, so stopping there would let a dead
    // browser shadow a live shorter entry (e.g. "github.com" -> Brave
    // behind "github.com/bitskc" -> an uninstalled browser) until the
    // user pressed Clear dead; walk to the next matching key instead.
    // A *hidden* target is different: hiding is a deliberate choice, so
    // the more specific key still speaks for the user and the walk stops
    // there with no result (the click falls through to PWA/default, as it
    // always did) rather than borrowing a broader key's browser.
    QStringList matchingKeys;
    for (auto it = config.remembered.begin(); it != config.remembered.end(); ++it) {
        if (destinationKeyMatches(it.key(), matchUrl)) {
            matchingKeys.append(it.key());
        }
    }
    std::sort(matchingKeys.begin(), matchingKeys.end(),
              [](const QString &a, const QString &b) { return a.size() > b.size(); });
    for (const QString &key : std::as_const(matchingKeys)) {
        const Target *t = findTarget(targets, config.remembered.value(key));
        if (!t) {
            continue;
        }
        if (t->hidden) {
            return nullptr;
        }
        if (honoredKey) {
            *honoredKey = key;
        }
        return t;
    }
    return nullptr;
}

const Target *defaultTarget(const QList<Target> &targets, const Config &config, const QString &activityId)
{
    // A per-Activity fallback only applies while Activity routing is in
    // effect, which callers signal by passing the current Activity ID.
    if (!activityId.isEmpty()) {
        if (const Target *t = findTarget(targets, config.activityDefaults.value(activityId))) {
            if (!t->hidden && t->kind != Kind::Action) {
                return t;
            }
        }
    }
    if (const Target *t = findTarget(targets, config.defaultTargetId)) {
        if (!t->hidden && t->kind != Kind::Action) {
            return t;
        }
    }
    const Target *browserDefault = nullptr;
    const Target *first = nullptr;
    for (const auto &t : targets) {
        if (t.hidden || t.kind == Kind::Action || t.incognito) {
            continue;
        }
        if (!first) {
            first = &t;
        }
        if (t.isBrowserDefault && !browserDefault) {
            browserDefault = &t;
        }
    }
    return browserDefault ? browserDefault : first;
}

static QList<const Target *> pwaMatches(const Click &click, const QList<Target> &targets)
{
    QList<const Target *> out;
    for (const auto &t : targets) {
        if (t.hidden || t.kind != Kind::Pwa) {
            continue;
        }
        if (urlInScope(click.matchUrl, t.pwaScope)) {
            out.append(&t);
        }
    }
    return out;
}

// The policies under which matching rules that disagree get the picker.
static bool asksOnConflict(PickerPolicy policy)
{
    return policy == PickerPolicy::Conflict || policy == PickerPolicy::Always;
}

int shadowingRule(const QList<Target> &targets, const Config &config, int row)
{
    if (row < 0 || row >= config.rules.size()) {
        return -1;
    }
    const Rule &lower = config.rules.at(row);
    const Target *target = findTarget(targets, lower.targetId);
    if (!lower.enabled || !target || target->hidden) {
        return -1;
    }
    for (int i = 0; i < row; ++i) {
        const Rule &upper = config.rules.at(i);
        const Target *t = findTarget(targets, upper.targetId);
        if (!upper.enabled || !t || t->hidden || !ruleCovers(upper, lower)) {
            continue;
        }
        // Another Activity rules it out. So does "any Activity" above a scoped
        // rule while routing is on: matchingRules() prefers the scoped one.
        const QString above = upper.activity.trimmed();
        if (above.compare(lower.activity.trimmed(), Qt::CaseInsensitive) != 0
            && (!above.isEmpty() || config.activityRoutingEnabled)) {
            continue;
        }
        // Where Lane asks, a rule pointing elsewhere still brings up the picker.
        if (asksOnConflict(config.pickerPolicy) && t != target) {
            continue;
        }
        return i;
    }
    return -1;
}

static QList<QPair<const Rule *, const Target *>> matchingRules(const Click &click, const QList<Target> &targets, const Config &config)
{
    QList<QPair<const Rule *, const Target *>> out;
    for (const auto &rule : config.rules) {
        if (!ruleMatches(rule, click)) {
            continue;
        }
        const Target *t = findTarget(targets, rule.targetId);
        if (t && !t->hidden) {
            out.append({&rule, t});
        }
    }
    // While the click carries an Activity, a rule scoped to that
    // Activity is a stronger statement of intent than a rule that applies
    // everywhere, so scoped matches win and unscoped ones no longer get
    // a vote. Rules scoped to other Activities already failed the gate
    // in ruleMatches() before reaching this list.
    if (!click.activityId.isEmpty()) {
        const bool hasScoped = std::any_of(out.begin(), out.end(), [](const auto &m) {
            return !m.first->activity.trimmed().isEmpty();
        });
        if (hasScoped) {
            out.erase(std::remove_if(out.begin(), out.end(), [](const auto &m) {
                          return m.first->activity.trimmed().isEmpty();
                      }),
                      out.end());
        }
    }
    return out;
}

QList<Target> rankForPicker(const Click &click, const QList<Target> &targets, const Config &config)
{
    // The suggestion is what route() would auto-open if the picker were
    // not in the way -- a rule, else the remembered target, else a web app
    // whose scope covers the clicked site. It earns the "Suggested"
    // badge and the initial selection, but it does NOT float to row 0:
    // row order is the user's list from Settings (config.targetOrder)
    // followed by unlisted targets in discovery order, so a matching PWA
    // can sit below a browser the user dragged above it.
    QString suggestedId;
    const auto rules = matchingRules(click, targets, config);
    const auto pwas = pwaMatches(click, targets);
    if (!rules.isEmpty()) {
        suggestedId = rules.front().second->id;
    } else if (const Target *t = firstLiveRemembered(targets, config, click.matchUrl)) {
        suggestedId = t->id;
    } else if (!pwas.isEmpty()) {
        suggestedId = pwas.front()->id;
    }

    QList<Target> ranked;
    QSet<QString> seen;

    auto push = [&](const Target &t) {
        // Actions are never rows: copy and email are footer controls (see
        // Picker.qml), so they must not consume a row or a number shortcut
        // here. targetOrder lists every target once the user reorders one,
        // actions included, so the check has to cover that path too.
        if (t.hidden || t.incognito || seen.contains(t.id) || t.kind == Kind::Action) {
            return;
        }
        seen.insert(t.id);
        Target row = t;
        row.suggested = (row.id == suggestedId);
        ranked.append(row);
    };

    for (const auto &id : config.targetOrder) {
        // Settings sorts by the target's own id, or else its former one. Any
        // other alias entry must not give the picker a different order.
        const Target *t = findTarget(targets, id);
        if (t && (t->id == id || (t->formerId() == id && !config.targetOrder.contains(t->id)))) {
            push(*t);
        }
    }
    for (const auto &t : targets) {
        push(t);
    }
    return ranked;
}

Decision route(Click click, const QList<Target> &targets, const Config &config)
{
    Decision d;
    d.pickerTargets = rankForPicker(click, targets, config);

    const QString open = click.openUrl.isEmpty() ? click.matchUrl : click.openUrl;
    if (!open.isEmpty() && !isSafeOpenUrl(open)) {
        d.action = Decision::Action::Pick;
        d.reason = QStringLiteral("blocked");
        return d;
    }
    if (click.forcePicker) {
        d.action = Decision::Action::Pick;
        d.reason = QStringLiteral("forced");
        return d;
    }

    const auto rules = matchingRules(click, targets, config);
    if (!rules.isEmpty()) {
        // The first matching rule wins. Only the two policies that ask for
        // the picker here get it when matching rules disagree.
        const bool conflict = std::any_of(rules.begin(), rules.end(), [&rules](const auto &r) {
            return r.second->id != rules.front().second->id;
        });
        if (asksOnConflict(config.pickerPolicy) && conflict) {
            d.action = Decision::Action::Pick;
            d.reason = QStringLiteral("conflict");
            return d;
        }
        d.action = Decision::Action::Launch;
        d.target = *rules.front().second;
        d.ruleId = rules.front().first->id;
        d.reason = QStringLiteral("rule");
        return d;
    }

    // memoryKey defaults to the longest matching key, even a dangling or
    // hidden-target one, so a click that does not launch from memory still
    // shows and offers that key (hold bar, --explain). When a remembered
    // launch happens it is overwritten with the key that actually won, so
    // a dead long entry cannot shadow a working shorter one.
    d.memoryKey = destinationKeyMatchesBest(click.matchUrl, config.remembered);
    QString honoredKey;
    if (const Target *t = firstLiveRemembered(targets, config, click.matchUrl, &honoredKey)) {
        d.memoryKey = honoredKey;
        d.action = Decision::Action::Launch;
        d.target = *t;
        d.reason = QStringLiteral("remembered");
        return d;
    }

    const auto pwas = pwaMatches(click, targets);
    QList<const Target *> autoPwas;
    for (const auto *t : pwas) {
        if (pwaShouldAutoOpen(*t, click.matchUrl)) {
            autoPwas.append(t);
        }
    }
    if (config.preferPwa && autoPwas.size() == 1) {
        d.action = Decision::Action::Launch;
        d.target = *autoPwas.front();
        d.reason = QStringLiteral("pwa");
        return d;
    }

    switch (config.pickerPolicy) {
    case PickerPolicy::Always:
    case PickerPolicy::NoRule:
        d.action = Decision::Action::Pick;
        d.reason = QStringLiteral("picker");
        return d;
    case PickerPolicy::Conflict:
    case PickerPolicy::Never:
        break;
    }

    if (const Target *t = defaultTarget(targets, config, click.activityId)) {
        d.action = Decision::Action::Launch;
        d.target = *t;
        d.reason = QStringLiteral("default");
        return d;
    }

    d.action = Decision::Action::Pick;
    d.reason = QStringLiteral("empty");
    return d;
}

Explanation explainLink(const QString &url, const QList<Target> &targets, const Config &config,
                        const UnshortenFn &unshorten, const QString &activityId, const QString &activityName, const QString &sender)
{
    Explanation e;
    e.click = runPipeline(url, config, unshorten);
    e.click.activityId = activityId;
    e.click.activityName = activityName;
    e.click.processName = sender;
    e.decision = route(e.click, targets, config);
    return e;
}

} // namespace Lane
