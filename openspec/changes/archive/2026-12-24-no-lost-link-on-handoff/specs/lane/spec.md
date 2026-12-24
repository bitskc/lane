## ADDED Requirements

### Requirement: Failed hand-off keeps the link
When a Lane process cannot hand its command to the running instance and cannot
become the running instance, it SHALL show a window that names the problem,
shows any link it was given and offers to copy it. It SHALL NOT open a browser,
SHALL NOT end another process and SHALL NOT log the link. Failures that follow
while the window is open SHALL add their links to it. A start with --daemon
SHALL show nothing.

#### Scenario: Running instance does not answer
- **WHEN** a link is opened and the running Lane does not acknowledge it
- **THEN** a window shows the link with a button that copies it

#### Scenario: More clicks while the window is open
- **WHEN** another link fails the same way
- **THEN** it appears in the same window

#### Scenario: Background start
- **WHEN** lane --daemon cannot reach the running instance
- **THEN** it exits without a window
