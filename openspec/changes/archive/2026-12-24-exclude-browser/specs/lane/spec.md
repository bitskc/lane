## ADDED Requirements

### Requirement: Excluding a browser
Lane SHALL let the user turn off an installed browser as a whole. Every target of that browser, including ones discovered later, SHALL behave as a hidden target and SHALL be left out of the Destinations and Private windows lists. Per-target hidden choices SHALL NOT change.

#### Scenario: Turn a browser off
- **WHEN** the user switches Firefox off in the Browsers section
- **THEN** none of its profiles, containers or private windows appear in the picker or the lists, and Firefox stays in the Browsers section

#### Scenario: Turn it back on
- **WHEN** the user switches it on again
- **THEN** its targets return with the hidden choices they had before

#### Scenario: The fallback target belongs to it
- **WHEN** the chosen fallback target is in a turned-off browser
- **THEN** Settings states that it is not used and names the target used instead
