# import-rules Specification

## Purpose
Let people coming from another browser chooser bring their rules, without running or hiding anything they did not agree to.

## Requirements

### Requirement: Import rules from Hurl
Lane SHALL add the rules of a Hurl settings file to its own after the user
confirms a preview, and SHALL list every rule it cannot import with a reason.

#### Scenario: A rule for a browser Lane knows
- **WHEN** a ruleset points at a browser profile installed on this computer
- **THEN** the added rule opens in that destination

#### Scenario: A rule that cannot be mapped
- **WHEN** its program is missing, is a shell or interpreter, is on a network
  path, or its pattern cannot be read
- **THEN** it is listed as not imported and nothing is added for it

#### Scenario: Nothing to add
- **WHEN** no rule can be added
- **THEN** Lane shows the report and offers no confirmation
