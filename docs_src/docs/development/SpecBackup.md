# BACKUP

![Status](https://img.shields.io/badge/Status-Draft-orange) ![Implementation](https://img.shields.io/badge/Implementation-complete-green)

## Context

Backup copies the files of a **source** Catalog device onto a **target** Catalog
device, so the files survive loss of the source. It is driven by a reusable
**mapping** (source → target) that the user runs repeatedly. Each run is
**incremental**: only what is new or changed since the previous run is
transferred. An **Archive** variant *moves* files (copy, then remove from the
source) to free space on the source.

This spec is the single source of truth for what Backup does and — as important —
what it must **not** do. It applies to both K2 (`qt_widgets`) and K3
(`qt_quick`), which share the same `core/` logic.

> **Reading the requirement IDs.** Each requirement has a permanent ID.
> IDs are never renumbered or reused; a retired requirement is marked
> `[Removed]`, not deleted. Status is one of
> `[Implemented] / [Planned] / [Backlog] / [Removed]`.

---

## Scope at a glance

**In scope:** defining a mapping, previewing a run, replicating the source
directory tree (empty directories included or excluded per mapping option),
incrementally copying new/changed files, handling name-and-size duplicates,
handling conflicts, archiving (move), reporting results, recording last-run
metadata, and (K3 only) running the currently listed links one after another
from a single control; and (K3 only, issue #835, target 3.1) the **Results Backup**
link type, created from search results by *Copy files* (`SRS-F12`), which copies
the listed files to a chosen folder keeping their full source path
(`BKP-O6`, `BKP-F32`–`BKP-F37`, `BKP-C18`–`BKP-C20`).

**Out of scope (non-goals):** anything that removes or alters existing target
content. Backup only ever *adds* to the target. See `BKP-C1` / `BKP-C2` —
these are the boundaries, and any change that touches them requires explicit
approval and a spec update first.

---

## Operational requirements — *why / for whom*

Goals in real use, independent of how they are built.

| ID | Requirement | Status |
|----|-------------|--------|
| BKP-O1 | A user replicates a catalog's files onto another device so the files survive loss of the source. | [Implemented] |
| BKP-O2 | A user defines a reusable source→target mapping and runs it repeatedly; each run transfers only what is new or changed since the last run. | [Implemented] |
| BKP-O3 | A user archives a catalog — moving files off the source onto the target to free space on the source. | [Implemented] |
| BKP-O4 | A user previews exactly what a run will transfer before committing to it. | [Implemented] |
| BKP-O5 | A user who maintains several links runs them in one gesture and walks away: the links they can currently see are carried out one after another, without returning to start each one. | [Implemented] |
| BKP-O6 | A user who found files through a search copies them, wherever they are catalogued, to a folder of their choice, and can run the copy again later to finish it: each run copies what it can reach and reports what it could not. Issue #835, approved 2026-12-21 for 3.1. | [Planned] |

## Functional requirements — *what the system does*

Observable behaviour that can be triggered and watched.

| ID | Requirement | Status |
|----|-------------|--------|
| BKP-F1 | Source and target of a mapping are both Catalog-type devices; a run refuses to start otherwise. | [Implemented] |
| BKP-F2 | Before any file is copied, the source directory tree is replicated on the target. Catalog mode reads folders from the catalog index; Drive mode walks the connected source filesystem. Whether directories that are empty are replicated is governed by `BKP-F17`. | [Implemented] |
| BKP-F3 | Files present in the source but absent from the target are copied to the target, preserving their relative folder structure. | [Implemented] |
| BKP-F4 | With `strictCopy` on, the target folder structure mirrors the source exactly. With `strictCopy` off, a source file is skipped when a file of the same name **and** size already exists anywhere in the target (deduplication). | [Implemented] |
| BKP-F5 | For a file that exists in the target but differs: **Skip** leaves the target untouched; **RenameOldest** renames the older target file with a datetime stamp (`stem_YYYYMMDD-HHmmss.ext`) and copies the source **only** when the source is newer, otherwise skips to protect the newer target. | [Implemented] |
| BKP-F6 | An **Archive** mapping moves files (copy to target, then remove from the **source**) instead of copying. | [Implemented] |
| BKP-F7 | The run can optionally update both source and target catalogs before comparing. | [Implemented] |
| BKP-F8 | Before transfer, target free space is checked: the run is blocked when space is insufficient and warns when space is low. *(K3 run-time check added 2026-10-10, as K2: insufficient space refuses the run with `Backup`/`Archive` \| `Cancelled` \| ⚠ `Insufficient disk space - Required: %1, Available: %2, Missing: %3` on the summary line; with Run listed links the next link then runs; low space proceeds, the preview having warned.)* | [Implemented] |
| BKP-F9 | Progress and outcome (created / copied / skipped / errors) are reported via the standard status-bar message builder. | [Implemented] |
| BKP-F10 | On completion the mapping records the last-run date and the number of bytes transferred. | [Implemented] |
| BKP-F11 | A standalone "Replicate directories" action replicates the source directory tree onto the target without copying any file. | [Implemented] |
| BKP-F12 | A running backup can be paused and stopped. | [Implemented] |
| BKP-F13 | Additional conflict handling where the source always wins (overwrite) or the target is always renamed. | [Backlog] |
| BKP-F14 | When the run updates catalogs before comparing (BKP-F7), that catalog update reports progress through the standard status-bar message builder (UPDATE format) shown on the Backup page's status area. The Backup Preview page opens only once the preview report is ready; it is never shown while the update or preview is still computing. | [Implemented] |
| BKP-F15 | In the backup preview, the file-list table (Status, File Name, Path, Size) presents a resizable header: the user can adjust each column's width by dragging its header divider, consistent with the K3 search-results and explore tables. | [Implemented] |
| BKP-F16 | The backup preview computation (loading catalog file lists and comparing source vs target) runs in the background so the UI stays responsive, and reports progress through the standard status-bar message builder, consistent with catalog updates. The user can cancel a running preview. | [Implemented] |
| BKP-F18 | The K3 Backup page carries a **Run listed links** action that runs several links one after another without the user starting each one. Its scope is exactly what is on screen: the links currently listed under the page's active device filter and Backup/Archive type filter. Filtering **is** the selection mechanism — there is no separate selection UI, no checkboxes, no "select all". Of the listed links, only the **runnable** ones run: runnable means the link's source device and target device are both active, the same condition that enables the per-card Run button. Listed links that are not runnable are skipped, never started, and their number is reported to the user before the run begins (`BKP-F19`). Archive links are **not** excluded — they run alongside Backup links, which is why `BKP-F19` requires a confirmation. | [Implemented] |
| BKP-F19 | **Run listed links** never starts without a confirmation dialog stating what is about to happen. The dialog reports, each line shown only when its count is non-zero: the number of links that will run; the number of **archive** links with the total size that may move out of the source; the number of **backup** links with an approximate size to copy; and the number of listed links that will be skipped because a source or target is unavailable. The two size figures have **different quality and MUST be worded to say so**: the archive figure is the source size, a sound **upper bound** on what moves off the source, and it is the destructive one; the backup figure is source size minus target size, a **weak estimate** that MUST be presented as approximate, because the target only ever grows (`BKP-C1`/`BKP-C2`) and so may hold files the source never had — the difference can therefore be zero or negative while copying is still needed. The dialog MUST NOT present either figure as an exact volume: an exact volume is knowable only by running the per-link compare, which is Preview (`BKP-F16`). Confirming starts the run; cancelling leaves nothing started. | [Implemented] |
| BKP-F20 | Stopping during a **Run listed links** run cancels the **whole** run: the link currently transferring stops, and every link still waiting is abandoned rather than started. This is a deliberate divergence from `OPQ-F7` (which stops one job and keeps its queue): the pending links here are not shown anywhere, so continuing after a Stop would surprise the user. Pause and Resume (`BKP-F12`) act on the link currently running only and do not abandon the rest. | [Implemented] |
| BKP-F21 | Each link in a **Run listed links** run behaves exactly as if the user had pressed that link's own Run: `BKP-F7` (update catalogs before comparing, when the option is on) applies per link, `BKP-F10` records that link's last-run date and bytes, and progress is reported on that link's card as it is today. Running links in sequence introduces no behaviour that a single run does not already have, and changes nothing about how a single run reports. | [Implemented] |
| BKP-F17 | A mapping carries an **Include empty** option under a **Directories** field. A directory is **empty** when it contains no entry at all — no file **and** no subdirectory — hidden entries counted as entries. With the option **on**, empty directories are created on the target; with it **off**, they are not, while every non-empty directory still is (a directory whose only content is a subdirectory, or only a hidden file, is not empty and is created). The option governs both the pre-copy replication (`BKP-F2`) and the standalone Replicate directories action (`BKP-F11`). Default is **on**, and every existing mapping keeps **on**. Turning it off never removes an empty directory already present on the target (`BKP-C1`). | [Implemented] |
| BKP-F22 | The K3 Backup page's per-link menu carries a **Duplicate** action that creates a new link copying every setting of the original: type (Backup/Archive), source device, target device, `strictCopy`, conflict mode, source mode (Catalog/Drive) and Include empty (`BKP-F17`). The new link's name is the original name followed by `_` and a datetime stamp in the `YYYYMMDD-HHmmss` shape of `BKP-F5` — no literal word is added, so the generated name carries no translatable text. The duplicate starts with **no run history**: last-run date and last-run bytes (`BKP-F10`) are empty, as for a newly created link. The action creates the link and nothing else — it never starts a run, a preview or a replication, and never modifies the original. The link list refreshes with the new link present. Link names are not required to be unique; two duplicates made in the same second share a name, which is accepted, not an error. | [Planned] |
| BKP-F23 | A link is created from the Backup page's create-link form: the user names it (a helper composes the name as `source -> target` from the two chosen devices; the ASCII arrow is used because U+2192 is missing from common UI fonts and its fallback glyph enlarges the name field; names already saved with ` → ` are kept as they are), picks a source and a target catalog device, the type (Backup/Archive) and the options (`strictCopy`, conflict mode, source mode, Include empty). Creation is refused, with a message and no link created, when the name is empty, when either device is not chosen, or when source and target are the same device. | [Implemented] |
| BKP-F24 | An **Edit** action reopens an existing link's settings and saves the changes back to that same link, under the same validation as creation (`BKP-F23`). Shipped in K3 only — see the divergence note below. | [Implemented] |
| BKP-F25 | An **Invert** action swaps a link's source and target devices. When the link's name contains an arrow (` -> `, or ` → ` as written by earlier versions), the two halves of the name are swapped with it so the name keeps matching the direction; a name without an arrow is left unchanged. Inverting changes the mapping only and moves no file. | [Implemented] |
| BKP-F26 | The result of a preview (`BKP-F16`) can be exported to a CSV file written to the collection folder (the home folder in Hosted mode, which has none), and the path of the written file is reported to the user. In K3, *Export to CSV* in a link card's menu computes **that link's** preview, then exports it, without opening the Preview page. *(Amended 2026-10-10 by the maintainer: it exported the last preview, of any link.)* In K3, on success, the page the export was started from (the Backup Preview page, or the Backup page for the link card) shows a `Kirigami.InlineMessage`, `type: Positive`, `showCloseButton: true`, at the top of the page. Its text is the existing string `Exported to: %1` in every mode, where %1 is the written file's path, rendered as a clickable link that opens the file. This restores the clickable link of K2's export dialog, and is a deliberate exception to "transient success → passive notification" (`SRS-C4` gives the reasons). It adds no user-visible string; K2 and the CSV content are unchanged. *(Amended 2026-10-13 by the user, after a beta tester reported the export confirmation as unreadable: K3 showed a non-clickable path.)* | [Implemented] |
| BKP-F27 | A **Delete** action removes a link. Deleting removes the mapping only: it never touches any file on the source or the target device (`BKP-C1` / `BKP-C3`). In K3 the action is confirmed by a dialog naming the link before anything is removed — see the divergence note below. | [Implemented] |
| BKP-F28 | Every change to a link (create, edit, invert, duplicate, delete) is persisted to the collection's mapping file as well as to the database, so the link list survives closing and reopening the collection. | [Implemented] |
| BKP-F29 | After a run ends (completed or cancelled), the K3 Backup page's summary line offers a **Report** action. It opens the Backup Preview layer in report mode, titled `Report`. The same table (Status, File Name, Path, Size) lists one row per file of that run, in this order: copied (`Copied`), moved (`Moved`), renamed then copied (`Archived & Copied`), conflicts (`Conflict`), then errors (`Error`: the error text in File Name, with Path and Size empty). Conflict and error rows are styled like preview conflicts. The summary is the totals line built with the status-bar message builder: `Report \| Completed/Cancelled \| Copied: n (size) \| Archived & Copied: n \| Conflicts: n \| Errors: n`. Report mode shows no preview-only items (space check, Export to CSV, the computing indicator). Close, and so `Esc` (`KBS-F1` step 1), returns to Backup. The report is kept for the session until the next run starts, and is not persisted; after Run listed links it is the last link's report. This is parity with K2 `showBackupReport`; K2 shows the report automatically in place of the preview table, and K3 opens it on demand, which is a placement difference under `BKP-C6`, not a behaviour one. Approved 2026-10-10. | [Implemented] |
| BKP-F30 | In the K3 Backup page's link form (create, `BKP-F23`, and edit, `BKP-F24`), the path of the selected source catalog device is shown below the source picker and the path of the selected target catalog device below the target picker. Each path is read-only, uses a dimmed text style, elides when it does not fit the form width, and is hidden while no device is selected in that picker. It updates when the selection changes. It is the device's own path (`device_path`) as stored in the collection, shown as data with no translated text. K3 only — named as an exception under `BKP-C6`. Requested 2026-11-22 for 3.1. | [Implemented] |
| BKP-F31 | On the K3 Backup page, each link card's source catalog name shows the path of that catalog device in a tooltip when the pointer hovers it, and the target catalog name likewise shows the target's path. The tooltip text is the device's own path (`device_path`) as stored in the collection, shown as data with no translated text, using the standard tooltip style. No path line is added to the card. On touch screens, where there is no hover, no tooltip is shown; the paths remain visible in the link form (`BKP-F30`). K3 only — named as an exception under `BKP-C6`. Requested 2026-11-22 for 3.1. | [Planned] |
| BKP-F32 | **Results Backup link.** A link of type *Results Backup* (stored type value `ResultsCopy`, not translated, like `CollectionImport`; displayed label `Results Backup`, approved 2026-12-21 as `Results Copy` and renamed 2026-12-22, `BKP-F45`) has as source the search-results catalog created by *Copy files* (`SRS-F12`) and as target a catalog device whose path is the folder the user chose. Both ends are Catalog devices, so `BKP-F1` holds. Once created it is listed on the K3 Backup page and is previewed, run, paused, stopped, reported, run by **Run listed links** and deleted with the existing Backup page behaviour (`BKP-F12`, `BKP-F16`, `BKP-F18`–`BKP-F21`, `BKP-F27`, `BKP-F29`). On a Results Backup card's menu (the ⋮ button) only `Delete` is enabled; `Edit`, `Duplicate`, `Replicate folders`, `Invert (swap source and target)` and `Export to CSV` are shown greyed out and cannot be chosen (decided 2026-12-21; creating or editing a Results Backup from the link form is `BKP-F41`). A Results Backup is always read in **Catalog** mode: Drive mode (`BKP-F2`) walks one source folder on disk, and a Results Backup source has none — its files span several devices and its path is the placeholder `EXPORT` (decided 2026-12-21). A Results Backup run copies; it never moves or removes anything from any source (`BKP-F6` does not apply). Issue #835, approved 2026-12-21. | [Planned] |
| BKP-F33 | **Full hierarchy.** A Results Backup run copies each listed file to `<target folder>/<source folder>/<file name>`, where `<source folder>` is the file's full source folder path transformed by one rule: leading slash(es) removed, and a Windows drive `X:` becomes the folder `X`. Examples: `/media/USB/Photos/2024/a.jpg` to `/media/Backup` gives `/media/Backup/media/USB/Photos/2024/a.jpg`; `C:/Users/user/Photos/2024/a.jpg` to `D:/Backup` gives `D:/Backup/C/Users/user/Photos/2024/a.jpg`; `//server/share/x/a.jpg` gives `<target folder>/server/share/x/a.jpg`. The same rule governs the comparison (`BKP-F4`) and the copy (`BKP-F3`); the copy creates each file's target folder, so a Results Backup run does no separate directory replication (`BKP-F2` does not apply; Include empty is off, `BKP-F42`). Backup and Archive links keep their current path behaviour (relative to the source device root), unchanged. Approved 2026-12-21. | [Planned] |
| BKP-F34 | **Resume is run again.** A Results Backup run compares with `strictCopy` on (`BKP-F4`) after refreshing the **target** catalog: each file is compared only with the file at its own full-hierarchy path (`BKP-F33`), so files already copied by an earlier, stopped or partial run are skipped (same size), and two different files that share a name and size in different folders are both copied. A file at its path with a different size is a conflict. *(Changed from `strictCopy` off by the user 2026-12-21.)* A file that exists in the target but differs follows the link's conflict mode (`BKP-F5`) unchanged. Nothing in the target is overwritten (`BKP-C1`). Approved 2026-12-21. | [Planned] |
| BKP-F35 | **Copy all it can.** A Results Backup source spans several devices, so the link-level "source device active" condition (the per-card Run button enabling, the run refusal for an unavailable source, and the source half of "runnable" in `BKP-F18`/`BKP-F19`) does not apply to its source. Availability is decided **per file**, on disk: a file whose source folder does not exist (device not connected, folder moved) or whose file no longer exists is skipped and the rest are copied. A results catalog does not reliably record each file's device, so the device's active state is not used. The run's report (`BKP-F29`) lists every file that could not be copied. The target availability check, and `BKP-F8`, stay as for any link. Approved 2026-12-21. | [Planned] |
| BKP-F36 | `BKP-F7` (update catalogs before comparing) MUST NOT rescan the source catalog of a Results Backup link: its device path is the placeholder `EXPORT`, not a folder. Only the target catalog is refreshed. Approved 2026-12-21. | [Planned] |
| BKP-F37 | The target catalog of a Results Backup is an **actual catalog**: an ordinary, visible Catalog device (not hidden) whose root path is the folder the user chose. Like any catalog it holds that folder's files once refreshed (`BKP-F34`), so the copied files can be searched and explored. It is created under its own virtual parent device, separate from the *Search Results* device that holds the source catalog; the parent device's displayed name is the translated string `Results Backup` (approved by the user 2026-12-21), found or created by its remembered device ID, like *Search Results* (`SRS-F14`). It is named `Results_backup_<datetime>`, datetime in the `yyyyMMdd-HHmmss` shape already used by *Export to Catalog*; `Results_backup_` is a fixed literal, not translated (`BKP-F22` convention). The link is named with the existing `source -> target` pattern (`BKP-F23`). Decided 2026-12-21. The link, its source catalog and its target catalog stay in the collection until the user deletes them; deleting the link removes no file (`BKP-F27`). Approved 2026-12-21. | [Planned] |
| BKP-F38 | **Flat copy option** for Results Backup links: every file copied directly into the target folder, without its source folders. Once it exists it becomes the default. An incoming file whose name is already taken in the target, including by another file of the same run, is kept by renaming the **incoming** copy `name_YYYYMMDD-HHmmss.ext` from the **source** file's modification date, with `_2`, `_3`, ... on further collision, and is reported as a renamed copy. Nothing in the target is renamed or overwritten (`BKP-C1`). Today a same-run name clash is reported as Conflict and not copied (`core/backupjobstoppable.cpp`), which is why this is not part of v1. | [Backlog] |
| BKP-F42 | **Results Backup link options.** A Results Backup link is created with: conflict mode **Skip** (`BKP-F5`; *RenameOldest* would rename files already in the chosen folder, which may be the user's own); **Include empty** off (`BKP-F17`; the results catalog lists only folders holding result files, so the option has no effect); `strictCopy` **on** (`BKP-F34`; changed by the user 2026-12-21); and **update before compare always on, for the target only** (`BKP-F7`, `BKP-F36`), since resume depends on it. Decided 2026-12-21. | [Planned] |
| BKP-F43 | **Results Backup starts at once.** Right after *Copy files* creates a Results Backup (`SRS-F12`), the Backup page opens and the link's run starts, with no confirmation dialog, exactly as the card's Run (`BKP-F34`–`BKP-F36`, `BKP-F42`). If the target lacks space, the run is refused as any run (`BKP-F8`): nothing is copied and the link, with its two catalogs, **is kept**, so the user can free space and run it again. Decided 2026-12-21. | [Planned] |
| BKP-F44 | **Deleting a device deletes its links.** When a device is deleted (K2 or K3), every link whose source or target is that device is deleted with it; for a catalog, also the links on its virtual assignment rows, which are deleted with it. Before this, the link stayed in `device_mapping`, hidden only because the link list joins both devices, and came back attached to the next device created, since a new device ID is the highest ID + 1. Links already orphaned in existing collections stay hidden, and are not cleaned up. Memory mode saves the mapping file. Done in `Device::deleteDevice()` (`core/` change approved by the user 2026-12-22). No schema change. **Warning:** when the device has links, the K3 delete confirmation adds the line `%1 Backup link(s) using this device will also be deleted.` (approved 2026-12-22; *Backup* capitalised as the page name), counting the links listed on the Backup page. | [Implemented] |
| BKP-F45 | **Link type names.** The page keeps the name *Backup*; a link type is never called *Backup* or *Archive* on its own. In K3 the three types are labelled **Catalog Backup** (stored `Backup`), **Catalog Archive** (stored `Archive`) and **Results Backup** (stored `ResultsCopy`), in title case, like other option values. They appear in the Backup page type filter, on each card, in the link form type combo, and as the status bar operation name of a run (`CATALOG BACKUP`, `CATALOG ARCHIVE`, `RESULTS BACKUP`, `SpecProgressReport.md`). The virtual device holding Results Backup target catalogs is named *Results Backup*, and those catalogs `Results_backup_<datetime>`. Stored values are unchanged: no schema change, no effect on existing collections. A holder device already created as *Results Copy* keeps its name (found by ID, `SRS-F14`). The page title, the drawer entry and *Backup Preview* are unchanged. Decided by the user 2026-12-22. K2 is not changed (`SpecK2Divergence.md`). | [Implemented] |
| BKP-F41 | Creating a Results Backup from the link form (`BKP-F23`), and editing a Results Backup (`BKP-F24`), including changing its type or source; duplicating, inverting, replicating folders and exporting a Results Backup link to CSV. Until then those card actions are greyed out (`BKP-F32`). | [Backlog] |
| BKP-F39 | Automatic deletion of a temporary Results Backup (link, source catalog and target catalog, never any copied file) once its copy is done. | [Backlog] |
| BKP-F40 | Results Backup structure relative to each file's device root instead of the full source path — only if ever requested. | [Backlog] |
| BKP-F46 | **Results Archive.** A fourth link type, the move counterpart of *Results Backup*: the files found by a search are moved to a chosen folder (with their full hierarchy, `BKP-F33`), removed from their source as a *Catalog Archive* does (`BKP-F6`). Label *Results Archive* (title case, `BKP-F45`). Requirements (trigger from Search results, source catalog handling, conflict and safety rules, string approvals) to be defined before implementation. Requested by the user 2026-12-22, likely for 3.1. | [Backlog] |

> **Open questions for the Results Backup (#835), not decided.** These are recorded so
> nothing is built on an assumption; each needs the user's ruling before code that
> depends on it.
> 1. ~~**Folders-only results**~~ — *decided 2026-12-21: Copy files is greyed out in
>    folders-only results (`SRS-F12`).* Still open separately: the trash/delete batch
>    actions are offered in folders-only mode without a requirement covering them.
> 2. ~~**Target catalog**~~ — *decided 2026-12-21 (`BKP-F37`): an actual catalog of
>    the chosen folder, named `Results_backup_<datetime>`, under its own virtual parent
>    device `Results Backup` (string approved 2026-12-21), remembered by ID, not by
>    name (`SRS-F14`).*
> 3. ~~**Default options**~~ — *decided 2026-12-21 (`BKP-F42`).*
> 4. ~~**Source mode**~~ — *decided 2026-12-21: always Catalog mode (`BKP-F32`).*
> 5. ~~**Link form**~~ — *decided 2026-12-21: no create/edit for now, Backlog
>    `BKP-F41`; on the card menu only Delete is enabled (`BKP-F32`).*
> 6. ~~**Confirmation**~~ — *decided 2026-12-21: no dialog; the run starts at once (`BKP-F43`).*
> 7. ~~**After creation**~~ — *decided 2026-12-21: no dialog; the run starts at once (`BKP-F43`).*
> 8. **Compatibility — checked by code reading 2026-12-21.** The Type filter gains
>    `Results Backup` (approved). K2's Backup tab and released K3 3.0 list a
>    `ResultsCopy` link under "All" and treat it as a Backup, but **cannot run it**:
>    the source path `EXPORT` is not a folder, so the source device is inactive
>    (`Device::updateActiveState`, `QDir("EXPORT").exists()`), and both refuse Run and
>    Replicate folders for an unavailable source (K2 `mainwindow_tab_backup.cpp:244`,
>    `:591`; K3 `AppManager` "Source not available"). Preview stays possible (read-only,
>    device-root rule, harmless). Residual risks, accepted unless the user decides
>    otherwise: K2's Edit can change the link's type or devices; the type shows as
>    its stored value there; a folder literally named `EXPORT` in the app's working
>    folder would make the source look active.
> 9. ~~**Memory mode**~~ — *K3 Export to Catalog did not persist the catalog in
>    Memory mode (K2 does). Fixed 2026-12-21 (`SRS-F15`) with existing `core/`
>    methods; no `core/` change.*
> 10. ~~**Report wording**~~ — *decided 2026-12-21: each file not copied under
>    `BKP-F35` is an `Error` row of the report (`BKP-F29`), the reason in File Name,
>    reusing `Folder not found.` or `File not found:`, followed by the file's path,
>    counted in `Errors: %1`. No new string (`BKP-C20`).*

> **Open divergences recorded against `BKP-C6`, awaiting a ruling.** `BKP-F23`–`BKP-F28`
> document link management as it ships today, and writing them down exposes two
> places where K2 and K3 are **not** identical, which `BKP-C6` requires them to be.
> Neither is resolved here and neither is authorised by the `BKP-C6` exception:
> (a) **Edit** (`BKP-F24`) exists in K3 only — K2 offers no edit or rename path,
> only create; (b) **Delete** (`BKP-F27`) is confirmed by a dialog in K3 but is
> carried out on a single menu click in K2, with no confirmation. (b) is reported
> as a defect, not as an authorised difference: no requirement permits an
> unconfirmed destructive action. A third, lesser difference is placement only and
> is not a behaviour divergence: K2 exposes preview CSV export (`BKP-F26`) as a
> button on the preview area while K3 exposes it in the link menu, and K2 keeps Run
> and Preview in the link menu while K3 puts them on the link card. The user rules
> on (a) and (b); until then these rows describe reality and authorise nothing new.

> **Note on emptiness in Catalog mode (`BKP-F17`).** Catalog mode evaluates
> emptiness against the **catalog index**, which is authoritative for what the
> catalog knows. A folder whose only content is a hidden file therefore counts as
> empty when the source catalog was scanned with hidden entries excluded, whereas
> Drive mode walks the real filesystem and sees it as non-empty. This divergence
> is accepted and documented; it is not to be worked around in the replicator.

## Constructional requirements — *how it is built / limits / MUST-NOTs*

Boundaries and implementation constraints, not user-visible behaviour.

| ID | Requirement | Status |
|----|-------------|--------|
| BKP-C1 | Backup is **add-only / incremental**. It MUST NOT delete or modify any existing file or folder on the **target**. | [Implemented] |
| BKP-C2 | It MUST NOT mirror source deletions onto the target — a folder or file removed from the source is left in place on the target. | [Implemented] |
| BKP-C3 | Archive removes files from the **source** only (its purpose); it MUST NOT remove anything from the target. `BKP-C1` still holds for the target. | [Implemented] |
| BKP-C4 | Filesystem and database logic (directory replication, file copy/move, comparison) live in `core/` (`DirectoryReplicator`, `BackupJobStoppable`). The UI layer only orchestrates and reports. | [Implemented] |
| BKP-C5 | Works in Memory and File/Hosted database modes. In Memory mode, file lists and folder lists are loaded into their tables before comparison and replication. | [Implemented] |
| BKP-C6 | K2 and K3 have identical backup behaviour; both call the same `core/` code. User-visible strings are byte-identical in both: the `BKP-F17` control uses the field label `Directories` (an existing K2 string, reused — no new translation slot) and the checkbox text `Include empty` (one new string). **Exception, and only where a requirement names it explicitly:** `BKP-F18`–`BKP-F21`, `BKP-F22`, `BKP-F30`, `BKP-F31` and `BKP-F32`–`BKP-F37` (the Results Backup, #835, added 2026-12-21) are K3-only (`BKP-F30`, a display-only path under the form's device pickers, and `BKP-F31`, the same path as a tooltip on the link card's catalog names, added 2026-11-22 by the user) and have no K2 counterpart. What a single backup *run* does stays identical between the two — the divergence is confined to K3 offering to start several runs in sequence. `BKP-F26`: on a successful preview CSV export, K3 shows `Exported to: %1` with a clickable path, while K2 shows `Results exported to the collection folder:`, because the K2 text is wrong in Hosted mode (the file goes to the home folder); the CSV content and where it is written stay identical. *(Exception added 2026-10-13 by the user, option A.)* No other divergence is authorised by this exception. **Since 2026-12-22 K2 support has stopped**: K3 strings may differ from K2 (first case: `BKP-F45`); each divergence is logged in `SpecK2Divergence.md`. | [Implemented] |
| BKP-C7 | The UI layer contains no raw SQL for backup. | [Implemented] |
| BKP-C8 | The preview/compare computation MUST keep the UI responsive and cancellable while it runs — yielding cooperatively on the main thread (periodic processEvents + a stop flag), consistent with how catalog update and search run — and MUST NOT block the UI thread with a single synchronous call. The compare/orchestration logic lives in `core/` (per BKP-C4); the UI layer only triggers it and displays progress and result. | [Implemented] |
| BKP-C10 | `BKP-F18`–`BKP-F21` are built as the **minimum** change and add no core code and no new queue infrastructure. `AppManager` holds a pending list of mapping ids (`m_pendingBackupMappings`) filled by a `Q_INVOKABLE` that receives the already-eligible ids from QML; `onBackupFinishedInternal` pops the next id and starts it through `QTimer::singleShot(0, ...)` so the finished thread's `deleteLater` settles first — the same deferred-restart pattern the post-backup catalog re-scan already uses. The next link MUST be started via `runBackup()`, **not** `executeBackupJob()`, so that each link still gets its catalogs updated when `BKP-F7` is on. `m_runningBackupMappingId` is exposed as a notifying `Q_PROPERTY` and the Backup page binds its local running-id to it instead of assigning it in the card's click handler. `stopBackup()` clears the pending list (`BKP-F20`). The card's own progress reporting MUST NOT otherwise change. K2 is not touched (`BKP-C6`). | [Implemented] |
| BKP-C11 | This sequencer is **not** the operation queue of `SpecOperationQueue.md` and MUST NOT be merged into it. `OPQ-C1` forbids a second, parallel mechanism *for the create/update queue*; that prohibition does not reach here, and `OPQ-C3`/`OPQ-C4` (main-thread execution, one operation at a time) do not either, because a backup run executes on its own `QThread` and is not one of the three operations those rules govern. Two boundaries still hold: (a) the per-link catalog update of `BKP-F7` **is** a device update and MUST continue to go through the existing guarded path, so it obeys `OPQ-C4` and never starts a second device operation concurrently; (b) backup progress stays on the Backup page and MUST NOT be moved into the activity panel — `SpecOperationQueue.md`'s note on the reach of `OPQ-C16` already places backup outside that rule. | [Implemented] |
| BKP-C12 | `BKP-F18`/`BKP-F19` spend **six** new translation slots and no more — the six strings listed under *User-visible text* below. Every other word in the feature comes from strings that already exist. Any seventh string requires its own per-string approval before it is written. | [Implemented] |
| BKP-C9 | The `BKP-F17` flag is persisted per mapping in `device_mapping` and passed from `BackupMappingManager` to `DirectoryReplicator`; the UI only sets and reads it, and the emptiness test lives in `core/` (per `BKP-C4`). The column default is "on", so existing rows keep the previous behaviour without data migration. Being a 2.13-cycle column that has never shipped, it is added through the existing unconditional column guard rather than a new migration step. | [Implemented] |
| BKP-C13 | `BKP-F22` adds **no core code**: the UI adapter reads the link with `BackupMappingManager::getMappingById()` and creates the copy with the existing `createMapping()`, then persists with `saveMappingTableToFile()` and signals the list to refresh — the same sequence link creation already uses. No new SQL enters the UI layer (`BKP-C7`). The datetime stamp is composed in the adapter. | [Planned] |
| BKP-C14 | `BKP-F22` spends **one** new translation slot: the menu label `Duplicate`. The generated link name contains no translated text by construction (`BKP-F22`), and the duplicate needs no dialog. Any second string requires its own per-string approval before it is written. | [Planned] |
| BKP-C15 | `BKP-F29` adds no core code, no settings key and no new QML file. `AppManager` keeps the last run's rows (from the existing `BackupReport`) and the totals line in memory. The report reuses `PageBackupPreviewForm.qml`. Strings, all K2 verbatim: `Report`, `Copied`, `Moved`, `Archived` (composed `Archived` + " & " + `Copied`, as K2), `Conflicts`, `Errors`. Existing K3 strings reused: `Conflict`, `Error`, `Status`, `File Name`, `Path`, `Size`, `Completed`, `Cancelled`. Any other string needs its own approval. | [Implemented] |
| BKP-C16 | `BKP-F30` adds no core code, no settings key, no new QML file and no translation slot. The path is read through the existing `AppManager::getDeviceDetails()` `path` key. Display only: the path cannot be edited from the form and is never used to change the link. | [Implemented] |
| BKP-C17 | `BKP-F31` adds no core code, no settings key, no new QML file and no translation slot. The path is the `sourcePath` / `targetPath` value the link list already provides to each card. It adds no tap or long-press behaviour to the card. Display only: the tooltip never changes the link. | [Planned] |
| BKP-C18 | The Results Backup (`BKP-F32`) adds **no schema change**: no new table, no new column, no migration. `ResultsCopy` is a new value of the existing TEXT column `device_mapping.mapping_type` (precedent: `CollectionImport`). The source catalog is built by the existing *Export to Catalog* mechanism (`SRS-C7`); preview, run, pause, stop and report reuse the existing Backup code (`BKP-C4`). `BKP-C1` and `BKP-C2` hold unchanged. Approved 2026-12-21. | [Planned] |
| BKP-C19 | The `BKP-F33` path rule is **one** shared function in `core/` (`fullHierarchyFolder()`, `backupjob.h`), called by the comparison (`CatalogDifferenceEngine::compareForBackup`, `fullHierarchy` argument: per-file path match when `strictCopy` is on, the `BKP-F4` deduplication when off) and the copy job (`BackupJobStoppable::setFullHierarchy`), so the two always agree; the rule MUST NOT be duplicated. `DirectoryReplicator` is not involved (`BKP-F33`). Backup and Archive links MUST keep their current device-root behaviour (both switches default off). `core/` change approved by the user 2026-12-21. | [Implemented] |
| BKP-C20 | The per-file availability of `BKP-F35` is decided in `core/` by the copy job, which lists each missing file in `BackupReport::unavailable` with a reason (folder not found / file not found); the UI layer turns the reason into the reused strings `Folder not found.` and `File not found:` (`BKP-C4`, `BKP-C7`). The target-only refresh of `BKP-F36` is orchestration in `AppManager`. `core/` change approved by the user 2026-12-21. | [Implemented] |

---

## User-visible text

Applies to `BKP-F18` / `BKP-F19` (K3 only), recorded under `BKP-C12`.

Approved new strings — these six and no others:

| String | Use |
|--------|-----|
| `Run listed links` | the page action, and the title of its confirmation dialog |
| `Continue` | the confirming button of the dialog; starts the run |
| `%1 link(s) will run, one after another.` | how many listed links are runnable |
| `%1 archive link(s) - up to %2 moved out of the source.` | archive volume — an upper bound, and the destructive figure |
| `%1 backup link(s) - roughly %2 to copy.` | backup volume — an estimate, worded as approximate per `BKP-F19` |
| `%1 listed link(s) will be skipped: source or target not available.` | listed links that are not runnable |

Reused, already present in the catalogues — no new slot:

| String | Where it already exists |
|--------|-------------------------|
| `link(s)` | the Backup page totals row |
| `source` | the Backup page totals row |
| `files` | the Backup page card, and the Devices page |
| `Cancel` | the running-backup control, and every K3 dialog |

> **Note on the reuse claim.** The four sentence strings above are self-contained;
> they *contain* the words "link(s)" and "source" rather than composing them from
> the existing entries. The reuse is of vocabulary — keeping the wording familiar —
> not of translation slots. The slot count that matters is the six new strings.

> **Note on wording.** No line gives the user an order and none uses "Please",
> per the project's copy rule: each line states what will happen, not what the
> user must do.

### Results Backup (#835)

The entry point string `Copy files` and the reused picker title `Select a folder`
are recorded in `SpecSearchResults.md` (`SRS-C7`). The name of the target catalogs'
virtual parent device and the displayed label of the type share **one** new string,
`Results Backup` (approved 2026-12-21, `BKP-F32`, `BKP-F37`). Strings reused by the
Results Backup run are those already listed under `BKP-C15`. Every other new string —
including any report wording for skipped files — needs its own per-string approval before it is written.

---

## Manual test charter

For each row: set up the stated condition, run the operation, confirm the result.

- **BKP-F2 / BKP-F17 (on)** — Give the source an empty folder, with **Include empty** on. Run the backup. The empty folder exists on the target.
- **BKP-F17 (off)** — Same source, **Include empty** off. Run. The empty folder is not created; folders holding copied files still are. A folder whose only content is a subdirectory, and a folder whose only content is a hidden file, are both created.
- **BKP-F17 / BKP-C1** — Run once with **Include empty** on, then re-run with it off. The empty folder created by the first run is still present on the target.
- **BKP-F11 / BKP-F17** — Run the standalone Replicate directories action with the option off, then on. It honours the mapping's setting in the same way as a full run.
- **BKP-C1 / BKP-C2** — Put a file and a folder on the target that are **not** in the source. Run the backup. Both are still present on the target afterwards, unchanged.
- **BKP-F3** — Add a new file to the source. Run. Only that file is copied; unchanged files are not re-copied.
- **BKP-F4 (dedup)** — With `strictCopy` off, place a same-name-and-size copy of a source file in a different target folder. Run. The source file is reported skipped.
- **BKP-F5** — Modify a target file so it differs, with the source newer. In RenameOldest, the old target file is renamed with a datetime stamp and the source is copied; in Skip, the target is untouched.
- **BKP-F6** — Run an Archive mapping. Files appear on the target and are removed from the source; the target keeps everything it already had.
- **BKP-F8** — Point at a target with insufficient free space. The run is blocked with a message.
- **BKP-F14** — Enable "Update catalogs" and request a Preview. The pre-preview catalog update shows a standard `UPDATE | In Progress | ...` builder message on the Backup page; the Backup Preview page appears only when the report is ready, never as an empty page with a progress indicator.
- **BKP-F15** — Open a backup preview with files listed. Drag a column-header divider; that column resizes to the dragged width.
- **BKP-F16** — With a large source and target catalog, trigger a Preview. The UI stays responsive while the compare runs and a `... | In Progress | ...` builder message is shown; the preview can be cancelled; the Preview page opens when the compare completes.
- **BKP-C8** — Trigger a preview on a large catalog; the UI stays responsive (repaints, Stop works) during the compare and does not freeze.
- **BKP-F18 (scope = what is on screen)** — Set the device filter and the Backup/Archive type filter so that only some links are listed. Press **Run listed links**. Exactly the listed links are considered; a link scrolled out of view but still matching the filters is included, and a link excluded by the filters is not touched. Change the type filter to Backup only and repeat: no archive link runs.
- **BKP-F18 (runnable only)** — Among the listed links, make one link's source or target device inactive. Press **Run listed links**. That link is never started, and the dialog reported it as skipped. Confirm the count matches the number of listed links whose own Run button is disabled for that reason.
- **BKP-F19 (dialog content)** — With a mix of backup links, archive links and one unavailable link listed, press **Run listed links**. All four lines appear with correct counts. Filter to backup links only and repeat: the archive line and the skipped line are absent, not shown as zero.
- **BKP-F19 (honest figures)** — Read the archive line and the backup line. The archive line reads as an upper bound; the backup line reads as approximate. Then arrange a backup link whose target is larger than its source (add a file to the target that the source never had) and re-open the dialog: the wording still makes sense and the run still copies what is missing.
- **BKP-F19 (cancel)** — Open the dialog and press `Cancel`. No link starts, no card shows progress, and no mapping records a new last-run date.
- **BKP-F20** — Start a run over three links. During the second link, press the run control's Stop. The second link stops and the third **never starts**. Confirm the page returns to idle and the Run button is enabled again.
- **BKP-F20 (pause)** — Start a run over three links, pause during the first, then resume. Only the first link is paused; the run continues to the remaining links afterwards.
- **BKP-F21 (parity with a single run)** — With "Update catalogs" on, run three links from the button. Each link updates its catalogs before comparing, reports on its own card exactly as a single run does, and records its own last-run date and bytes afterwards.
- **BKP-C10** — During a multi-link run, confirm the highlighted running card follows the link actually running, and that no card is left marked as running after the run ends or is stopped.
- **BKP-C11** — Start a multi-link run with "Update catalogs" on, and while it is going try to start a device update or a catalog creation. The existing one-operation-at-a-time refusal still applies; two device operations never run at once. Confirm backup progress appears on the Backup page card, not in the activity panel.
- **BKP-F22** — Duplicate a link that has been run at least once. A new link appears named `<original>_YYYYMMDD-HHmmss`; open it and confirm every field matches the original, including Include empty and the conflict mode. Its last-run date and last-run size are empty. The original is unchanged and still shows its own run history.
- **BKP-F22 (no side-effect)** — Duplicate an Archive link. No run, preview or replication starts; nothing is copied or moved on either device.
- **BKP-F22 (persistence)** — Duplicate a link, close and reopen the collection. The duplicate is still there with all its settings.
- **BKP-F23** — Try to save a new link with an empty name, then with no target, then with the same device as source and target. Each is refused with a message and no link is created. Correct it and save: the link appears in the list. Use the name helper: it proposes `<source> -> <target>`.
- **BKP-F25** — Invert a link whose name holds an arrow. Source and target are swapped and the two halves of the name swap with them. Invert a link whose name has no arrow: the devices swap and the name is left as it was.
- **BKP-F25** — Invert a link named with ` → ` (older link): the halves swap and ` → ` is kept.
- **BKP-F26** — Run a preview, then export it from the Preview page. A CSV file is written to the collection folder (next to the `.db` in File mode, the home folder in Hosted mode). A positive inline message with a close button appears at the top of the Preview page, reading `Exported to: ` followed by the path. Click the path: the file opens. Repeat with *Export to CSV* in a link card's menu: the same message appears at the top of the Backup page, and the Preview page does not open. The CSV content is the same as before the change.
- **BKP-F44** — Create a link, then delete its target catalog on the Devices page: the confirmation says `1 Backup link(s) using this device will also be deleted.` (no such line for a device without links); the link is gone from the Backup page, and stays gone after creating a new catalog and after reopening the collection (Memory mode included).
- **BKP-F45** — Open the Backup page: the Type filter lists *Catalog Backup*, *Catalog Archive* and *Results Backup*; each card shows its type with one of these labels; the link form Type combo shows *Catalog Backup* and *Catalog Archive*. The page title is still *Backup*. Run *Copy files*: the new catalog is named `Results_backup_<datetime>` under a *Results Backup* device. Pick a target folder with too little free space: the status bar starts with `RESULTS BACKUP`.
- **BKP-F27** — Delete a link. The link disappears from the list and no file on the source or target device is removed.
- **BKP-F28** — Create, invert and delete links, then close and reopen the collection. The list matches what was left behind.
- **BKP-F29** — Run a link that copies files and hits one conflict. The summary line shows **Report**. Open it: the title is `Report`, the rows are in the order copied, then archived and copied, then conflicts, then errors, the conflict row is styled as a conflict, the totals line matches the summary, and there is no space check or Export to CSV. `Esc` returns to Backup. Open it again: same content. Start another run: the old report is gone.
- **BKP-F29 (cancel/error)** — Cancel a run partway: the totals line reads `Cancelled`. Force a copy error: an `Error` row shows the error text in File Name, with Path and Size empty.
- **BKP-C15** — Restart the app after a run: no report is offered and no new settings key is written.
- **BKP-F30** — Open Add Link. With no catalog picked, no path is shown under either picker. Pick a source, then a target: each shows that catalog's path, dimmed, below its picker. Change the source: the path follows. Pick a catalog with a very long path and narrow the window: the path elides and the form does not widen. Open Edit on an existing link: both paths show at once. In K2's Backup tab, nothing changes.
- **BKP-F31** — On the Backup page, hover a link card's source catalog name: a tooltip shows the source catalog's path. Hover the target name: the target's path. Move the pointer away: the tooltip closes. Narrow the window until the card stacks: the tooltips still work. Compare with Edit Link: the same paths are shown (`BKP-F30`). Tapping or clicking the card behaves as before. In K2's Backup tab, nothing changes.
- **BKP-F32** — From Search results, run *Copy files* and pick a folder. A *Results Backup* link appears on the Backup page with the search-results catalog as source and a catalog of the chosen folder as target. Preview, run, pause and stop it: each behaves as for a Backup link. Nothing is removed from any source device. Open the card's ⋮ menu: only `Delete` is active; `Edit`, `Duplicate`, `Replicate folders`, `Invert (swap source and target)` and `Export to CSV` are greyed out. No Drive-mode option is offered and the run reads the source catalog (Catalog mode).
- **BKP-F33** — Search for files on a Linux catalog (`/media/USB/Photos/2024/a.jpg`) and on a Windows catalog (`C:/Users/user/Photos/2024/a.jpg`), copy to `/media/Backup` (or `D:/Backup`). The copies are at `.../media/USB/Photos/2024/a.jpg` and `.../C/Users/user/Photos/2024/a.jpg`. Run an ordinary Backup link afterwards: its paths are still relative to the source device root.
- **BKP-F34** — Stop a Results Backup run halfway, then run it again. Files already copied are reported skipped, the rest are copied, and no target file is overwritten. Change one target copy so it differs: the conflict mode applies as in `BKP-F5`.
- **BKP-F35** — Build a Results Backup from results on two devices, make one inactive and delete one listed file from disk. The Run button is enabled; the run copies the files of the active device and the report lists the inactive device's files and the missing file as not copied. Make the target inactive: the run is refused as for any link.
- **BKP-F36** — With "Update catalogs" on, run a Results Backup. Only the target catalog is updated; the source catalog is unchanged and no scan of `EXPORT` is attempted.
- **BKP-F37** — After a Results Backup run, the target catalog appears among catalogs like any other. Delete the link: no file is removed and the two catalogs remain until deleted by the user. Before any run, the target catalog is named `Results_backup_<datetime>` and sits under its own virtual device, not under *Search Results*; its path is the chosen folder. After the run, search for a copied file: it is found in the target catalog.
- **BKP-F42** — Create a Results Backup and look at the link's settings: conflict mode Skip, Include empty off, strictCopy on. Put a different file with a listed file's name at its target path, then run: the existing file is untouched and reported as a conflict. Turn the catalog-update option off if the page offers it: the target is still refreshed before the compare. Put two different files with the same name and size in two searched folders: both are copied, each under its own path.
- **BKP-F43** — Run *Copy files* and choose a folder: the Backup page opens and the run starts with no dialog. Repeat with a target lacking space: the run is refused with the insufficient-space message, nothing is copied, and the link and both catalogs remain; free space and press Run: the copy proceeds.
- **BKP-C18** — Create a Results Backup in an existing 3.0 collection: the schema version is unchanged and no migration runs.
- **BKP-C19** — Review: the path rule exists once in `core/` and the three callers use it; Backup and Archive results are unchanged on the test set of `BKP-F3`.
