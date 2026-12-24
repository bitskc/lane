#include "core/router.h"

#include <QTest>

using namespace Lane;

static Target makeBrowser(const QString &id, const QString &name, bool def = false)
{
    Target t;
    t.id = id;
    t.kind = Kind::BrowserProfile;
    t.engine = Engine::Gecko;
    t.name = name;
    t.browserName = QStringLiteral("Zen");
    t.isBrowserDefault = def;
    return t;
}

static Target makeChromiumBrowser(const QString &id, const QString &name, const QString &brand = QStringLiteral("Brave"))
{
    Target t;
    t.id = id;
    t.kind = Kind::BrowserProfile;
    t.engine = Engine::Chromium;
    t.name = name;
    t.browserName = brand;
    return t;
}

static Target makeContainer(const QString &baseId, int containerId, const QString &name)
{
    Target t;
    t.id = baseId + QStringLiteral(":container:") + QString::number(containerId);
    t.kind = Kind::Container;
    t.engine = Engine::Gecko;
    t.name = name;
    t.browserName = QStringLiteral("Zen");
    t.containerId = containerId;
    t.containerName = name;
    return t;
}

static Target makePwa(const QString &id, const QString &name, const QString &scope)
{
    Target t;
    t.id = id;
    t.kind = Kind::Pwa;
    t.engine = Engine::Pwa;
    t.name = name;
    t.browserName = QStringLiteral("PWA");
    t.pwaScope = scope;
    return t;
}

static Target makeAction(const QString &id, const QString &name)
{
    Target t;
    t.id = id;
    t.kind = Kind::Action;
    t.engine = Engine::Action;
    t.name = name;
    t.browserName = QStringLiteral("Lane");
    return t;
}

class RouterTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void ruleWinsOverPwa()
    {
        QList<Target> targets{makePwa(QStringLiteral("pwa:gh"), QStringLiteral("GitHub"), QStringLiteral("https://github.com/")),
                              makeBrowser(QStringLiteral("browser:zen:work"), QStringLiteral("Work"), true)};
        Config cfg;
        cfg.preferPwa = true;
        Rule r;
        r.pattern = QStringLiteral("github.com");
        r.scope = MatchScope::Domain;
        r.targetId = QStringLiteral("browser:zen:work");
        cfg.rules = {r};
        Click c;
        c.matchUrl = QStringLiteral("https://github.com/x");
        c.host = QStringLiteral("github.com");
        const Decision d = route(c, targets, cfg);
        QCOMPARE(d.action, Decision::Action::Launch);
        QCOMPARE(d.target.id, QStringLiteral("browser:zen:work"));
        QCOMPARE(d.reason, QStringLiteral("rule"));
    }

    void pwaAutoOpen()
    {
        QList<Target> targets{makePwa(QStringLiteral("pwa:claude"), QStringLiteral("Claude"), QStringLiteral("https://claude.ai/")),
                              makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true)};
        Config cfg;
        cfg.preferPwa = true;
        cfg.pickerPolicy = PickerPolicy::NoRule;
        Click c;
        c.matchUrl = QStringLiteral("https://claude.ai/chat/1");
        c.host = QStringLiteral("claude.ai");
        const Decision d = route(c, targets, cfg);
        QCOMPARE(d.action, Decision::Action::Launch);
        QCOMPARE(d.target.id, QStringLiteral("pwa:claude"));
        QCOMPARE(d.reason, QStringLiteral("pwa"));
    }

    void rememberedHost()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("browser:brave:personal"), QStringLiteral("Personal")),
                              makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true)};
        Config cfg;
        cfg.remembered.insert(QStringLiteral("news.ycombinator.com"), QStringLiteral("browser:brave:personal"));
        Click c;
        c.matchUrl = QStringLiteral("https://news.ycombinator.com/item?id=1");
        c.host = QStringLiteral("news.ycombinator.com");
        const Decision d = route(c, targets, cfg);
        QCOMPARE(d.target.id, QStringLiteral("browser:brave:personal"));
        QCOMPARE(d.reason, QStringLiteral("remembered"));
    }

    // A dangling long remembered key must not shadow a live shorter one.
    // 795f8c7 removed reload-time auto-pruning, so the dead entry can sit
    // in the config forever; decide() must walk past it to the next
    // matching key instead of falling through to the picker.
    void rememberedDanglingLongKeyFallsBackToShorter()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("browser:brave:personal"), QStringLiteral("Personal")),
                              makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true)};
        Config cfg;
        cfg.remembered.insert(QStringLiteral("github.com"), QStringLiteral("browser:brave:personal"));
        cfg.remembered.insert(QStringLiteral("github.com/bitskc"), QStringLiteral("browser:gone:uninstalled"));
        Click c;
        c.matchUrl = QStringLiteral("https://github.com/bitskc/lane");
        c.host = QStringLiteral("github.com");
        const Decision d = route(c, targets, cfg);
        QCOMPARE(d.reason, QStringLiteral("remembered"));
        QCOMPARE(d.target.id, QStringLiteral("browser:brave:personal"));
        QCOMPARE(d.memoryKey, QStringLiteral("github.com"));
    }

    // A fully dangling remembered set still falls through to the rest of
    // the ladder (picker on NoRule here), it does not produce a Launch
    // aimed at a dead target.
    void rememberedAllDanglingFallsThrough()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true)};
        Config cfg;
        cfg.pickerPolicy = PickerPolicy::NoRule;
        cfg.remembered.insert(QStringLiteral("github.com"), QStringLiteral("browser:gone:uninstalled"));
        Click c;
        c.matchUrl = QStringLiteral("https://github.com/bitskc/lane");
        c.host = QStringLiteral("github.com");
        const Decision d = route(c, targets, cfg);
        QCOMPARE(d.action, Decision::Action::Pick);
    }

    // A hidden target on the longer key is a deliberate choice, unlike a
    // dead one: the walk must stop there instead of borrowing the broader
    // key's browser. github.com/work -> hidden Work profile must not open
    // in whatever github.com is remembered for.
    void rememberedHiddenLongKeyDoesNotBorrowShorterKey()
    {
        Target work = makeBrowser(QStringLiteral("browser:zen:work"), QStringLiteral("Work"));
        work.hidden = true;
        QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true),
                              makeBrowser(QStringLiteral("browser:brave:personal"), QStringLiteral("Personal")),
                              work};
        Config cfg;
        cfg.pickerPolicy = PickerPolicy::NoRule;
        cfg.remembered.insert(QStringLiteral("github.com"), QStringLiteral("browser:brave:personal"));
        cfg.remembered.insert(QStringLiteral("github.com/work"), QStringLiteral("browser:zen:work"));
        Click c;
        c.matchUrl = QStringLiteral("https://github.com/work/repo");
        c.host = QStringLiteral("github.com");
        const Decision d = route(c, targets, cfg);
        QCOMPARE(d.action, Decision::Action::Pick);
        QVERIFY(d.reason != QStringLiteral("remembered"));
        QCOMPARE(d.memoryKey, QStringLiteral("github.com/work"));

        // The forced picker agrees: nothing is suggested.
        const auto ranked = rankForPicker(c, targets, cfg);
        for (const auto &row : ranked) {
            QVERIFY2(!row.suggested, qPrintable(row.id));
        }
    }

    void pickerWhenNoRule()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true)};
        Config cfg;
        cfg.preferPwa = true;
        cfg.pickerPolicy = PickerPolicy::NoRule;
        Click c;
        c.matchUrl = QStringLiteral("https://example.com");
        c.host = QStringLiteral("example.com");
        const Decision d = route(c, targets, cfg);
        QCOMPARE(d.action, Decision::Action::Pick);
    }

    void neverUsesDefault()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true)};
        Config cfg;
        cfg.pickerPolicy = PickerPolicy::Never;
        cfg.defaultTargetId = QStringLiteral("browser:zen:def");
        Click c;
        c.matchUrl = QStringLiteral("https://example.com");
        c.host = QStringLiteral("example.com");
        const Decision d = route(c, targets, cfg);
        QCOMPARE(d.action, Decision::Action::Launch);
        QCOMPARE(d.reason, QStringLiteral("default"));
    }

    void forcePicker()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true)};
        Config cfg;
        cfg.pickerPolicy = PickerPolicy::Never;
        Click c;
        c.matchUrl = QStringLiteral("https://example.com");
        c.forcePicker = true;
        const Decision d = route(c, targets, cfg);
        QCOMPARE(d.action, Decision::Action::Pick);
    }

    void conflictPicker()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("a"), QStringLiteral("A")),
                              makeBrowser(QStringLiteral("b"), QStringLiteral("B"))};
        Config cfg;
        Rule r1;
        r1.pattern = QStringLiteral("ex");
        r1.scope = MatchScope::Any;
        r1.targetId = QStringLiteral("a");
        Rule r2 = r1;
        r2.targetId = QStringLiteral("b");
        r1.id = QStringLiteral("one");
        r2.id = QStringLiteral("two");
        cfg.rules = {r1, r2};
        Click c;
        c.matchUrl = QStringLiteral("https://example.com");
        // Default policy: the order of the rules decides.
        QCOMPARE(route(c, targets, cfg).ruleId, QStringLiteral("one"));
        cfg.rules = {r2, r1};
        QCOMPARE(route(c, targets, cfg).target.id, QStringLiteral("b"));
        for (PickerPolicy policy : {PickerPolicy::Conflict, PickerPolicy::Always}) {
            cfg.pickerPolicy = policy;
            const Decision d = route(c, targets, cfg);
            QCOMPARE(d.action, Decision::Action::Pick);
            QCOMPARE(d.reason, QStringLiteral("conflict"));
        }
    }

    void conflictHonorsFirstRuleWhenPickerNever()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("a"), QStringLiteral("A")),
                              makeBrowser(QStringLiteral("b"), QStringLiteral("B"))};
        Config cfg;
        cfg.pickerPolicy = PickerPolicy::Never;
        Rule r1;
        r1.pattern = QStringLiteral("ex");
        r1.scope = MatchScope::Any;
        r1.targetId = QStringLiteral("a");
        Rule r2 = r1;
        r2.targetId = QStringLiteral("b");
        cfg.rules = {r1, r2};
        Click c;
        c.matchUrl = QStringLiteral("https://example.com");
        const Decision d = route(c, targets, cfg);
        QCOMPARE(d.action, Decision::Action::Launch);
        QCOMPARE(d.target.id, QStringLiteral("a"));
        QCOMPARE(d.reason, QStringLiteral("rule"));
    }

    // A matching PWA is flagged suggested, not moved: row order is the
    // user's list, so the browser they put first stays first.
    void pickerFlagsPwaSuggestedWithoutReordering()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true),
                              makePwa(QStringLiteral("pwa:gh"), QStringLiteral("GitHub"), QStringLiteral("https://github.com/"))};
        Config cfg;
        Click c;
        c.matchUrl = QStringLiteral("https://github.com/x");
        const auto ranked = rankForPicker(c, targets, cfg);
        QCOMPARE(ranked.first().id, QStringLiteral("browser:zen:def"));
        QCOMPARE(ranked.at(1).id, QStringLiteral("pwa:gh"));
        QCOMPARE(ranked.at(1).suggested, true);
        QCOMPARE(ranked.at(0).suggested, false);
    }

    void pickerSkipsIncognito()
    {
        Target priv = makeBrowser(QStringLiteral("browser:zen:def:private"), QStringLiteral("Default (Private)"), false);
        priv.incognito = true;
        QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true), priv};
        Config cfg;
        Click c;
        c.matchUrl = QStringLiteral("https://example.com");
        const auto ranked = rankForPicker(c, targets, cfg);
        QCOMPARE(ranked.size(), 1);
        QCOMPARE(ranked.first().id, QStringLiteral("browser:zen:def"));
    }

    void pickerHonorsTargetOrder()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true),
                              makeBrowser(QStringLiteral("browser:brave:personal"), QStringLiteral("Personal")),
                              makeBrowser(QStringLiteral("browser:firefox:work"), QStringLiteral("Work"))};
        Config cfg;
        cfg.targetOrder = {QStringLiteral("browser:firefox:work"),
                           QStringLiteral("browser:brave:personal"),
                           QStringLiteral("browser:zen:def")};
        Click c;
        c.matchUrl = QStringLiteral("https://example.com");
        const auto ranked = rankForPicker(c, targets, cfg);
        QCOMPARE(ranked.size(), 3);
        QCOMPARE(ranked.at(0).id, QStringLiteral("browser:firefox:work"));
        QCOMPARE(ranked.at(1).id, QStringLiteral("browser:brave:personal"));
        QCOMPARE(ranked.at(2).id, QStringLiteral("browser:zen:def"));
    }

    // The suggested flag follows targetOrder too: a remembered target
    // gets the badge at whatever row the user's order puts it on.
    void pickerSuggestedStaysInTargetOrder()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true),
                              makeBrowser(QStringLiteral("browser:brave:personal"), QStringLiteral("Personal")),
                              makePwa(QStringLiteral("pwa:gh"), QStringLiteral("GitHub"), QStringLiteral("https://github.com/"))};
        Config cfg;
        cfg.targetOrder = {QStringLiteral("browser:zen:def"),
                           QStringLiteral("pwa:gh"),
                           QStringLiteral("browser:brave:personal")};
        Click c;
        c.matchUrl = QStringLiteral("https://github.com/x");
        const auto ranked = rankForPicker(c, targets, cfg);
        QCOMPARE(ranked.size(), 3);
        QCOMPARE(ranked.at(0).id, QStringLiteral("browser:zen:def"));
        QCOMPARE(ranked.at(1).id, QStringLiteral("pwa:gh"));
        QCOMPARE(ranked.at(1).suggested, true);
        QCOMPARE(ranked.at(2).id, QStringLiteral("browser:brave:personal"));
    }

    // With no matching PWA, a remembered destination is the suggestion.
    void pickerRememberedIsSuggested()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true),
                              makeBrowser(QStringLiteral("browser:brave:personal"), QStringLiteral("Personal"))};
        Config cfg;
        cfg.remembered.insert(QStringLiteral("news.ycombinator.com"), QStringLiteral("browser:brave:personal"));
        Click c;
        c.matchUrl = QStringLiteral("https://news.ycombinator.com/item?id=1");
        const auto ranked = rankForPicker(c, targets, cfg);
        QCOMPARE(ranked.size(), 2);
        QCOMPARE(ranked.at(1).id, QStringLiteral("browser:brave:personal"));
        QCOMPARE(ranked.at(1).suggested, true);
        QCOMPARE(ranked.at(0).suggested, false);
    }

    // The forced picker must suggest the same target route() would have
    // auto-opened: a dangling longer key cannot hide the live shorter one
    // from the Suggested badge and the initial selection.
    void pickerSuggestsLiveKeyPastDanglingLongerKey()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true),
                              makeBrowser(QStringLiteral("browser:brave:personal"), QStringLiteral("Personal"))};
        Config cfg;
        cfg.remembered.insert(QStringLiteral("github.com"), QStringLiteral("browser:brave:personal"));
        cfg.remembered.insert(QStringLiteral("github.com/bitskc"), QStringLiteral("browser:gone:uninstalled"));
        Click c;
        c.matchUrl = QStringLiteral("https://github.com/bitskc/lane");
        const auto ranked = rankForPicker(c, targets, cfg);
        QCOMPARE(ranked.size(), 2);
        QCOMPARE(ranked.at(1).id, QStringLiteral("browser:brave:personal"));
        QCOMPARE(ranked.at(1).suggested, true);
        QCOMPARE(ranked.at(0).suggested, false);
    }

    // action:copy moved out of the picker list into a footer control
    // (Controller::copyCurrent(), bound to Ctrl+C); it must never appear
    // as a row, whether it would have been reached via the general target
    // list or by explicit targetOrder pinning. Other Kind::Action targets
    // (e.g. action:email) are unaffected by this and still excluded from
    // the default ranking the same way they always were.
    void pickerExcludesCopyAction()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true),
                              makeAction(QStringLiteral("action:copy"), QStringLiteral("Copy link")),
                              makeAction(QStringLiteral("action:email"), QStringLiteral("Email link"))};
        Config cfg;
        Click c;
        c.matchUrl = QStringLiteral("https://example.com");
        const auto ranked = rankForPicker(c, targets, cfg);
        QCOMPARE(ranked.size(), 1);
        QCOMPARE(ranked.first().id, QStringLiteral("browser:zen:def"));
    }

    // moveIdsAmongSiblings() writes every target into targetOrder, actions
    // included, so the first reorder used to add an "Email link" row.
    void pickerExcludesEmailActionAfterReorder()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("a"), QStringLiteral("A")),
                              makeAction(QStringLiteral("action:email"), QStringLiteral("Email link"))};
        Config cfg;
        cfg.targetOrder = {QStringLiteral("a"), QStringLiteral("action:email")};
        Click c;
        c.matchUrl = QStringLiteral("https://example.com");
        QCOMPARE(rankForPicker(c, targets, cfg).size(), 1);
    }

    // #67: everything saved against a merged duplicate container still
    // resolves to the one that was kept.
    void mergedContainerIdStillRoutes()
    {
        Target dev = makeContainer(QStringLiteral("browser:zen:def"), 6, QStringLiteral("Dev"));
        const QString dropped = QStringLiteral("browser:zen:def:container:7");
        dev.aliasIds = {dropped};
        const QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true), dev};
        Click c;
        c.matchUrl = QStringLiteral("https://example.com/x");
        c.host = QStringLiteral("example.com");

        Config byRule;
        Rule r;
        r.pattern = QStringLiteral("example.com");
        r.targetId = dropped;
        byRule.rules = {r};
        QCOMPARE(route(c, targets, byRule).target.id, dev.id);

        Config byMemory;
        byMemory.remembered.insert(QStringLiteral("example.com"), dropped);
        QCOMPARE(route(c, targets, byMemory).target.id, dev.id);
        QVERIFY(danglingRememberedKeys(targets, byMemory).isEmpty());

        Config byDefault;
        byDefault.defaultTargetId = dropped;
        QCOMPARE(defaultTarget(targets, byDefault)->id, dev.id);
    }

    void pickerOrderFollowsFormerIds()
    {
        Target profile = makeBrowser(QStringLiteral("browser:firefox_firefox:abc"), QStringLiteral("Me"), true);
        profile.aliasIds = {QStringLiteral("browser:firefox_firefox:default")};
        const QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default")), profile};
        Config cfg;
        cfg.targetOrder = {profile.aliasIds.first(), targets.first().id};
        Click c;
        c.matchUrl = QStringLiteral("https://example.com/");
        QCOMPARE(rankForPicker(c, targets, cfg).first().id, profile.id);
    }

    void pickerExcludesCopyActionEvenWhenPinnedInTargetOrder()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true),
                              makeAction(QStringLiteral("action:copy"), QStringLiteral("Copy link"))};
        Config cfg;
        cfg.targetOrder = {QStringLiteral("action:copy"), QStringLiteral("browser:zen:def")};
        Click c;
        c.matchUrl = QStringLiteral("https://example.com");
        const auto ranked = rankForPicker(c, targets, cfg);
        QCOMPARE(ranked.size(), 1);
        QCOMPARE(ranked.first().id, QStringLiteral("browser:zen:def"));
    }

    void unsafeUrlNeverAutoLaunches()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true)};
        Config cfg;
        cfg.pickerPolicy = PickerPolicy::Never;
        cfg.defaultTargetId = QStringLiteral("browser:zen:def");
        Click c;
        c.matchUrl = QStringLiteral("file:///etc/passwd");
        c.openUrl = QStringLiteral("file:///etc/passwd");
        const Decision d = route(c, targets, cfg);
        QCOMPARE(d.action, Decision::Action::Pick);
        QCOMPARE(d.reason, QStringLiteral("blocked"));
        // Asking for the picker does not hide the warning.
        c.forcePicker = true;
        QCOMPARE(route(c, targets, cfg).reason, QStringLiteral("blocked"));
    }

    void danglingRememberedKeysFindsMissingTargetsOnly()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true)};
        Config cfg;
        cfg.remembered.insert(QStringLiteral("news.ycombinator.com"), QStringLiteral("browser:zen:def"));
        cfg.remembered.insert(QStringLiteral("old-site.example"), QStringLiteral("browser:firefox:uninstalled"));
        const QStringList dangling = danglingRememberedKeys(targets, cfg);
        QCOMPARE(dangling.size(), 1);
        QCOMPARE(dangling.first(), QStringLiteral("old-site.example"));
    }

    void privateCounterpartGeckoMatchesPrivateSibling()
    {
        Target def = makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true);
        Target priv = makeBrowser(QStringLiteral("browser:zen:def:private"), QStringLiteral("Default (Private)"));
        priv.incognito = true;
        QList<Target> targets{def, priv};
        const Target result = privateCounterpart(targets, def);
        QCOMPARE(result.id, priv.id);
    }

    void privateCounterpartChromiumMatchesIncognitoSibling()
    {
        Target def = makeChromiumBrowser(QStringLiteral("browser:brave:Default"), QStringLiteral("Default"));
        Target inc = makeChromiumBrowser(QStringLiteral("browser:brave:Default:incognito"), QStringLiteral("Default (Incognito)"));
        inc.incognito = true;
        QList<Target> targets{def, inc};
        const Target result = privateCounterpart(targets, def);
        QCOMPARE(result.id, inc.id);
    }

    // Brave ships a separate Tor profile alongside the regular incognito
    // sibling; Alt+P on the normal Brave profile must land on
    // ":incognito", never accidentally on ":tor" just because it is also
    // present and also marked incognito.
    void privateCounterpartBraveDoesNotMatchTorSibling()
    {
        Target def = makeChromiumBrowser(QStringLiteral("browser:brave:Default"), QStringLiteral("Default"));
        Target tor = makeChromiumBrowser(QStringLiteral("browser:brave:tor"), QStringLiteral("Tor"));
        tor.incognito = true;
        QList<Target> targets{def, tor};
        const Target result = privateCounterpart(targets, def);
        QVERIFY(result.id.isEmpty());
    }

    void privateCounterpartContainerStripsToBaseAndFindsPrivate()
    {
        Target base = makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true);
        Target container = makeContainer(QStringLiteral("browser:zen:def"), 1, QStringLiteral("Work"));
        Target priv = makeBrowser(QStringLiteral("browser:zen:def:private"), QStringLiteral("Default (Private)"));
        priv.incognito = true;
        QList<Target> targets{base, container, priv};
        const Target result = privateCounterpart(targets, container);
        QCOMPARE(result.id, priv.id);
    }

    void privateCounterpartAlreadyIncognitoReturnsSelf()
    {
        Target priv = makeBrowser(QStringLiteral("browser:zen:def:private"), QStringLiteral("Default (Private)"));
        priv.incognito = true;
        QList<Target> targets{priv};
        const Target result = privateCounterpart(targets, priv);
        QCOMPARE(result.id, priv.id);
    }

    void privateCounterpartFailsClosedForGenericPwaAndAction()
    {
        Target pwa = makePwa(QStringLiteral("pwa:gh"), QStringLiteral("GitHub"), QStringLiteral("https://github.com/"));
        Target action = makeAction(QStringLiteral("action:email"), QStringLiteral("Email link"));
        Target custom;
        custom.id = QStringLiteral("custom:script");
        custom.kind = Kind::Custom;
        custom.engine = Engine::Generic;
        custom.name = QStringLiteral("Script");
        QList<Target> targets{pwa, action, custom};
        QVERIFY(privateCounterpart(targets, pwa).id.isEmpty());
        QVERIFY(privateCounterpart(targets, action).id.isEmpty());
        QVERIFY(privateCounterpart(targets, custom).id.isEmpty());
    }

    void privateCounterpartNoSiblingFailsClosed()
    {
        Target lone = makeBrowser(QStringLiteral("browser:zen:def"), QStringLiteral("Default"), true);
        QList<Target> targets{lone};
        QVERIFY(privateCounterpart(targets, lone).id.isEmpty());
    }

    void activityDefaultWinsOverGlobalDefault()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("browser:zen:global"), QStringLiteral("Global"), true),
                              makeBrowser(QStringLiteral("browser:brave:work"), QStringLiteral("Work"))};
        Config cfg;
        cfg.pickerPolicy = PickerPolicy::Never;
        cfg.defaultTargetId = QStringLiteral("browser:zen:global");
        cfg.activityDefaults.insert(QStringLiteral("act-work"), QStringLiteral("browser:brave:work"));

        Click c;
        c.matchUrl = QStringLiteral("https://example.com");
        // No Activity context: the global default still applies.
        const Decision d0 = route(c, targets, cfg);
        QCOMPARE(d0.action, Decision::Action::Launch);
        QCOMPARE(d0.target.id, QStringLiteral("browser:zen:global"));

        // Under the configured Activity the per-Activity fallback wins.
        c.activityId = QStringLiteral("act-work");
        const Decision d1 = route(c, targets, cfg);
        QCOMPARE(d1.action, Decision::Action::Launch);
        QCOMPARE(d1.target.id, QStringLiteral("browser:brave:work"));
        QCOMPARE(d1.reason, QStringLiteral("default"));

        // An Activity with no entry in activityDefaults falls back to
        // the global default.
        c.activityId = QStringLiteral("act-fun");
        const Decision d2 = route(c, targets, cfg);
        QCOMPARE(d2.target.id, QStringLiteral("browser:zen:global"));
    }

    void activityScopedRuleWinsOverUnscoped()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("a"), QStringLiteral("A")),
                              makeBrowser(QStringLiteral("b"), QStringLiteral("B"))};
        Config cfg;
        cfg.pickerPolicy = PickerPolicy::Never;
        Rule general;
        general.pattern = QStringLiteral("ex");
        general.scope = MatchScope::Any;
        general.targetId = QStringLiteral("a");
        Rule scoped = general;
        scoped.targetId = QStringLiteral("b");
        scoped.activity = QStringLiteral("act-work");
        cfg.rules = {general, scoped};

        Click c;
        c.matchUrl = QStringLiteral("https://example.com");
        c.activityId = QStringLiteral("act-work");
        const Decision d = route(c, targets, cfg);
        QCOMPARE(d.action, Decision::Action::Launch);
        QCOMPARE(d.target.id, QStringLiteral("b"));
        QCOMPARE(d.reason, QStringLiteral("rule"));
    }

    void activityScopedRuleFallsThroughElsewhere()
    {
        QList<Target> targets{makeBrowser(QStringLiteral("a"), QStringLiteral("A")),
                              makeBrowser(QStringLiteral("b"), QStringLiteral("B"))};
        Config cfg;
        cfg.pickerPolicy = PickerPolicy::Never;
        Rule general;
        general.pattern = QStringLiteral("ex");
        general.scope = MatchScope::Any;
        general.targetId = QStringLiteral("a");
        Rule scoped = general;
        scoped.targetId = QStringLiteral("b");
        scoped.activity = QStringLiteral("act-work");
        cfg.rules = {general, scoped};

        Click c;
        c.matchUrl = QStringLiteral("https://example.com");
        // A different Activity: the scoped rule is gated out and the
        // unscoped rule applies.
        c.activityId = QStringLiteral("act-fun");
        const Decision d1 = route(c, targets, cfg);
        QCOMPARE(d1.target.id, QStringLiteral("a"));

        // No Activity at all: same outcome, matching pre-feature Lane.
        c.activityId.clear();
        const Decision d2 = route(c, targets, cfg);
        QCOMPARE(d2.target.id, QStringLiteral("a"));
    }
};

QTEST_MAIN(RouterTest)
#include "test_router.moc"
