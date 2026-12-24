## ADDED Requirements

### Requirement: Open in a new window
Pressing Alt+N (Option+N on macOS) in the picker SHALL open the link in a new window of the highlighted Gecko or Chromium profile, with the URL as one argument, and SHALL honour "Always for this site". For any other destination, containers included, the picker SHALL stay open and say the option is unavailable.

#### Scenario: Profile
- **WHEN** the user highlights a browser profile and presses Alt+N
- **THEN** the browser is asked for a new window with that profile

#### Scenario: Unsupported
- **WHEN** the user presses Alt+N on a container, web app or custom app
- **THEN** nothing opens and the picker says why
