## MODIFIED Requirements

### Requirement: macOS application build
On macOS, Lane SHALL build its full application as a relocatable `Lane.app` bundle with bundle identifier `app.lane.Lane`, using Qt 6, the same C++ core and the same `app.lane.ui` QML module as Linux. The macOS target SHALL NOT require D-Bus, LayerShellQt, extra-cmake-modules or any KDE library. `lane-core` SHALL remain pure Qt with no Objective-C++ sources. The Linux build and its behavior SHALL be unchanged.

#### Scenario: Configure and build on macOS
- **WHEN** Lane is configured on an Apple-Silicon Mac with Xcode, Qt 6.11 or newer, CMake and Ninja
- **THEN** the build produces `Lane.app` and all core and application tests build

#### Scenario: No D-Bus dependency on macOS
- **WHEN** `Lane.app` starts on macOS
- **THEN** it does not link or call D-Bus activation, and startup does not exit because no bus exists

#### Scenario: Linux is unchanged by the seam refactor
- **WHEN** the `Platform` interface gains the macOS-driven methods before any macOS file exists
- **THEN** the full Linux ctest suite passes and the Linux native smoke (launch, picker with nonzero hit areas, default-browser state, notification) matches the run recorded before the refactor

#### Scenario: Bundle has no host-specific library paths
- **WHEN** every Mach-O file inside `Lane.app` is inspected with `otool -L`
- **THEN** no dependency path begins with `/opt/homebrew` or `/usr/local`

#### Scenario: Pull request
- **WHEN** a pull request is opened, from a fork or not
- **THEN** the macOS app is built and its tests run on a hosted runner, and no job of it reaches the self-hosted Mac
