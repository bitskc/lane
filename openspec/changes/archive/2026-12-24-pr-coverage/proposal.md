# Proposal: pr-coverage

## Why

| Issue | Root cause | Fix |
|---|---|---|
| #133 | The only macOS job runs on a self-hosted runner, which pull requests must not reach | A second job on a GitHub-hosted Mac, for pull requests only |
| #141 warnings | No warning flags outside ECM's defaults | `-Wall -Wextra` for every target |
| #141 minimal build | It was built with tests off | Tests on, and run |

Already in place: release builds run the tests (`packaging/linux/build-tarball.sh`), and the `package-linux` job builds with PlasmaActivities on every pull request. `packaging/PKGBUILD` is right to depend on `plasma-activities`: the library is present at build time, so the binary links it.

## Capabilities
- `cross-platform`: MODIFIED macOS application build.
