# Lane roadmap

Goal: the best browser chooser there is. Researched 2026-12-24. Pick from the
top: the order is value for effort. Sizes: S under half a day, M one to a few
days. Platforms: L = Linux, M = macOS, W = Windows.

On `dev`, not yet released: Windows port, excluding a whole browser, bulk edit and
moving several destinations, rule order and "Test a link", profiles from Firefox's
profile manager, snap profiles, Helium and Yandex profiles, background short-link
expansion, Shift for the picker, recent links, "what changed" and open original,
edit link, new window, settings backup, first-run checklist, Hurl import, rules and
"Always" by source app on Windows, address rules, warnings on rules that never apply,
changing or forgetting a stored choice from the picker, "Choose again" after a silent
open, keeping the link when a browser fails to start, noticing newly installed
browsers. Numbers below are kept
from the first version of this list, so there are gaps. Dia, Comet and Mullvad are
left out until someone can confirm where they keep profiles.

"Tests" means what can be checked without a real desktop (CTest, offscreen QML).

## Backlog

Everything that could be built and tested without other hardware is on `dev`. What is
left of the first list:

### 4. Rules by the app a link came from, on macOS (M; M)
- Windows is built. macOS needs the sender from the URL Apple event
  (`src/app/SourceInfo.cpp`) and a Mac to confirm it: helper processes (Electron,
  `open`) may be the reported sender.
- Not possible on Plasma Wayland; do not fake it there.

### 15. Import rules from other choosers (M; W and M)
- Hurl is built. Another format needs a real sample file first; do not write a parser
  from guesswork. Finicky configs are JavaScript and will not be executed.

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
  the first part of the path? Built: years, sections and languages no longer count.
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
