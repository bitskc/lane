## ADDED Requirements

### Requirement: Offered destination when the path names no owner
When the first path segment is all digits, one or two characters, or a locale such as en-us, the picker SHALL offer the host alone as the destination to remember, except on github.com, gitlab.com, bitbucket.org and codeberg.org.

#### Scenario: Section letter
- **WHEN** the link is reddit.com/r/kde
- **THEN** the offered destination is reddit.com

#### Scenario: Short owner on a code host
- **WHEN** the link is github.com/ab/repo
- **THEN** the offered destination is github.com/ab
