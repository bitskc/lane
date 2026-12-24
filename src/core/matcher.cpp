#include "matcher.h"

#include <QDebug>

#include "urlutil.h"

#include <QRegularExpression>

namespace Lane
{

static QString haystack(const Rule &rule, const Click &click)
{
    switch (rule.location) {
    case MatchLocation::WindowTitle:
        return click.windowTitle;
    case MatchLocation::ProcessName:
        return click.processName;
    case MatchLocation::Url:
        break;
    }

    if (rule.scope == MatchScope::Domain) {
        return hostOf(click.matchUrl);
    }
    if (rule.scope == MatchScope::Path) {
        return pathOf(click.matchUrl);
    }
    return click.matchUrl;
}

bool ruleActivityMatches(const Rule &rule, const QString &currentActivityId, const QString &currentActivityName)
{
    const QString wanted = rule.activity.trimmed();
    if (wanted.isEmpty() || currentActivityId.isEmpty()) {
        return true;
    }
    return wanted.compare(currentActivityId, Qt::CaseInsensitive) == 0
        || (!currentActivityName.isEmpty() && wanted.compare(currentActivityName, Qt::CaseInsensitive) == 0);
}

bool ruleMatches(const Rule &rule, const Click &click)
{
    if (!rule.enabled || rule.pattern.trimmed().isEmpty()) {
        return false;
    }
    if (!ruleActivityMatches(rule, click.activityId, click.activityName)) {
        return false;
    }
    if (rule.location != MatchLocation::Url) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            qWarning() << "Lane: rule" << rule.id
                       << "uses a location condition (title/process) that cannot match — "
                          "active caller identity is unavailable on Wayland";
        }
    }
    const QString pattern = rule.pattern.trimmed();
    if (pattern.size() > (rule.regex ? 128 : 256)) {
        return false;
    }
    const QString input = haystack(rule, click).trimmed();
    if (input.isEmpty()) {
        return false;
    }
    if (rule.regex) {
        QRegularExpression re(boundedPattern(QRegularExpression::anchoredPattern(pattern)),
                              QRegularExpression::CaseInsensitiveOption);
        if (!re.isValid()) {
            return false;
        }
        return re.match(input).hasMatch();
    }
    return input.contains(pattern, Qt::CaseInsensitive);
}

} // namespace Lane
