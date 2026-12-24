## ADDED Requirements

### Requirement: Shift asks for the picker
On macOS and Windows, a web link that arrives while Shift is held SHALL show the picker, whatever rules, remembered choices, the default target or the pause before opening would do. The key SHALL be read by the process the click reached first. Where the OS cannot report it, Lane SHALL NOT mention it in Settings.

#### Scenario: Rule overridden once
- **WHEN** a link that matches a rule arrives with Shift held
- **THEN** the picker is shown and nothing is launched

#### Scenario: Forwarded between processes
- **WHEN** a second Lane process started with Shift held forwards its link
- **THEN** the running Lane treats the link as held with Shift

#### Scenario: Unsafe link
- **WHEN** an unsafe link arrives with Shift held
- **THEN** the picker still shows the blocked warning
