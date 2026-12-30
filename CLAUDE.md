# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

> **PROMPT SHORTHANDS:**
> - **K3** at the start of a prompt → Katalog 3, the Qt Quick / QML / Kirigami desktop application (`qt_quick/`)

> **CRITICAL — File access boundary:**
> - **Full access:** `/home/stephane/Documents/Informatique/Katalog/_Source_Katalog/` — always allowed, no restrictions.
> - **Forbidden:** any other path under `/home/` — never access, read, search, or browse.
> - **System files** (e.g. `/usr/include/KF6/`, `/usr/lib/`, etc.) — request explicit user authorization before accessing, for debugging purposes only.

> **CRITICAL — File safety:**
> - **NEVER delete any file** without the user explicitly and unambiguously saying to delete it.

> **CRITICAL — GitHub is read-only:**
> - **NEVER post or write anything to GitHub** — no issue/PR comments, no PRs, no edits, labels, reactions, closing, releases, pushes, and no project changes. Only READ (e.g. `gh issue view`, `gh pr view`). The single exception is below.
> - Reply drafts stay in the chat; the maintainer posts them himself. Do not ask whether to post them.
> - **Only exception — creating a new issue** (decided 2026-12-23): allowed with `gh issue create` (it runs under the maintainer's account) **only after the maintainer has approved, in the chat, the exact title, body, type, label and milestone** of that issue. Creating it includes, for that new issue only: setting its type, adding it to project 7 and setting its project Status to *Release Backlog*. Nothing else is ever written: no comment, no edit of an existing issue or of any other project item, no closing, no assignee. The login now has the `project` write permission; this rule, not the permission, is the limit.
>   - Title: `AREA: description`.
>     - **Bug:** the expected behaviour, with "should", naming the visible result (e.g. `DEVICES: Storage list sorting by ID should be in numerical order, not text`). The body starts with what happens today.
>     - **Feature / Task:** a short name for the capability or work, without "should", preferably a noun phrase (e.g. `BACKUP: Results Backup with folder paths relative to each device`).
>   - **Spec reference required:** the body cites the requirement it comes from (e.g. `Spec: SpecBackup.md BKP-F41`), however light the preparation. If no row exists yet, add a `[Backlog]` row to the relevant `Spec*.md` first (through the `specifications` agent), then create the issue.
>   - Type: `Feature`, `Bug` or `Task`. Labels (one): `1_Major_feature`, `2_Minor_feature`, `3_Code_improvement`, `4_Bug`, `5_Documentation`.
>   - **Major or Minor:** Major = the user can do something they could not do at all before (a new capability, its own "New: …" headline in the release notes; often a new page or top-level action). Minor = it changes or extends something that exists (a new option, an extra action, a wider scope, a better display; a sub-bullet under an existing feature).
>   - Milestone: the next one after the release in progress (propose it), or the version in development when no release is in progress (`3.2` since 3.1 was released). Project: `Katalog` (project 7). No assignee.

> **CRITICAL — Specifications gate:**
> - Before implementing any feature-scope change, new request, or non-trivial bug fix, obtain a verdict from the `specifications` agent (`.claude/agents/specifications.md`).
> - Proceed only on **IN SPEC**. **VIOLATES CONSTRAINT** and **NOT IN SPEC** require explicit user approval and a spec update *first* — the `docs_src/docs/Spec*.md` file, not the chat, is the record of what is authorised.
> - The current code is **never** a source of requirements: it may contain unauthorised or buggy behaviour. Only `Spec*.md` defines what Katalog is required to do.

> **CRITICAL — Core class changes:**
> - **NEVER add or modify methods in `core/` classes** without explicit user approval first.
> - Before proposing a new core method, always check: does an equivalent already exist in `core/`, or did K2's UI layer have it (see the K2 reference below)? If so, state where it is and ask for approval.
> - The core library was deliberately cleaned up (all SQL moved from the K2 UI to core) before K3 was started, and the code used only by K2 was removed in 3.2 (#869). Any further change to `core/` is a deliberate architectural decision and must be approved in advance.

> **CRITICAL — UI structure:**
> - **NEVER create a new source file** (`.cpp`, `.h`, `.qml`) for a new section or Page without the user explicitly requesting it.
> - If unsure where new code belongs, **ask before creating new files**.

> **Katalog 2 (K2) is removed (3.2, issue #869):**
> - K3 is the only version in the repository. K2 (Qt Widgets, last built version 2.13) is no longer maintained: never propose K2 work, and never ask whether a change concerns K2. Mentions of K2 in the specs are historical.
> - **K2 reference:** `external/_Katalog-2.13-3.0_source_code/` (2.13 and 3.0 source, not in Git, read-only) and Git tag `v3.1`. K3 was ported from K2, so when a K3 behaviour looks wrong or incomplete, or a ported feature is discussed, read the original there first instead of guessing or asking.
> - **Search by concept, not only by label:** the K3 "Selection" page was K2's "Filters" panel (`qt_widgets/mainwindow_tab_filters.cpp`, objects `Filters_*`).
> - **Removed code needed again:** copy it back unchanged from the reference or Git, with approval; never rewrite it from memory.
> - Collections saved by 2.12 and 2.13 must keep opening (`K2R-C1`, `SpecCollectionOpen.md`).

> **CRITICAL — Complete features (K3):** every feature covers:
>   1. **Display** — all the fields, not just a subset
>   2. **Destructive actions** — every Clear/Delete/Keep button has a confirmation dialog
>   3. **Lifecycle hooks** — side-effects on search start, search complete, or save (e.g. saving to the history table, persisting to CSV)
>   4. **Restore/apply** — clicking a history/saved entry restores all criteria, not just the visible ones

> **CRITICAL — User-visible text:**
> - **Never add, change, or delete any user-visible string** (`tr`/`qsTr`/label/message) without quoting the exact before/after and getting explicit per-string approval — even if trivial or a side effect. Matching is byte-for-byte: one character drops the string to English across all 30 languages. Full architecture & rationale: `.claude/agents/translations.md`.
> - If a layout is too wide, solve it with layout changes only. Never shorten label text as a workaround.
> - **Before writing any K3 user-visible text** (labels, status messages, progress reports, dialog text, tooltips, notifications) **always search the existing texts first** (`translations/Katalog_fr_FR.ts`, which also keeps the `vanished` texts that came from K2; `en_US` does not) and reuse the exact string. Creating a new string when one exists wastes a translation slot across 30 languages.
> - **Progress/status messages in K3 MUST follow `SpecProgressReport.md`** (`docs_src/docs/SpecProgressReport.md`). Every status bar message must use `StatusBarMessageBuilder`. NEVER write a raw string where the builder is the specification. Read the spec before implementing any progress or status message.
> - **No "Please" / no imperative orders to the user.** State what is *needed*, do not give a command. Write requirement-style copy in sentence case, e.g. `"Select or enter a tag name."`, `"Provide a name for this new catalog."` — never `"Please enter a tag name."`. This applies to all user-visible text (validation, dialogs, tooltips, status). When reusing an old string that uses "Please", reword it to the requirement form (still needs per-string approval).

> **CRITICAL — Message presentation (K3 / Kirigami):** Pick the channel by whether the user must act, per Kirigami HIG and `docs_src/docs/SpecValidationRules.md`:
> - **Blocking form-validation errors** (missing/invalid field stopping an action) → `Kirigami.InlineMessage` (`MessageType.Warning`) anchored at the top of the form, `showCloseButton: true`, hidden again when the offending field is edited. NEVER a modal dialog or passive notification for validation.
> - **Transient success/info** ("Copied to clipboard", "Catalog created") → `showPassiveNotification`.
> - **Decisions requiring a choice** (Yes/No, destructive confirmation) → modal `Controls.Dialog` / `Kirigami.PromptDialog`.

> **CRITICAL — Version context:**
> - Last **released** version: **Katalog 3.1** (2026-12-28, tag `v3.1`, branch `katalog_master`), on Linux (AppImage), Windows and macOS (SourceForge). Before it: 3.0 (2026-10-15) and 2.12 (2026-06-04).
> - Next version, in **development**: **3.2** (branch `katalog_development`). New issues, requirements and release notes target 3.2.
> - 3.1 is in users' hands, and bug reports arrive from **Linux, Windows and macOS**. When diagnosing a report, consider platform-specific behaviour (window manager, QSettings backend, icon theme, Qt Quick Controls style, file paths) before assuming a logic bug.
> - Released builds store their settings in `katalog_settings.ini`; pre-release builds use `katalog3_prerelease_settings.ini` (`core/collection.cpp`). A change to what Katalog persists must stay readable for existing 3.0 and 3.1 users: state the impact on them up front.
> - **Schema version in development is 3.2** (released: 3.1). Every migration up to and including `Database::runMigration_3_1` has shipped and is **frozen**: do NOT edit them in place, a step added there would never reach collections already stamped 3.1.
> - **`Database::runMigration_3_2` is open until 3.2 is released**, then frozen. Any further schema change goes there, decided with the user first, and MUST be harmless to repeat. A collection already stamped 3.2 by a development build does not run a step added later: it needs a manual step.
> - `DatabaseManager::runMigrations` runs each migration only when the stored schema is older: a 2.12 collection runs 2.12 → 3.0, 3.0 → 3.1, then 3.1 → 3.2, in the same open. New collections are created at 3.2. Details: `SpecVersions.md`.
> - **3.0 and 3.1 have no guard against newer collections:** they open a collection with a newer schema silently (the release notes say not to do it; to be stated again for 3.2).
>
> **Steps in `runMigration_3_2` (the 3.1 → 3.2 migration, open until 3.2 is released):**
> - Adds `device.device_archived` (0 by default, 1 = archived) when missing.
>
> **Steps in `runMigration_3_1` (the 3.0 → 3.1 migration, frozen):**
> - Adds `device_mapping.mapping_target_structure` (`Mirror` by default, or `SameFolder`) when missing.
> - Adds `catalog.catalog_source_type` (`Folder` by default) when missing, sets it to `SearchResults` for the catalogs whose device path was `EXPORT`, then empties that path.
> - Repairs `file.file_full_path` of search-results catalogs (3.0 saved the folder without the file name).
>
> **Steps in `runMigration_3_0` (the 2.12 → 3.0 migration, frozen):**
> - Resets `device.device_order` to 0 (never populated before; harmless to repeat only while no feature stores a non-zero order).
> - Adds `device_mapping.mapping_source_collection`, `device.device_comment`, `storage.storage_user_id` (back-filled from `storage_id`), `device_mapping.mapping_include_empty_dirs` when missing.
> - Drops the v1.22 tables `statistics_catalog`, `statistics_storage`, `virtual_storage`, `virtual_storage_catalog`, `device_catalog` if they exist (never created or used since 2.0).
> - Removes `catalog.catalog_name` (SQLite: table rebuild, because of its UNIQUE constraint).
> - Drops `storage.storage_path`, `catalog.catalog_source_path`, `catalog.catalog_source_path_is_active` when present (`device.device_path` is the only path).
> - Drops `catalog.catalog_file_count`, `catalog.catalog_total_file_size`, `storage.storage_total_space`, `storage.storage_free_space`, `storage.storage_location` when present (the device holds totals and space).
> - Drops `search.search_location` (never given a value), `search.search_storage` and `search.search_catalog` (pre-2.6 scope text, replaced by `selected_device_ID_list`) when present. Collections older than 2.6 are expected to be opened with 2.12 first (release-note advice).
> - Drops `storage.storage_name` and `catalog.catalog_storage` when present (dead v1.xx name copies; `device_name` is the only name — `SpecStorageIdentity.md` STI-C13/C16). Memory-mode files keep their slots, written empty.

## Project Overview

Catalog your devices to search, analyze, and backup your files.

**Tech Stack:** C++17, Qt6 (Widgets, QtQuick, Sql, Charts), KDE Frameworks 6 (KF6)
**Platforms:** Linux (KDE Plasma), Windows, macOS

## Build Commands

```bash
# Configure and build (from project root)
mkdir build && cd build
cmake .. -GNinja -DCMAKE_BUILD_TYPE=Release
ninja

# Debug build
cmake .. -GNinja -DCMAKE_BUILD_TYPE=Debug
ninja

# Update translation source files (.ts)
ninja translations_lupdate

# Compile translations (.qm)
ninja translations_lrelease
```

## Architecture

### Two-Part Structure

| Directory | Role |
|-----------|------|
| `core/` | UI-agnostic business logic, compiled as `katalog-core` static library |
| `qt_quick/` | K3 — Qt Quick / QML / Kirigami UI, linked against `katalog-core` |

### Core Module Organization (`core/`)

| Component | Files | Purpose |
|-----------|-------|---------|
| Data Models | `collection`, `device`, `catalog`, `storage`, `database` | Domain objects and SQLite persistence |
| Search | `search`, `searchjob`, `searchjobstoppable`, `searchmanager` | Search criteria, execution, cancellation, progress |
| Catalog Ops | `catalogjob`, `catalogjobstoppable`, `catalogmanager`, `catalogprogressmanager` | Catalog creation and updates |
| Device Ops | `deviceupdatemanager` | Device management and updates |
| File Processing | `filemetadata`, `filetypemapping`, `parallelmetadataextractor`, `filechecksum` | Metadata extraction and checksums |

### Key Design Patterns

- **Stoppable Jobs**: Long-running operations (`*Stoppable` classes) support cancellation
- **Progress Managers**: Dedicated `*ProgressManager` classes track operation progress
- **Qt Model-View**: Standard item models with proxy models for filtering/sorting

### UI / Core Boundary — STRICT RULE

The two-layer separation is enforced so that `core/` can be reused without modification by other interfaces: K3 is the desktop application, and a Web and a mobile version are ambitions for later.

**What belongs in `core/`:**
- All SQL queries (`QSqlQuery`) — wrap in methods on the relevant domain class (`Catalog`, `Device`, `Collection`, `Tag`, `FileMetadata`, etc.)
- All domain object operations: creating, inserting, updating, deleting `Device`, `Catalog`, `Storage`, `Tag`, etc. — even if they don't contain raw SQL
- File I/O for data files
- Business logic, data transformations, algorithms
- Domain-specific sorting/formatting logic (e.g. metadata field priority order)
- Progress callbacks via `std::function<bool(int, int, QString)>`

**What belongs in `qt_quick/` (UI layer only):**
- Widget construction, layout, signal/slot wiring
- `tr()` translations and all user-visible strings
- HTML/CSS generation for display
- Qt Charts series building
- Error dialogs and user confirmations
- Calling core methods and refreshing UI from their results

**Enforcement rules:**
- `core/` files must **never** include Qt Widgets headers (`QWidget`, `QDialog`, `QMessageBox`, etc.)
- `qt_quick/` files must **not** contain raw `QSqlQuery` — delegate to a core method instead
- Core methods return plain Qt value types (`QString`, `QList`, `QStringList`, `QPair`, etc.), never widget types
- **When reviewing any UI method:** ask "does this touch domain objects or the database?" — if yes, it belongs in core regardless of whether it uses raw SQL

**Reference implementations (established patterns):**
- Single-row DB lookup: `Catalog::getFileChecksum(fileName, folderPath)` → `QString`
- Aggregate query: `Device::getMaxHierarchyDepth(connectionName)` → `int`
- Model self-loading: `Tag::loadFromDatabase(connectionName, filterName)`
- Structured data for display: `FileMetadata::parseExtendedMetadataFields(jsonObj)` → `QList<QPair<QString,QString>>`
- Collection-level query: `Collection::getExcludeDirectories()` → `QStringList`

### K3 UI Layer Organization (`qt_quick/`)

| File / Directory | Role |
|-----------------|------|
| `main.cpp` | App entry point — creates AppManager, registers QML types, sets context properties |
| `appmanager.h/cpp` | Central QML context object: exposes core to QML via Q_PROPERTY / Q_INVOKABLE / signals |
| `adapters/search.h/cpp` | QML-visible Search adapter inheriting `SearchJobStoppable` |
| `adapters/devicelistmodel.h/cpp` | `QAbstractListModel` exposing the device list to QML |
| `Main.qml` | Application window, GlobalDrawer, page stack, dialogs |
| `PageSelection*.qml` | Device selection page and card delegate |
| `PageSearch*.qml` | Search form and results pages |
| `PageDevices*.qml` | Devices page: cards, table and gallery |
| `PageSettings.qml` | Settings page: current connection status + hosted DB config |
| `version.h.in` | CMake-generated version header |

**K3 build commands:**
```bash
cd qt_quick
mkdir -p build/Debug && cd build/Debug
cmake ../.. -GNinja -DCMAKE_BUILD_TYPE=Debug -DBUILD_QT_QUICK=ON
ninja
```

**K3 current state (3.1):**
- All pages are implemented: Selection, Search and results, Explore, Create, Devices, Backup, Statistics, Tags, Settings
- `AppManager` carries too much orchestration logic (reconnect, settings management) that should eventually move to a core `DatabaseManager` — acceptable for now

**Settings:**
- Live `reconnectToDatabase()`: settings are saved and the collection is reopened in place, no app restart
- `qt_quick/adapters/` contains QML-specific adapter classes; `core/` stays UI-agnostic
- Password is stored plain-text in `.ini` and must be loaded back to pre-fill the Settings form

## Dependencies

**Qt6 Components:**
- Core, Widgets, Gui, Sql (SQLite), Charts, Network, LinguistTools

**KDE Frameworks 6:**
- CoreAddons, FileMetaData (core), Archive (K3); Kirigami at runtime

### KDE / KF6 Usage Rules

- **Maximize use of existing KF6 libraries** — especially those already integrated, to avoid cross-platform build risk
- **Approval required before adding any new library** — adding a new Qt6 module or KF6 component to `CMakeLists.txt` requires explicit user approval before writing code
- **Cross-platform simplicity** — prefer Qt6 built-ins over platform-specific APIs; keep CMake configuration minimal; the Windows build must remain viable

## Database

Multiple connection modes: file (SQLite file), memory (SQLite), hosted (Mariadb/MySQL). Schema versioning handles migrations. Memeory mode: Separate files for: devices, catalogs, storage, statistics, search history.

### Memory Mode Caveat

**IMPORTANT:** In Memory database mode, catalog data (files, folders) is NOT pre-loaded in the in-memory database. It must be explicitly loaded from CSV/idx files before querying. When writing code that queries the `file`, `filetemp`, or `folder` tables, always check `collection->databaseMode == "Memory"` and call the appropriate load method first:
- `catalog->loadFoldersToTable()` — loads folder data from `.folders.idx` into the `folder` table
- `catalog->loadCatalogFileListToTable(mutex, stopRequested)` — loads file data from `.idx` into the `file` table

In File/Hosted mode, the data is already in the SQLite database and no pre-loading is needed. Forgetting this check is a recurring source of bugs — features work in File mode but return empty results in Memory mode.

## Translation

**30 languages** supported. Translation files in `translations/`. Uses Qt Linguist (lupdate/lrelease). Files compiled to `.qm` format and bundled via `translations.qrc`.

**Rules:**
- **Do not change existing `tr()` strings** — any change breaks all 30 translations at once
- **Reuse existing messages** wherever semantically appropriate before creating new ones
- All new user-visible strings must be wrapped in `tr()`; run `ninja translations_lupdate` after adding them

## Documentation Requirements

Any change that affects users or future developers must be documented:

- **User-facing feature or change** → document in `docs_src/docs/` (the feature page for the relevant screen)
- **Technical practice, architecture decision, limitation, or risk** → document in `docs_src/docs/development/` as a Markdown file with the `Spec` prefix (e.g. `SpecBackupStrategy.md`), and add a row to `docs_src/docs/development/Specifications.md` (the sidebar is not updated per file)

### Documentation page rules

All documentation pages must follow the design guidelines in `docs_src/docs/development/Dev-Documentation.md`. Key rules:

- **User pages** start with a YAML frontmatter block (`version`), then `# Title`, then the Version shield (shields.io) and no other label
- **Development, Specification and Test pages** start with a YAML frontmatter block (`id`, `title`, `description`), then `# Title`, and have **no label** (no status, approval, implementation or version): approval and implementation are given for each requirement. Only `Dev-DocUpdates-<version>` shows its version
- **Feature pages are for end-users**: no code, no method names, no variable names, no source filenames
- **When updating or creating a feature page, provide translations for all languages: French (`i18n/fr/`) and Czech (`i18n/cs/`)**
- At each release, set the `Version` badge and the `version` field of **all** user pages (English, French, Czech) to the release version, changed or not
- Development and Specification pages are **English only** — do not create FR/CS translations for them
- Published site: https://stephanecouturier.github.io/Katalog/
