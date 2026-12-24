## ADDED Requirements

### Requirement: Always is offered only where it works
For a local or private address, and for a link a rule decides, the picker SHALL disable "Always", say why, and SHALL NOT let the shortcut tick it. Picking a destination SHALL still open the link once.

#### Scenario: Local address
- **WHEN** the picker shows for `http://localhost:3000/`
- **THEN** the box reads "Not remembered for local addresses" and Alt+A does nothing

#### Scenario: A rule matches
- **WHEN** the picker is forced for a link a rule matches
- **THEN** the box reads "A rule already decides this link" and the picked destination opens once
