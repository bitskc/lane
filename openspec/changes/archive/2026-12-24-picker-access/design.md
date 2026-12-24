# Design: picker-access

## D1. Text scale
`Theme.px(n)` multiplies a design size by the application font size over the platform's standard size (10 pt on Linux, 13 on macOS, 9 on Windows), and never shrinks. Settings pages keep their point sizes; they scroll and were not part of the report.

## D2. Hint opacity
Hints at 40 to 55 percent opacity were below 4.5:1. They are now at 70 percent.

## D3. Enter in the footer
Enter still opens the selected row wherever focus is, as it does on the Always checkbox. Space presses the focused control.
