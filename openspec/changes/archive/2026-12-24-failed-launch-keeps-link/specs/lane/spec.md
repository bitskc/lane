## ADDED Requirements

### Requirement: Failed launch offers the link again
When a destination fails to start, Lane SHALL rescan destinations and show the
picker for the same link, without the failed destination, saying which one did
not open. It SHALL NOT open any destination until the user chooses one, SHALL
wait while another link has the picker or hold bar, and SHALL do this once per
link: a second failure only notifies. After a failed private open the link
SHALL NOT enter recent links.

#### Scenario: Browser is gone
- **WHEN** a rule, a remembered choice or the user picks a destination that does not start
- **THEN** the picker shows that link and says it could not open there

#### Scenario: Private open fails
- **WHEN** a private window fails to start
- **THEN** the picker returns, nothing opens and the link is not listed in recent links
