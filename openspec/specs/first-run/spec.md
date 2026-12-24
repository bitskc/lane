# first-run Specification

## Purpose
What a new install sees first: a short checklist on Overview, never for existing users.

## Requirements

### Requirement: A new install gets a checklist
Lane SHALL show a checklist on the Overview page when it starts without a
config, with a tick per finished step, and SHALL keep it across restarts until
it is skipped or every step is done.

#### Scenario: Someone who already uses Lane
- **WHEN** Lane starts and a config exists without `firstRunSteps`
- **THEN** no checklist is shown

#### Scenario: Skipping
- **WHEN** the user presses "Skip setup"
- **THEN** the checklist is gone and does not return after a restart

#### Scenario: Default browser stays opt-in
- **WHEN** the user finishes or skips any step without pressing the default
  browser button
- **THEN** Lane does not change the default browser

### Requirement: The current default app is named
The Overview page SHALL name the app that opens links by its application name,
not by a file or identifier.

#### Scenario: Linux desktop entry
- **WHEN** the handler is `brave-browser.desktop` with a `Name=` line
- **THEN** the page shows that name
