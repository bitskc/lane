## Why

A container is opened by its name. After a rename in the browser, a click
created an empty container with the old name, and new containers were missing
until a rescan.

## What Changes

- A click rescans when a profile's containers were edited.
- The picked container is read again before it is opened. A deleted one is not
  opened; the picker returns.

## Capabilities

### New Capabilities

### Modified Capabilities

- `lane`: containers follow edits made in the browser.

## Impact

Discovery and the launch step. No new dependency.
