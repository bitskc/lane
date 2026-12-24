## ADDED Requirements

### Requirement: Edit the link in the picker
The picker SHALL let the user edit the link (Alt+L). Enter SHALL run the edited address through the same pipeline as a clicked link and show the picker for the result without opening it. Esc SHALL restore the previous link. An address that is not a safe http or https URL SHALL be refused with a visible reason. While editing, controls that would open or share the previous link SHALL be disabled.

#### Scenario: Edited address
- **WHEN** the user applies an edited address with a tracking parameter
- **THEN** the picker shows it cleaned and nothing is launched

#### Scenario: Refused address
- **WHEN** the user applies a file or javascript address
- **THEN** the picker says why and keeps the previous link

#### Scenario: Escape
- **WHEN** the user presses Esc while editing
- **THEN** the field closes and the picker stays open with the previous link
