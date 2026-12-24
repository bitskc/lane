## Why

After "Always" picked the wrong browser, the next picker did not say a choice was stored, unticking could not remove it, and "Suggested" could point at a web app although routing would use the stored choice.

## What Changes

- When a stored choice applies, the picker says "Always opens in X" with Forget.
- The box starts on the stored entry; ticking it replaces that entry, and drops longer entries for the link that would still win.
- "Suggested" follows routing: a rule, then a stored choice, then a web app.
- Remembered rows in Settings can change destination.
- Routing does not change.

## Capabilities

### Modified Capabilities
- `lane`: stored choices can be seen and changed.
