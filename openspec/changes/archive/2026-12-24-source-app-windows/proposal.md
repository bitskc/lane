## Why
"Links from Slack go to my work profile" is not possible: Lane never knows which app a link came from (roadmap item 4).

## What Changes
- Windows: the process the click started names its parent as the sender and hands it over with the link.
- Existing "program" rules match it. The Rules page offers the choice where the sender can be seen.
- `lane --explain --from <app>` tries a sender.

macOS needs an Apple event handler beside Qt's and is left out. Plasma Wayland cannot tell.

## Capabilities
### Modified Capabilities
- `lane`: rules can match the app a link came from.

## Impact
`Platform`, single-instance payload, `Controller`, Rules page. `SourceInfo` (an empty stub) is removed.
