## Why

Lane can remove tracking parameters, unwrap an Outlook link and expand a short
link, and the picker did not say so or offer a way back.

## What Changes

- The picker shows one line naming the changes to the link it will open,
  only when there are any.
- Alt+O or "Open original" opens the link as clicked in the selected
  destination, through the same launch checks.

## Capabilities

### Modified Capabilities

- `lane`: the picker reports link changes.
