# Lane roadmap

Goal: the best browser chooser there is. Researched 2026-12-24. Pick from the
top: the order is value for effort. Sizes: S under half a day, M one to a few
days. Platforms: L = Linux, M = macOS, W = Windows.

On `dev`, not yet released: Windows port, excluding a whole browser, bulk edit and
moving several destinations, rule order and "Test a link", profiles from Firefox's
profile manager, snap profiles, Helium and Yandex profiles, background short-link
expansion, Shift for the picker, recent links, "what changed" and open original,
edit link, new window, settings backup, first-run checklist. Numbers below are kept
from the first version of this list, so there are gaps. Dia, Comet and Mullvad are
left out until someone can confirm where they keep profiles.

"Tests" means what can be checked without a real desktop (CTest, offscreen QML).

## Backlog

### 4. Rules by the app a link came from, macOS first (M; M, then W)
- Problem: "links from Slack go to my work profile" is impossible in Lane.
- Evidence: the most asked-for routing feature:
  https://github.com/mortenn/BrowserPicker/issues/76, Velja
  (https://sindresorhus.com/velja), OpenIn (https://loshadki.app/openin4/), a
  Choosy user (https://news.ycombinator.com/item?id=40627970). `activeSource()`
  returns nothing on every platform (`src/app/SourceInfo.cpp`).
- Done: macOS fills the sender app from the URL Apple event; Windows uses the
  parent or foreground process. Existing "program" rules match it, `--explain`
  accepts a source for testing, and Settings offers the field only where it works.
  Unknown source matches no source rule.
- Risks: helper processes (Electron, `open`) may be the reported sender. Both
  APIs are my inference and need confirmation on hardware. Not possible on Plasma
  Wayland; do not fake it there.
- Tests: injected `SourceInfo` in `test_clickpath`; the OS lookup needs hardware.

### 10. "Always for links from this app" in the picker (S, after 4; M W)
- Problem: writing an app rule means visiting Settings.
- Evidence: rule-from-the-prompt is praised in Velja
  (https://sindresorhus.com/velja) and asked for in
  https://github.com/U-C-S/Hurl/issues/183.
- Done: when the source is known, a second choice beside "Always for site"
  creates an app rule and it appears in Rules.
- Risks: a broad rule made by one stray keypress; show it in the toast.
- Tests: `test_clickpath`, `test_qml`.

### 15. Import rules from other choosers (M; W and M)
- Problem: switching means retyping every rule.
- Evidence: none of the pickers surveyed advertises this (absence, not proof).
  Browserosaurus is archived (https://github.com/will-stone/browserosaurus), but
  it had no rules to import.
- Done: start with one format for which a real sample file is in the fixtures
  (Hurl or BrowserPicker on Windows are candidates). Unmappable entries are listed.
- Risks: formats not confirmed; do not write a parser from guesswork. Finicky
  configs are JavaScript and will not be executed.
- Tests: fixture files.

Items 16 to 22 come from reading the code as a new user on 2026-12-24. Their
behaviour claims were not reproduced unless a fix has landed since.

### 16. The documented rule example never matches (S; L M W)
- Problem: a user writes `github.com/bitskc`, as the README says, and nothing happens, with no
  explanation. Separately, a Domain rule `x.com` also catches `dropbox.com`.
- Evidence: README.md:167-172 says pattern `github.com/bitskc`, "Look at: Path". Path scope
  compares only the path and query (src/core/matcher.cpp:27, src/core/urlutil.cpp:119-125),
  so `/bitskc/lane` does not contain it. AGENTS.md:106-107 has the same example. A new rule
  defaults to Domain (src/app/RuleModel.cpp, `addRule`), where a pasted path or `https://` URL
  cannot match either. Domain matching is a plain substring (matcher.cpp:75). An invalid regex
  is silently skipped (matcher.cpp:70). A Hurl user was lost in rule syntax:
  https://github.com/U-C-S/Hurl/issues/91.
- Done: for non-regex rules, a pattern with a `/` matches host plus path prefix (scheme
  ignored) in Domain and Path scope; old path-only patterns such as `/bitskc` keep working.
  A Domain pattern containing a dot matches that host and its subdomains only; a pattern
  without a dot stays a substring (existing test `domainSubstring`). The rule row says when a
  regex is invalid. README example passes "Test a link".
- Risks: changes what some existing rules match (someone may rely on `google.` or `.co`
  substrings: patterns with a leading or trailing dot should stay substrings). Say it in the
  changelog.
- Tests: `test_matcher`, `test_rulespage`.

### 17. "Always" keeps the wrong key for many links (S; L M W)
- Problem: "Always for this site" on a news article, a shop page or a Reddit thread remembers a
  folder or a single page, so the next link from the same site asks again. It looks as if Lane
  forgot.
- Evidence: any first path segment not in a fixed word list counts as a "tenant" and the key
  narrows to it (src/core/destination.cpp:187-204). So `/2026/12/story` gives `host/2026`,
  `/r/kde` gives `reddit.com/r`, `/dp/...` gives `amazon.com/dp`, `/my-article` gives that one
  page. The checkbox shows the key, elided in the middle (src/qml/Picker.qml:815, :828).
- Done: the default is the host, except on a short list of hosts where the first segment names
  an owner (github.com, gitlab.com, bitbucket.org, codeberg.org) and for a scoped web app.
  Comma and period work as now. Saved entries are not touched.
- Risks: a product change to path-scoped memory, which the README presents as a feature; people
  on self-hosted forges must press comma. If the owner prefers the current idea, the smaller
  fix is to treat numeric, one- and two-letter and locale segments as not tenants.
- Tests: `test_destination`.

### 18. Changing a remembered choice from the picker (S; L M W)
- Problem: after "Always" picked the wrong browser, the next forced picker (Shift, recent links,
  Esc on the hold bar) does not say a choice is stored. Picking another browser does not change
  it, and unticked "Always" cannot remove it, so the wrong one opens again.
- Evidence: the box starts unticked for every link (src/app/Controller.cpp:953) and memory is
  written only when ticked (:1038-1040). "Suggested" prefers a web app over the remembered
  target (src/core/router.cpp:187-190) although routing prefers memory (:266-275), so it can
  point at the wrong row. In Settings a remembered row can only be forgotten, at once, by
  clicking it (src/qml/pages/RulesPage.qml:338-341).
- Done: when an entry applies, the picker says "Always opens in X" with a "Forget" button, and
  ticking "Always" and picking replaces that entry (the matched key, not a narrower new one).
  "Suggested" follows memory first. Settings rows get a destination combo beside Forget.
- Risks: one more line in a picker that was just made quieter; show it only when an entry
  applies.
- Tests: `test_router`, `test_remembered`, `test_qml`.

### 19. The "Always" controls say what will really happen (S; L M W)
- Problem: three cases where the screen promises something else.
- Evidence: (a) for `localhost` or a LAN address the ticked box saves nothing and says nothing
  (Controller.cpp:1038-1039). (b) If a rule matches the link, the entry is saved but the rule
  wins every time (router.cpp: rules before memory). (c) Preferences offers "Always ask"
  (src/qml/pages/PreferencesPage.qml:12), but remembered sites and web apps still open without
  asking (router.cpp:266-292 returns before the policy).
- Done: in (a) the box is disabled with "Not remembered for local addresses"; in (b) it is
  disabled with "A rule already decides this link"; in (c) the label and description say rules,
  remembered sites and web apps still open directly. Routing does not change.
- Risks: (b) a forced picker with a matching rule must still open the picked browser once.
- Tests: `test_clickpath`, `test_qml`, `test_pickerhints`.

### 20. A browser that fails to start loses the link (S; L M W)
- Problem: a browser is uninstalled or moved while Lane runs. It is still offered; choosing it,
  or a rule pointing at it, gives only "Could not open in X" and the link must be clicked again.
- Evidence: src/app/Controller.cpp:1608-1617 notifies and returns. Targets are rescanned only
  at start, on opening Settings, Rediscover or import.
- Done: after a failed launch Lane rescans and shows the picker for the same link with "Could
  not open in X". A private-window pick keeps its no-fallback rule: the picker returns, nothing
  opens by itself.
- Risks: avoid a loop (show the picker once, never auto-launch from the retry). Inference: on
  macOS `/usr/bin/open` routes may report success for a missing app, so this may not cover them.
- Tests: `test_clickpath` with a target whose exec does not exist.

### 21. "Choose again" on the notification after a silent open (S; L M W)
- Problem: a link opens in the wrong browser from memory, a web app or the fallback. The
  notification names the browser but offers no way to fix it.
- Evidence: `toast()` passes no action (Controller.cpp:1663-1672) although `notify` supports one
  and the takeover alert uses it (:applyDefaultHandlerState). The hold bar is off by default,
  and recent links is three steps away in the tray.
- Done: for `remembered`, `pwa`, `default` and `rule`, the toast has "Choose again", which shows
  the picker for that link (with item 18, the stored choice can be fixed there). The body says
  why ("remembered for github.com/bitskc"). No action on private opens; nothing when toasts
  are off.
- Risks: the URL is held in memory until the notification is answered; keep only the newest.
  Windows has no buttons, so clicking the message is the action. Notification behaviour per
  desktop is inference until tried.
- Tests: `test_clickpath` with a fake platform `notify`, `test_notifymap`.

### 22. A newly installed browser appears without "Rediscover" (M; L M)
- Problem: the user installs a browser, clicks a link, and it is not in the picker. Nothing on
  the picker says to rescan (Alt+R works only when the list is empty, Picker.qml:124-128).
- Evidence: discovery runs only from `reload()` (start, Settings, Rediscover, import). The only
  file watcher is for the default handler (src/app/DefaultBrowserWatcher.cpp). Junction users
  report browsers not shown, though that is about detection, not refresh
  (https://github.com/sonnyp/Junction/issues/197).
- Done: watch the application folders discovery already reads (XDG `applications`,
  `/Applications`) and call the rate-limited `rediscover()`. A new browser profile is picked up
  the same way only if its profile index file is watched too; do that in the same change or
  say it is not covered. Do not rescan under an open picker.
- Risks: Flatpak updates cause bursts (the existing rate limit helps). Windows lists browsers in
  the registry and needs separate work, left out.
- Tests: temporary application folder; a real install on macOS needs hardware.

## Needs a person at real hardware
- macOS: sender app seen for links from Slack, Mail, Terminal, VS Code (item 4).
- macOS and Windows: Shift timing at click (item 5, built); focus on picker open.
- Windows: sender app seen for links from Slack, Outlook, Teams, VS Code (item 4, built).
- Windows: everything that PR 165 cannot prove in CI: default-app registration,
  elevated source apps, high-DPI and multi-monitor picker placement.
- Linux: Snap launch (item 8); a real new-style Firefox profile (item 1);
  fractional scaling and multi-monitor with the layer-shell picker.
- A screen reader pass with Orca, VoiceOver and Narrator.

## Needs an owner decision
- Open Teams, Zoom, Slack and Figma links in their desktop apps, as Velja does.
  Passing https to an app is fine; app schemes break the http/https-only rule.
- Signing, notarization and channels (Homebrew, winget, AUR, Flathub). Probably
  the biggest first-run win, and costs money and accounts.
- Should "Always for this site" remember the whole site by default, instead of
  the first part of the path (item 17)?
- Keep recent links across restarts.
- Picker beside the pointer on macOS and Windows
  (https://github.com/rgdevment/LinkUnbound does this).
- Per-destination letter hotkeys, which compete with type-to-filter.
- A browser extension to send the current tab to another browser (Choosy, Velja,
  OpenIn have one). A second product to maintain.

## Deliberately not building
- Lua or JavaScript scripting: DESIGN.md non-goal. Rules, regex and substitutions
  cover the common cases.
- mailto, PDF and file-type handling: DESIGN.md non-goal
  (asked for in https://github.com/mortenn/BrowserPicker/issues/153).
- Source-app or window-title rules on Wayland: the data is not available.
- Running arbitrary commands from rules: security
  (https://github.com/johnste/finicky/issues/89).
- Safe Browsing, WHOIS, favicons in the picker (Linkquisition has them,
  https://github.com/Strobotti/linkquisition): each sends the link or host to a
  third party before the user chose to open it.
- QR codes (https://github.com/U-C-S/Hurl/issues/24): a dependency for a rare need.
- Accounts, cloud sync, telemetry: trust is the product.
- Recent-browser-first or auto-sorting: the list stays in the user's order.
- Safari or Arc profiles: no launch interface known to me; Velja asks users to
  file Apple feedback for Safari and reports Arc stopping
  (https://sindresorhus.com/velja).

## Research limits
Could not load Browser Tamer's repository (https://github.com/aloneguid/bt, 404)
or Braus's, so no claims rest on them. Choosy was read from its home page only
(https://choosy.app/). Reddit sentiment was not covered. The Hacker News,
Junction, KDE and new-picker claims are from one reading each, not reproduced.
