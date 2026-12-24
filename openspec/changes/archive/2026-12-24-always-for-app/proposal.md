## Why
Writing a rule for an app means a trip to Settings (roadmap item 10).

## What Changes
- When the sender is known, the picker offers "Always for links from <app>" (Alt+F), which adds a program rule and says so in a notification.

## Capabilities
### Modified Capabilities
- `lane`: the picker can create a rule for the sending app.

## Impact
`Controller`, `RuleModel`, picker.
