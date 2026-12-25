# Releasing Lane

This is the checklist for cutting a Lane release. It works the same
whether a human runs it by hand or an agent runs it.

The version number lives in one place: `project(lane VERSION x.y.z)`
in the top-level `CMakeLists.txt`. `ecm_setup_version` turns that into
`lane_version.h` at configure time, and the app reads
`LANE_VERSION_STRING` from there. `lane --version`, the About dialog,
and the Settings sidebar all pick the number up automatically. Do not
hardcode a version anywhere else, and do not put a version number in
QML.

## Versioning

Lane is pre-1.0. Normal semver rules apply, with the usual 0.x
caveat: a 0.x minor bump can still contain a breaking change.

- Patch release (`0.1.0` -> `0.1.1`): bug fixes only, no new user
  facing behavior.
- Minor release (`0.1.0` -> `0.2.0`): new features, while still 0.x.
- 1.0.0: Andy decides when Lane is done enough to call it 1.0. Nobody
  else bumps to 1.0.

## Three files move together

Every release touches exactly these three places, in lockstep:

1. `CMakeLists.txt` - bump `project(lane VERSION x.y.z ...)`.
2. `CHANGELOG.md` - turn the `## [Unreleased]` section into a dated
   section for the new version, then add a fresh empty `Unreleased`
   section above it.
3. `data/app.lane.Lane.metainfo.xml` - add a new `<release>` entry at
   the top of `<releases>` (newest first) with the version and date,
   and a short human-readable summary. Do not paste the whole
   changelog entry in here; a few bullet points is enough.

If any one of these is out of sync with the others, the release is not
ready.

## Steps

Release from the `main` branch after the changes you want are merged.

1. **Confirm the changelog is current.** Every user-facing PR since
   the last release should already have an `Unreleased` bullet (see
   `CONTRIBUTING.md`). Read through `git log` since the last tag and
   fill in anything missing.

2. **Bump the version.**

   ```bash
   # edit CMakeLists.txt: project(lane VERSION 0.2.0 LANGUAGES CXX)
   ```

3. **Update the changelog.** Move `## [Unreleased]` content into a new
   `## [0.2.0] - YYYY-MM-DD` section (today's date, in your local
   timezone is fine). Add a blank `## [Unreleased]` section back above
   it with `Nothing yet.` Update the comparison links at the bottom of
   the file.

4. **Update the AppStream metainfo.** Add the matching `<release>`
   entry to `data/app.lane.Lane.metainfo.xml`, newest first:

   ```xml
   <release version="0.2.0" date="YYYY-MM-DD">
     <description>
       <p>Short summary of the release.</p>
       <ul>
         <li>Notable change one</li>
         <li>Notable change two</li>
       </ul>
     </description>
   </release>
   ```

5. **Reconfigure, rebuild, and test.** The version string is baked in at
   configure time (`ecm_setup_version` writes `lane_version.h`), so you
   must re-run CMake after bumping `CMakeLists.txt`. If you do not have a
   `build/` directory yet, create one first.

   ```bash
   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$HOME/.local"
   cmake --build build
   cmake --install build
   ctest --test-dir build --output-on-failure
   ```

   `appstreamtest` only validates AppStream metadata after a real install
   to the configured prefix. Running `ctest` before `cmake --install`
   makes that test pass with "Not installed yet, skipping".

6. **Validate the metainfo file** (optional but recommended if you
   have `appstreamcli` installed):

   ```bash
   appstreamcli validate --pedantic data/app.lane.Lane.metainfo.xml
   ```

   `appstreamcli` will flag `PolyForm-Noncommercial-1.0.0` as not
   being on its list of well-known SPDX license identifiers, or may
   otherwise note it as an uncommon license. That is expected and
   correct. Lane's license is PolyForm Noncommercial, not GPL or MIT,
   and the metainfo file must say so honestly even if some tooling
   does not recognize it. Do not change `project_license` to make a
   validator happy. As of this writing the file validates cleanly
   apart from a pre-existing pedantic note about the component ID
   (`app.lane.Lane`) containing uppercase letters, which is
   intentional: it matches the D-Bus name and desktop file ID.

7. **Commit the release.**

   ```bash
   git add CMakeLists.txt CHANGELOG.md data/app.lane.Lane.metainfo.xml
   git commit -m "Release v0.2.0"
   ```

8. **Tag it.** Use an annotated tag so it carries a message and date:

   ```bash
   git tag -a v0.2.0 -m "Lane 0.2.0"
   ```

9. **Push.**

   ```bash
   git push origin HEAD
   git push origin v0.2.0
   ```

10. **GitHub Release.** Pushing a `v*` tag triggers
    `.github/workflows/release.yml`. It has three jobs:

    - `package` builds, tests, and packs Lane on every Linux
      architecture in its matrix: `x86_64` (`ubuntu-latest`) and
      `aarch64` (`ubuntu-24.04-arm`, GitHub's native Arm runner). Each
      entry runs `packaging/linux/build-tarball.sh` inside a
      `fedora:44` container, because Fedora's Qt 6 and KDE
      Frameworks meet the CMake minimums on both architectures and
      Ubuntu's runner images do not. The image tag is pinned so a new
      Fedora release cannot change what the tarball links against
      between a green PR and the tag; bump it deliberately, in
      `ci.yml` and `release.yml` together, and update every
      `Fedora 44` or `fedora:44` in `README.md` and in this file. The build
      dependencies are listed in `packaging/linux/fedora-build-deps.txt`.
    - `windows` builds, tests and packs the Windows zip through
      `.github/workflows/windows.yml`, which `ci.yml` also uses. The zip is
      not signed. The Qt version is pinned in that file.
    - `macos` builds, tests and packs the Apple Silicon zip through
      `.github/workflows/macos.yml`, which `ci.yml` also uses. It is signed
      ad-hoc, not notarized.
    - `release` waits for `windows`, `macos` and every `package` entry, then creates the
      GitHub Release for the tag as a draft, fills the release notes
      from the matching `## [x.y.z]` section of `CHANGELOG.md`, and
      attaches `lane-<version>-linux-x86_64.tar.gz`,
      `lane-<version>-linux-aarch64.tar.gz`, and a `.sha256` file for
      each. Only after the assets are attached and counted does it
      publish the draft, so a failed upload never leaves a public
      release with missing files. If a run fails after the draft
      exists, re-run it: the same draft is reused for the tag. Do not
      re-run the whole workflow or re-push the tag after the release is
      published: the action then replaces the assets on the public
      release, and the rebuilt tarballs are not byte-for-byte
      reproducible, so the published `.sha256` values change. Cut a new
      patch release instead.
      GitHub attaches the source `.zip` and `.tar.gz` itself.

    A failed build or test on either architecture stops the release
    before anything is published. The build also fails if the tag's
    version differs from the one in `CMakeLists.txt`, so a tag pushed
    before the version bump never publishes mislabeled files (this
    includes tags such as `v0.3.0-rc1`). The same packaging also runs
    as the `package-linux` job in `ci.yml` on every push to `main`
    and pull request to `main` or `dev`, so a break shows up before a tag is pushed.

    The Linux tarballs hold an install tree built with prefix `/usr`
    (binary, `.desktop` file, D-Bus service, systemd user unit, icon,
    metainfo, license). Extract one at `/` as root, for example
    `sudo tar -C / -xzf lane-<version>-linux-aarch64.tar.gz` (the archive
    lists files only, so existing directories keep their modes). The
    `.sha256` files are published next to the tarballs, so they detect
    a corrupted download only; they do not prove who built the file.
    The binary links the build distro's Qt 6 (including Qt private
    API used by the compiled QML), KDE Frameworks and libstdc++, so it
    needs a distro with the same Qt 6 minor version as the Fedora
    release in `fedora:44` and a libstdc++ and glibc at least as new,
    with the matching runtime packages installed (the `-devel` names
    in `fedora-build-deps.txt` without the suffix: `qt6-qtbase`,
    `qt6-qtdeclarative`, `qt6-qtsvg`, `layer-shell-qt`,
    `kf6-kwindowsystem`, `plasma-activities`). To build one by hand,
    run `packaging/linux/build-tarball.sh [out-dir]` on the target
    architecture; it writes to `dist/` unless you name another directory.

    There is no AppImage, AUR, or Flathub artifact to build or upload.
    A local macOS bundle is built with `packaging/mac/bundle.sh`. Arch users build from
    `packaging/PKGBUILD`, which lists both `x86_64` and `aarch64`.

    If the release workflow is ever missing or broken, create the
    release by hand instead of skipping it. On an x86_64 host and on an
    aarch64 host (Fedora 44, as in the workflow), check out the tag and run
    `LANE_VERSION=<version> packaging/linux/build-tarball.sh <fresh-dir>`;
    the script then fails if the checkout is not that version, and the
    default `dist/` may hold older builds. Copy both outputs into one
    empty directory named `release-dist` and attach its files as shown
    below; without them the release has no Linux tarballs. Delete any
    draft a failed workflow run left for the tag, never re-run that run
    afterwards (it would replace your assets), then run:

    ```bash
    gh release create v0.2.0 --title "Lane 0.2.0" \
      --notes-file <(sed -n '/## \[0.2.0\]/,/## \[/p' CHANGELOG.md | sed '$d') \
      release-dist/*
    ```

    (That `sed` pulls just the new version's section out of the
    changelog so the release notes are not the whole file.)

## What not to do

- Don't jump straight to 1.0.0 for the first release. This project
  starts at 0.1.0 on purpose.
- Don't duplicate the version number in QML, in a `#define`, or
  anywhere outside `CMakeLists.txt`.
- Don't tell people to `curl | bash` or `wget` a random install
  script. Point them at the build instructions in `README.md` or, once
  packaging exists, at the actual package.
- Don't lie about the license to satisfy a validator. PolyForm
  Noncommercial is the real license.
- Don't tag or publish a release from a state where `ctest` fails.
