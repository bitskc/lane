## Why

A new user has to find the default browser button, start at login, hiding and a
test run across Settings. The only guidance is that Settings opens once.

## What Changes

- The Overview page of a new install shows four steps with live ticks: default
  browser, start at login, turn off unused browsers, try the picker.
- The list can be skipped. Once skipped or finished it never returns. Anyone
  who already has a config never sees it.
- Overview names the current default app instead of its desktop file, and shows
  the default browser status with one primary button.

## Impact

- New optional config key `firstRunSteps`, written only for a new install. A new
  install now writes its config at first start.
