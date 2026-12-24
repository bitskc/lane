## ADDED Requirements

### Requirement: Rule order is priority
Lane SHALL use the first rule in the saved order that matches a link and has a usable target. When the picker policy is `conflict` or `always` and matching rules name different targets, Lane SHALL show the picker instead. Settings SHALL let the user move a rule up or down by keyboard and mouse and SHALL save the order. A rule with an empty pattern SHALL match nothing.

#### Scenario: First match
- **WHEN** two rules match a link, name different targets, and the picker policy is `no-rule`
- **THEN** Lane opens the link in the target of the upper rule

#### Scenario: Move a rule
- **WHEN** the user presses Move down on a rule
- **THEN** the rule and focus move together and the new order is saved

#### Scenario: New rule
- **WHEN** the user presses Add rule
- **THEN** an empty rule appears with its pattern field focused, and it matches no link
