## ADDED Requirements

### Requirement: Installed and removed browsers
Lane SHALL rescan by itself after a program is installed or removed, without polling, and SHALL NOT rescan while the picker is open or a link is being routed.

#### Scenario: A browser is installed while the picker is open
- **WHEN** a browser is installed while the picker is open
- **THEN** the list stays as it is until the picker closes, and then includes the new browser

#### Scenario: A browser is removed
- **WHEN** a browser is uninstalled while Lane is running
- **THEN** it leaves the list without the user choosing Rediscover
