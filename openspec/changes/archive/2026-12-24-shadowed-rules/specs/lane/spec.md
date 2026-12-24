## ADDED Requirements

### Requirement: Rules that can never apply are pointed out
The Rules page SHALL say when an enabled rule can never apply because an enabled rule above it with a usable destination matches everything it does, and SHALL say nothing when that is not certain. Where the picker policy asks about disagreeing rules, a rule with a different destination from the one above still counts and SHALL NOT be noted.

#### Scenario: Broad above narrow
- **WHEN** "example.com" is above "docs.example.com" with another destination and the policy does not ask
- **THEN** the lower rule names the upper one and offers to move above it

#### Scenario: Asking policy
- **WHEN** the same two rules are used with the "conflict" or "always" policy
- **THEN** there is no note
