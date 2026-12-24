#include "TargetModel.h"

#include <QFileInfo>

#include <algorithm>
#include <limits>

namespace Lane
{

TargetModel::TargetModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int TargetModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_targets.size();
}

QVariant TargetModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_targets.size()) {
        return {};
    }
    const auto &t = m_targets.at(index.row());
    switch (role) {
    case IdRole:
        return t.id;
    case NameRole:
        return t.displayName();
    case SubtitleRole:
        return t.id;
    case IconRole:
        return t.icon;
    case KindRole:
        return kindName(t.kind);
    case HiddenRole:
        return t.hidden;
    case DefaultRole:
        return t.isBrowserDefault;
    case DiscoveredNameRole:
        return t.discoveredName();
    default:
        return {};
    }
}

QHash<int, QByteArray> TargetModel::roleNames() const
{
    return {
        {IdRole, "targetId"},
        {NameRole, "name"},
        {SubtitleRole, "subtitle"},
        {IconRole, "iconName"},
        {KindRole, "kind"},
        {HiddenRole, "hidden"},
        {DefaultRole, "isDefault"},
        {DiscoveredNameRole, "discoveredName"},
    };
}

void TargetModel::setTargets(QList<Target> targets)
{
    beginResetModel();
    m_targets = std::move(targets);
    endResetModel();
}

QVariantList TargetModel::orderableTargets() const
{
    // The same set moveIdsAmongSiblings() reorders: every non-incognito,
    // non-Action target, in current (config-ordered) position, so the
    // Settings list and the picker agree on one global order.
    QVariantList out;
    for (const auto &t : m_targets) {
        if (t.incognito || t.browserHidden || t.kind == Kind::Action) {
            continue;
        }
        QVariantMap m;
        m[QStringLiteral("targetId")] = t.id;
        m[QStringLiteral("name")] = t.displayName();
        m[QStringLiteral("discoveredName")] = t.discoveredName();
        m[QStringLiteral("iconName")] = t.icon;
        m[QStringLiteral("kind")] = kindName(t.kind);
        m[QStringLiteral("hidden")] = t.hidden;
        m[QStringLiteral("isDefault")] = t.isBrowserDefault;
        m[QStringLiteral("engine")] = engineName(t.engine);
        out.append(m);
    }
    return out;
}

QStringList TargetModel::containerNotices() const
{
    QStringList out;
    for (const auto &t : m_targets) {
        if (t.kind != Kind::Container || t.browserHidden) {
            continue;
        }
        // Containers merged by name; other aliases are not rows the user misses.
        const int count = 1 + int(t.aliasIds.filter(QStringLiteral(":container:")).size());
        if (count > 1) {
            out << QStringLiteral("%1 has %2 containers named %3. Lane can only open them by name, so it lists one. %4")
                       .arg(t.browserName, QString::number(count), t.containerName,
                            count == 2 ? QStringLiteral("Rename one there to get both.")
                                       : QStringLiteral("Give each its own name there to get all of them."));
        }
    }
    return out;
}

QVariantList TargetModel::incognitoTargets() const
{
    // The Private windows list mirrors the user's Destinations order
    // instead of m_targets' raw array order: landmark slots freeze when
    // siblings are reordered (an incognito row keeps the slot it was
    // discovered at while browsers move past it), so the parent id maps
    // each row to its profile's rank among orderable targets. Ids are
    // <parent>:private or <parent>:incognito, except Brave's Tor row:
    // browser:<app>:tor belongs to the app, whose profiles are
    // browser:<app>:<profile>, so it ranks with the first of those.
    QHash<QString, int> orderRank;
    int rank = 0;
    for (const auto &t : m_targets) {
        if (!t.incognito && t.kind != Kind::Action) {
            orderRank.insert(t.id, rank++);
        }
    }

    QList<const Target *> incognitos;
    for (const auto &t : m_targets) {
        if (t.incognito && !t.browserHidden) {
            incognitos.append(&t);
        }
    }
    std::stable_sort(incognitos.begin(), incognitos.end(), [&orderRank](const Target *a, const Target *b) {
        const auto parentRank = [&orderRank](const Target *t) {
            QString id = t->id;
            if (id.endsWith(QLatin1String(":private"))) {
                id.chop(8);
            } else if (id.endsWith(QLatin1String(":incognito"))) {
                id.chop(10);
            } else if (id.endsWith(QLatin1String(":tor"))) {
                id.chop(3); // keeps the trailing ':'
                int best = std::numeric_limits<int>::max();
                for (auto it = orderRank.cbegin(); it != orderRank.cend(); ++it) {
                    if (it.key().startsWith(id)) {
                        best = std::min(best, it.value());
                    }
                }
                return best;
            }
            return orderRank.value(id, std::numeric_limits<int>::max());
        };
        return parentRank(a) < parentRank(b);
    });

    QVariantList out;
    for (const auto *t : incognitos) {
        QVariantMap m;
        m[QStringLiteral("targetId")] = t->id;
        m[QStringLiteral("name")] = t->displayName();
        m[QStringLiteral("discoveredName")] = t->discoveredName();
        m[QStringLiteral("iconName")] = t->icon;
        m[QStringLiteral("hidden")] = t->hidden;
        out.append(m);
    }
    return out;
}

QVariantList TargetModel::browsers() const
{
    struct Browser {
        QString id;
        QString name;
        QString icon;
        bool flatpak = false;
        bool hidden = false;
        int profiles = 0;
        int containers = 0;
    };
    QMap<QString, Browser> byId;
    for (const auto &t : m_targets) {
        if (t.browserId.isEmpty()) {
            continue;
        }
        Browser &b = byId[t.browserId];
        b.id = t.browserId;
        b.icon = t.browserIcon;
        b.hidden = t.browserHidden;
        if (t.kind == Kind::Container) {
            // A container's browserName is its profile's full name.
            ++b.containers;
        } else {
            b.name = t.browserName;
            b.flatpak = QFileInfo(t.exec).fileName() == QLatin1String("flatpak");
            if (!t.incognito) {
                ++b.profiles;
            }
        }
    }
    QList<Browser> sorted = byId.values();
    std::stable_sort(sorted.begin(), sorted.end(), [](const Browser &a, const Browser &b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });

    QVariantList out;
    for (const auto &b : std::as_const(sorted)) {
        QStringList detail;
        detail << QString::number(b.profiles) + (b.profiles == 1 ? QStringLiteral(" profile") : QStringLiteral(" profiles"));
        if (b.containers > 0) {
            detail << QString::number(b.containers)
                    + (b.containers == 1 ? QStringLiteral(" container") : QStringLiteral(" containers"));
        }
        QString text = detail.join(QStringLiteral(", "));
        // Two installs of one browser (native and Flatpak, say) need telling apart.
        const auto sameName = std::count_if(sorted.cbegin(), sorted.cend(),
                                            [&b](const Browser &o) { return o.name == b.name; });
        if (sameName > 1) {
            QString install = b.id;
            install.remove(QLatin1String("macapp:"));
            install.remove(QLatin1String("winapp:"));
            if (b.flatpak) {
                install = QStringLiteral("Flatpak, ") + install;
            }
            text = QString(install + QStringLiteral(" · ") + text);
        }
        QVariantMap m;
        m[QStringLiteral("browserId")] = b.id;
        m[QStringLiteral("name")] = b.name;
        // The page's search reads this on every list; a row without the role
        // makes the card's visible binding loop.
        m[QStringLiteral("discoveredName")] = b.name;
        m[QStringLiteral("iconName")] = b.icon;
        m[QStringLiteral("detail")] = text;
        m[QStringLiteral("hidden")] = b.hidden;
        out.append(m);
    }
    return out;
}

} // namespace Lane
