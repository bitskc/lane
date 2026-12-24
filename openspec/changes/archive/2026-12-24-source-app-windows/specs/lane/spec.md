## ADDED Requirements

### Requirement: Rules by sending app
On Windows a program rule SHALL match the file name of the app that opened the link. Lane SHALL treat the sender as unknown when it cannot be certain: the parent is a shell, a broker, a shared web view or Lane itself, its process id was reused, or it cannot be read. An unknown sender SHALL match no program rule. The sender SHALL NOT be written to logs or disk. The Rules page SHALL offer program rules only where the sender can be seen, and `lane --explain` SHALL accept a sender with `--from`.

#### Scenario: Link from an app
- **WHEN** a program rule names `slack` and Slack opens a link
- **THEN** the link opens in the rule's destination

#### Scenario: Handed on by the shell
- **WHEN** the parent of the started process is `explorer.exe`
- **THEN** no program rule matches
