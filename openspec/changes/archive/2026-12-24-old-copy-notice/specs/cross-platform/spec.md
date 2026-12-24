## ADDED Requirements

### Requirement: A start from another copy is reported
When a second invocation with no link and no command comes from a different program file than the running instance, Lane SHALL notify the user of the running version and its folder and ask them to quit it first. It SHALL NOT do so for the same file, or for a sender that does not state its path, and it SHALL open a link from another copy as usual. The sender's path SHALL only be compared, never shown or run.

#### Scenario: New version unzipped beside the running one
- **WHEN** `lane` is started from another folder while Lane runs
- **THEN** a notification names the running version and folder

#### Scenario: Link from another copy
- **WHEN** another copy forwards a link
- **THEN** the link is routed and no notification is shown

#### Scenario: Older sender
- **WHEN** the forwarded payload has no program path
- **THEN** no notification is shown
