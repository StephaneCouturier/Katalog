---
id: Dev-Release
title: Release Process
description: "Steps to prepare, package and publish a Katalog release"
---

# Release Process

This page describes the steps to Release Katalog.<br/>
The sections follow the check list of the Release issue, in the same order.

## Release issue (check list)

Each release has its own issue on GitHub.

| Field | Value |
|---|---|
| Name | `Release x.xx` |
| Type, label | Task, `3_Code_improvement` |
| Milestone | x.xx |
| Project status | *In Progress* for the version in development, *Release Backlog* for the later ones |

Description:

```markdown
This issue is a check list to help preparing and publishing the Release

Details of each step: [Release Process](https://stephanecouturier.github.io/Katalog/docs/development/Dev-Release)

Functional updates
- [ ] Version number, date
- [ ] Clean Application Output: no debug messages, errors, and warnings

Language & documentation
- [ ] Language updates
- [ ] Comments, code style, and structure.
- [ ] Documentation (inc build and copy to /docs)
- [ ] Update xml version note for Flatpak

Packaging
- [ ] Pre-build Linux AppImages & macOS on katalog_development in Github
- [ ] Build Windows Portable
- [ ] Build Windows AdvancedInstaller
- [ ] Merge and push katalog_development to katalog_master
- [ ] Build Linux and macOS versions with gitHub Actions

Publishing
- [ ] Load packages to SourceForge
- [ ] Define Default package for Linux, Windows, macOS
- [ ] Release publish (sourceforge)
- [ ] Release publish (github)
- [ ] Release publish (Facebook)
- [ ] Close the Version (inc. GitHub issues and milestone)
- [ ] Submit Flatpak update
- [ ] Inform users who submitted bugs or ideas
```

---
## Functional updates

### Version number, date
KDE-aligned versioning policy that works with current major.minor approach.

#### Core Principles
1. Single Source of Truth: **CMakeLists.txt defines the version**
2. Automatic Propagation: Version flows to code via CMake
3. Consistent Naming: Align with KDE practices while keeping the major.minor format (patch number only used in Katalog for Flathub publishing)
4. Automatic Dates: Build-time date generation

#### Version Format
- CMakeLists.txt: `VERSION 2.8`
  - Katalog 3: `qt_quick/CMakeLists.txt` — `project(... VERSION 3.0)` and `KATALOG_VERSION_STRING`
  - Katalog 2: `qt_widgets/CMakeLists.txt` — `project(... VERSION 2.13)`
  - A pre-release version string contains `alpha` or `beta`; it makes Katalog 3 use its own pre-release settings file. The release string must contain neither.
- Date: `KATALOG_RELEASE_DATE` in `qt_quick/CMakeLists.txt` holds the target date during the development; set the actual date for the release
- Tags: `v2.8`, `v2.9`
- Display: "Katalog 2.8"

#### Database Schema Versioning
see [SpecVersions](SpecVersions)
- **Schema version = App version** when DB changes occur
- **Schema version unchanged** when no DB changes (like 2.7 staying at 2.6)

### Clean Application Output
- No debug messages, errors, and warnings, when running the Debug version from the console with the Fusion style (`QT_QUICK_CONTROLS_STYLE=Fusion`, the style used on Windows, macOS and the AppImage).
- Known and accepted: Kirigami's `StackView has detected conflicting anchors`

---
## Language & documentation

### Language updates
- `lupdate` finds no new text, no unfinished translation left (except `en_US`)
- `python3 translations/scripts/check_translations.py --summary` reports 0
- `.qm` files up to date in `translations/`
- A quick look at the new features in French

### Comments, code style, and structure
No new compiler warning, no leftover debug or commented-out code in the files changed since the last release (see [Code Practices](Dev-CodePractice)).

### Documentation
- **Review page:** `Dev-DocUpdates-<version>.md` up to date and reviewed, and its *New screenshots* done (`grep -la screenshot-placeholder docs_src/static/img/*.png` lists none) (see [Documentation](Dev-Documentation#release-review))
- **User pages:** English, French and Czech, version badge of **all** the user pages set to the release version
- **Links** of the `Dev-DocUpdates` page written with `/docs/` (see [Documentation](Dev-Documentation#links))
- **Build:** `npm run build` without error, copy to /docs

### Update xml version note for Flatpak
In `packaging/linux/io.github.stephanecouturier.katalog.appdata.xml`:
- New `<release>` entry with **one sentence** naming the main new features (no list, no advice: these belong to the release notes)
- Same date as in `qt_quick/CMakeLists.txt`
- Screenshot URLs still valid on `katalog_master`

---
## Packaging {#building-the-packages}

Local folder for the packages: `/Katalog/Release/x.xx`

### Pre-build Linux AppImages & macOS on katalog_development
- **macOS yml:** update it if using new KF6 libraries.
- **GitHub builds, duration:** the first Linux build on a branch compiles KF6 (about 16 minutes
  instead of 3). `katalog_master` cannot use the cache made on `katalog_development`.
- **GitHub builds, download error (403) from `invent.kde.org`:** the KDE server refuses the
  request; use the mirror on `https://github.com/KDE/` first, as done for `plasma-wayland-protocols`.

### Build Windows Portable
- **Source:** before building, update the source and check that `git log -1` shows the
  same commit as `katalog_development` on GitHub. An outdated source brings back bugs that are
  already fixed (seen in 3.1: folder paths starting with `/C:/`).
- **Package content:** `org/kde/kirigami/styles/Fusion/Theme.qml` is the copy from
  `packaging/Theme.qml` (see [SpecK3Deployment](SpecK3Deployment)), and `imageformats` contains
  `qwebp.dll`, needed for `.webp` storage pictures.

### Build Windows AdvancedInstaller
Same source and package content as the Windows Portable.

### Merge and push katalog_development to katalog_master {#merge-to-katalog_master}
`katalog_master` only receives releases, so the merge is a fast-forward: master moves to the
last commit of `katalog_development`, with no merge commit. Commit everything on
`katalog_development` first.

```
git checkout katalog_master
git pull origin katalog_master
git merge --ff-only katalog_development
git push origin katalog_master
git checkout katalog_development
```

If `--ff-only` stops with "Not possible to fast-forward", master has a commit that development
does not: look at it (`git log katalog_development..katalog_master`) before going further.

### Build Linux and macOS versions with GitHub Actions
- **No need to build twice:** the merge is a fast-forward, so a package built from
  `katalog_development` can be released if nothing that goes into the application changed between
  its commit and `katalog_master`. The commit is shown on the page of the run.

---
## Publishing

### Load packages to SourceForge
Despite some features in GitHub to provide downloads, SourceForge is still used as the place for user to download all versions.

https://sourceforge.net/projects/katalogg/files/

Benefits: 
* auto selection of latest version based on Operating System
* download tracking and reporting system
* anonymous Help & Requests forum

### Define Default package for Linux, Windows, macOS
Default version per OS is set on SourceForge.

### Release publish (sourceforge, github, Facebook) {#release-notes}
The three use the same release notes.

Written as a draft release on GitHub during the development, then reused for SourceForge and Facebook.

**Title:** `vx.xx - ` and the 2 to 4 main changes, separated by commas.

**Sections**, always in this order:

| Section | Content |
|---|---|
| ✨ Main improvements | One line per feature: `- **#123** AREA: description`. If useful, 1 or 2 lines of explanation and a link to the documentation. Bug fixes are summarised in one line. |
| ⚠️ Technical changes | Always: the advice to backup the collections. |
| | **Database updates**, if the schema changed: what the new fields are for, and what happens if an older version opens the collection (see [SpecVersions](SpecVersions)). |
| | Any other change or action needed from existing users: settings, permissions, slow first run. |
| 📦 Distribution Formats | Windows, Linux, macOS, Flathub; new, changed or discontinued formats. |
| 📋 Release details | Links: issues of the milestone, code changelog (previous version...this version), download, documentation. |

**Links to the documentation:** always write the final address, `https://stephanecouturier.github.io/Katalog/docs/...`, even when the page is not published yet: it works once the documentation is published with the release. Never use a `localhost` address.

**Facebook version:** the same text as GitHub, word for word, with the same sections, order and icons. Only what Facebook cannot show changes: no `###` or `**`, links written in full. Title: `🚀 Release x.xx - ` and the main changes, as decided by the maintainer. A line of tags at the end: `#Katalog #OpenSource #Linux #Windows #macOS #KDE`.

**Before publishing:**
- The documentation links open the right page. On the `Dev-DocUpdates` page, opened from its full address, also click a few links
- Version numbers updated in the milestone and changelog links (the changelog link works once the `vx.xx` tag exists)

### Close the Version {#close-the-version}

**Close the released version** (example: 3.1)
1. Check that all the issues of the milestone are closed.
2. Close the milestone on GitHub.

**Start the new version** (example: 3.2)
1. Create the milestone of the release + 2, with its target date (example: create 3.3 when releasing 3.1).
2. In `qt_quick/CMakeLists.txt`, set the new version number and its target date, the due date of its milestone:
   - `project(... VERSION 3.2)`
   - `KATALOG_VERSION_STRING "3.2"`
   - `KATALOG_RELEASE_DATE "2027-03-31"`

### Submit Flatpak update {#flatpak-on-flathub}
Flathub builds Katalog from its own repository,
[flathub/io.github.stephanecouturier.Katalog](https://github.com/flathub/io.github.stephanecouturier.Katalog),
which holds a copy of the manifest. The copy in `packaging/linux/` is the reference: update it
first (`tag` and `commit`), then copy it to the Flathub repository. Do this after the `vx.xx` tag is pushed and
`katalog_master` is merged, because the manifest builds from that tag and the metainfo
screenshots are read from `katalog_master`.

1. Clone the Flathub repository and create a branch for the release:
   ```
   git clone https://github.com/flathub/io.github.stephanecouturier.Katalog.git
   cd io.github.stephanecouturier.Katalog
   git checkout -b update-x.xx
   ```
   If the repository is already cloned, update it first: `git checkout master && git pull`.
2. Copy the updated `packaging/linux/io.github.stephanecouturier.Katalog.yml` over the one in
   the Flathub repository, and check the difference with `git diff`. Besides `tag` and
   `commit`, check `runtime-version`: the KDE runtime version is its Qt version, so it must
   match the Qt minor version of the release builds (the Qt version installed in
   `.github/workflows/Katalog_3_Build_linux_qt6_appimage.yml`).
3. Commit, push and open the pull request:
   ```
   git add io.github.stephanecouturier.Katalog.yml
   git commit -m "Update to x.xx"
   git push -u origin update-x.xx
   ```
   - The `git push` output shows a link to create the pull request; open it, or go to the
     repository on GitHub and use **Compare & pull request**.
   - The pull request targets the default branch (`master`). Title: `Update to x.xx`.
   - Once it is open, the Flathub bot starts a test build and posts its result as a comment.
     If the build fails, fix the manifest in the same branch and push again; to start a new
     build without changes, comment `bot, build`.
   - When the test build succeeds, the bot's comment gives a command to install the test
     version: install it and check that Katalog starts and shows the new version.
4. Merge the pull request. Flathub then builds and publishes the official version, usually
   within a few hours. Check the page: https://flathub.org/en/apps/io.github.stephanecouturier.Katalog

To follow the build and publication:
- Flathub builds: https://flathub.org/en/builds (search for `io.github.stephanecouturier.Katalog`)
- On GitHub, the status icon next to the last commit of the Flathub repository's `master` lists
  each stage with its own link: the build (`builds/x86_64`, a run in
  [flathub-infra/vorarbeiter](https://github.com/flathub-infra/vorarbeiter/actions/workflows/build.yml)),
  then `flat-manager/commit`, `flat-manager/publish` and `flat-manager/update-repo`
  (pages on `hub.flathub.org/status/`). The release is live once `update-repo` succeeds.

### Inform users who submitted bugs or ideas

---

## Description & Summaries

This section is the **single source of truth** for all Katalog descriptions.

Update here first, then propagate to each target location listed below.

### Level 1 — One-liner (generic name)
```
File catalog manager
```

| Target | Location |
|---|---|
| `Katalog.desktop` GenericName | `packaging/linux/Katalog.desktop` |
| `appdata.xml` summary | `packaging/linux/io.github.stephanecouturier.katalog.appdata.xml` |

### Level 2 — One sentence
```
Catalog your devices to search, analyze, and backup your files.
```

| Target | Location |
|---|---|
| `Katalog.desktop` Comment | `packaging/linux/Katalog.desktop` |
| `README.md` (root) | `README.md` |
| `CLAUDE.md` | `CLAUDE.md` |
| SourceForge / Short Summary | https://sourceforge.net/p/katalogg/admin/overview |
| Katalog / About page | mainj.cpp |

### Level 3 — Short summary (~3 lines)
```
Catalog your devices to search, analyze, and backup your files:
- Create catalogs from different sources or devices
- Search and explore files even when the devices are disconnected
- Organize and backup your collection of files, and get statistics
```

| Target | Location |
|---|---|
| Facebook "Bio" | External |
| SourceForge / Full Description | External |


### Level 4 — Normal summary & features (less than 10 lines)

```
Catalog your devices to search, analyze, and backup your files:
- Create catalogs from different devices, including metadata or checksums
- Search and explore files even when the devices are disconnected
- Search with advanced filters using including metadata or checksums, and find duplicates or differences
- Organize your collection of devices and files, and get statistics
- Backup or Archive files between catalogs
- Multiple language support, OpenSource, Cross-platform (Linux, Windows, macOS)
```

| Target | Location |
|---|---|
| Flathub description in `appdata.xml` | `packaging/linux/io.github.stephanecouturier.katalog.appdata.xml` |
| SourceForge / Features | External |
| `README.md` body | `README.md` |
| Flathub Description | External |


### Level 5 — Addition to Normal summary (~5 lines)

```
User documentation:
- Get started/Tutorial: https://stephanecouturier.github.io/Katalog/docs/tutorial
- Download (Linux Flathub):  https://flathub.org/en/apps/io.github.stephanecouturier.Katalog
- Download (other versions): https://sourceforge.net/projects/katalogg
- Documentation: https://stephanecouturier.github.io/Katalog/docs/Overview
- Development: https://stephanecouturier.github.io/Katalog/docs/Dev-Overview
- Facebook: https://www.facebook.com/Katalog-107117844916308
```

| Target | Location |
|---|---|
| SourceForge / Full Description | External |
| `README.md` body | `README.md` |

### Level 6 — Not used, drafts
```
For digital archivists, content creators, system administrators, and anyone who needs to organize
and track large collections of files across multiple storage devices.
```
