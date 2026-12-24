## Why
When a rule or a remembered choice picks wrong for one link, there is no way to say "ask me this time" (roadmap item 5).

## What Changes
- Shift held when a link arrives shows the picker, on macOS and Windows.
- A blocked link keeps its warning even when the picker was asked for.

## Capabilities
### Modified Capabilities
- `lane`: the routing pipeline accepts Shift as a request for the picker.

## Impact
Platform seam, the single-instance payload, `Controller::handleArgs`, Preferences text. Linux is unchanged.
