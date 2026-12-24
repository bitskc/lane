# Design: routing-correctness

## D1. Two tiers, one cleaner
`stripTrackingParams(url, removed, keepIdentity)`. `runPipeline` calls it once for `matchUrl` and once for `openUrl`. The key lists stay in `pipeline.cpp`, their only consumer.

## D2. Aliases, not a config migration
`findTarget()` tries exact ids first, then `aliasIds`. Rules, remembered sites, defaults and Activity defaults all go through it. Rewriting config on disk was rejected: a transient `containers.json` read would make the rewrite permanent. Hidden state, display names and order stay keyed on the kept id, because hiding one duplicate must not hide the other.

## D3. Several URLs
`handleArgs` opens the first and keeps the rest in `m_waitingUrls`. The next one opens when `openUrl` has returned and neither the picker nor the hold bar is visible, driven by `QWindow::visibleChanged` through a queued call. `ClickGate` is untouched: its queue covers clicks that arrive during unshortening. Quit empties the list first; otherwise each cancel would raise the next picker.

## D4. Clipboard
Qt has no public suffix list, so this is a heuristic. `md`, `rs`, `sh`, `py` and `pl` are busy TLDs (`docs.rs`, `bun.sh`), so they stay accepted.

## D5. #65's suggested fix does not work
Chopping `:tor` gives `browser:<app>`, which is no target's id: Chromium profiles are `browser:<app>:<profile>`. The test uses the real id shapes.
