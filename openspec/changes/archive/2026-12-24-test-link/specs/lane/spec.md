## ADDED Requirements

### Requirement: Test a link in Settings
The Rules page SHALL show where an entered link would go and why, deciding it the same way as `lane --explain`, and SHALL NOT open anything or make a network request while doing so.

#### Scenario: Rule
- **WHEN** the user enters a link that a rule matches
- **THEN** the page names the destination and the rule

#### Scenario: Refused link
- **WHEN** the user enters a link Lane would not open
- **THEN** the page says it is refused

#### Scenario: Short link
- **WHEN** the user enters a short link and expansion is on
- **THEN** the page says a real click expands it first, without expanding it
