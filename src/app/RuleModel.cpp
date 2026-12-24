#include "RuleModel.h"

#include "core/matcher.h"
#include "core/config.h"

#include <QUuid>

namespace Lane
{

RuleModel::RuleModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int RuleModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rules.size();
}

QVariant RuleModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rules.size()) {
        return {};
    }
    const auto &r = m_rules.at(index.row());
    switch (role) {
    case IdRole:
        return r.id;
    case PatternRole:
        return r.pattern;
    case ScopeRole:
        return scopeToString(r.scope);
    case LocationRole:
        return locationToString(r.location);
    case RegexRole:
        return r.regex;
    case TargetIdRole:
        return r.targetId;
    case EnabledRole:
        return r.enabled;
    case ActivityRole:
        return r.activity;
    default:
        return {};
    }
}

bool RuleModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || index.row() >= m_rules.size()) {
        return false;
    }
    auto &r = m_rules[index.row()];
    switch (role) {
    case PatternRole:
        r.pattern = value.toString();
        break;
    case ScopeRole:
        r.scope = scopeFromString(value.toString());
        break;
    case LocationRole:
        r.location = locationFromString(value.toString());
        break;
    case RegexRole:
        r.regex = value.toBool();
        break;
    case TargetIdRole:
        r.targetId = value.toString();
        break;
    case EnabledRole:
        r.enabled = value.toBool();
        break;
    case ActivityRole:
        r.activity = value.toString();
        break;
    default:
        return false;
    }
    Q_EMIT dataChanged(index, index, {role});
    Q_EMIT rulesChanged();
    return true;
}

Qt::ItemFlags RuleModel::flags(const QModelIndex &index) const
{
    const Qt::ItemFlags base = QAbstractListModel::flags(index);
    return index.isValid() ? base | Qt::ItemIsEditable : base;
}

QHash<int, QByteArray> RuleModel::roleNames() const
{
    return {
        {IdRole, "ruleId"},
        {PatternRole, "pattern"},
        {ScopeRole, "scope"},
        {LocationRole, "location"},
        {RegexRole, "isRegex"},
        {TargetIdRole, "targetId"},
        {EnabledRole, "ruleEnabled"},
        {ActivityRole, "activity"},
    };
}

void RuleModel::setRules(QList<Rule> rules)
{
    beginResetModel();
    m_rules = std::move(rules);
    endResetModel();
}

void RuleModel::addRule(const QString &pattern, const QString &targetId)
{
    beginInsertRows({}, m_rules.size(), m_rules.size());
    Rule r;
    r.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    r.pattern = pattern;
    r.targetId = targetId;
    r.scope = MatchScope::Domain;
    m_rules.append(r);
    endInsertRows();
    Q_EMIT rulesChanged();
}

void RuleModel::addAppRule(const QString &app, const QString &targetId)
{
    for (int i = m_rules.size() - 1; i >= 0; --i) {
        const Rule &r = m_rules.at(i);
        if (r.location == MatchLocation::ProcessName && !r.regex && r.activity.isEmpty()
            && r.pattern.compare(app, Qt::CaseInsensitive) == 0) {
            removeAt(i);
        }
    }
    Click click;
    click.processName = app;
    int row = 0;
    while (row < m_rules.size()
           && !(m_rules.at(row).location == MatchLocation::ProcessName && ruleMatches(m_rules.at(row), click))) {
        ++row;
    }
    Rule r;
    r.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    r.pattern = app;
    r.location = MatchLocation::ProcessName;
    r.targetId = targetId;
    beginInsertRows({}, row, row);
    m_rules.insert(row, r);
    endInsertRows();
    Q_EMIT rulesChanged();
}

void RuleModel::removeAt(int row)
{
    if (row < 0 || row >= m_rules.size()) {
        return;
    }
    beginRemoveRows({}, row, row);
    m_rules.removeAt(row);
    endRemoveRows();
    Q_EMIT rulesChanged();
}

void RuleModel::move(int from, int to)
{
    if (from == to || from < 0 || from >= m_rules.size() || to < 0 || to >= m_rules.size()) {
        return;
    }
    // beginMoveRows() wants the row to insert before, counted before the move.
    beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
    m_rules.move(from, to);
    endMoveRows();
    Q_EMIT rulesChanged();
}

void RuleModel::setPattern(int row, const QString &pattern)
{
    setData(index(row, 0), pattern, PatternRole);
}

void RuleModel::setTargetId(int row, const QString &targetId)
{
    setData(index(row, 0), targetId, TargetIdRole);
}

void RuleModel::setEnabledAt(int row, bool enabled)
{
    setData(index(row, 0), enabled, EnabledRole);
}

void RuleModel::setScope(int row, const QString &scope)
{
    setData(index(row, 0), scope, ScopeRole);
}

void RuleModel::setLocation(int row, const QString &location)
{
    setData(index(row, 0), location, LocationRole);
}

void RuleModel::setRegex(int row, bool regex)
{
    setData(index(row, 0), regex, RegexRole);
}

void RuleModel::setActivity(int row, const QString &activity)
{
    setData(index(row, 0), activity, ActivityRole);
}
} // namespace Lane
