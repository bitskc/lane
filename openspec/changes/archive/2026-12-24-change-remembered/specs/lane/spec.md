## ADDED Requirements

### Requirement: A stored choice can be seen and changed
When a remembered destination applies to the link in the picker, the picker SHALL name it and offer to forget it, and picking with "Always" ticked SHALL replace it. Otherwise the picker SHALL NOT show the line. Settings SHALL let each remembered entry be sent to another destination or forgotten.

#### Scenario: Replace
- **WHEN** `example.com` is remembered and the user ticks "Always" and picks another destination for `example.com/a/b`
- **THEN** the `example.com` entry points at the new destination and no narrower entry is added

#### Scenario: Forget
- **WHEN** the user presses Forget
- **THEN** the entry is removed and the picker stays open

### Requirement: Suggested follows routing
The suggested row SHALL be the destination of a matching rule, else the remembered destination, else a matching web app.

#### Scenario: Remembered beats a web app
- **WHEN** a site has both a remembered destination and a web app
- **THEN** the remembered destination is suggested
