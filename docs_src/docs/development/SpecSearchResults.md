---
id: SpecSearchResults
title: Search Results
description: Requirements for the K3 Search results page — its columns in file mode and in folders-only mode, its context menu, its CSV export and its Copy files batch action
version: "2.13"
---

# SEARCH RESULTS

![Status](https://img.shields.io/badge/Status-Approved-brightgreen) ![Version](https://img.shields.io/badge/Version-2.13-blue) ![Implementation](https://img.shields.io/badge/Implementation-planned-lightgrey)

## Context

A search can return files or, with *Folder criteria* and *only list folders in
results* both ticked, one row per distinct folder. In that folders-only mode the
core search model fills each row with an empty file name, a zero size and an
empty date (`core/search.cpp:514-570`). K2 therefore
hides the Name, Size and Date columns for that mode, sizes Directory to its
content and draws the folder icon in Directory
(`qt_widgets/mainwindow_tab_search_pr.cpp:807-813`, `qt_widgets/filesview.cpp`).

Before this spec, K3 showed the same columns in both modes, so a folders-only
search produced three blank columns, and it decided the mode from *only list
folders in results* alone — a box that stays ticked when *Folder criteria* is
unticked, in which case the search returns files but the results were titled as
folders.

This page was created on 2026-10-03 at the user's request ("align the search
results when folder only option ... with K2"). It was renamed from "Search
Results — Column Set" to "Search Results" on 2026-10-13, at the user's request,
since it now also covers the context menu and CSV export.

> **Reading the requirement IDs.** Each requirement has a permanent ID.
> IDs are never renumbered or reused; a retired requirement is marked
> `[Removed]`, not deleted. Status is one of
> `[Implemented] / [Planned] / [Backlog] / [Removed]`.

---

## Scope at a glance

**In scope:** which columns the K3 Search results table shows in file mode and in
folders-only mode, where the folder icon is drawn in folders-only mode, the
Directory width in that mode, the condition that defines folders-only mode; and
the order of the copy entries in the file-row context menu (`SRS-F5`, added
2026-10-03); and the "Explore folder" entry of the row context menu (`SRS-F7`,
`SRS-F8`, added 2026-10-03); its `Ctrl+E` shortcut is specified in
`SpecKeyboardShortcuts.md` (`KBS-F5`/`F6`); the *Export to CSV* action on all results: where
the file is written, how success is reported, and the CSV content (`SRS-O4`,
`SRS-F9`, `SRS-F10`, `SRS-C4`, added 2026-10-13); the *Copy files* batch action
that turns the results into a Results Backup link (`SRS-O6`, `SRS-F12`, `SRS-C7`, issue
#835, added 2026-12-21 for 3.1 — what the link then does is specified in
`SpecBackup.md`, `BKP-F32`–`BKP-F37`).

**Out of scope (non-goals):** the footer filters (`SpecSearchResultsFilters.md`);
*Export to Catalog*, which keeps its passive
notification `Results exported to catalog: %1` (`SRS-C4`); column widths in general, their persistence, the double-click fit and keyboard
navigation (`SpecCardsAndTables.md`); row colours and icon size
(`SpecTheme.md`); K2, which is in maintenance mode.

**Applies to:** K3 (`qt_quick`) only.

---

## Operational requirements — *why / for whom*

| ID | Requirement | Status |
|----|-------------|--------|
| SRS-O2 | A user copying a result's name or path finds the copy entries listed from the shortest copied text to the longest, in the same order as in Explore. Approved by the user on 2026-10-03. | [Planned] |
| SRS-O3 | A user who finds a file or folder in Search results can go straight to that folder in Explore, browse the catalog around it, and come back to the same results, as in K2. Approved by the user on 2026-10-03. | [Planned] |
| SRS-O4 | A user who exports search results to CSV finds the file in the same place as K2 and the K3 Backup exports put it, and can read its path and open it from the confirmation. Approved by the user on 2026-10-13, after a beta tester reported the confirmation as unreadable. | [Implemented] |
| SRS-O1 | A user who searches for folders only sees a list of folders, not a table of empty file columns. Approved by the user on 2026-10-03. | [Planned] |
| SRS-O5 | A keyboard user who runs a search can move through the results straight away, without reaching for the mouse to put the keyboard in the table. | [Planned] |
| SRS-O6 | A user who found files through a search copies them to a folder of their choice from the results, without building a catalog link by hand (`BKP-O6`). Issue #835, approved 2026-12-21 for 3.1. | [Planned] |

## Functional requirements — *what the system does*

| ID | Requirement | Status |
|----|-------------|--------|
| SRS-F1 | When a search returns folders only, the Search results table does not show the Name, Size and Date columns. Every other column is shown exactly as in file mode. As K2 (`mainwindow_tab_search_pr.cpp:807-813`). Approved 2026-10-03. | [Planned] |
| SRS-F2 | In folders-only results, each folder row shows the folder icon in the Directory column and no icon elsewhere, as K2's `FilesView` does. The icon size follows `THM-F7` (`THM-F15`). Approved 2026-10-03. | [Planned] |
| SRS-F3 | In folders-only results the Directory column has **its own saved width**, separate from the file-mode Directory width (`CDT-F12`, key in `CDT-C9`). While none is saved yet, Directory is fitted to its content when the search completes, like K2's auto-sizing, and that fitted width becomes the saved one. The column stays resizable by drag or by the `CDT-F4` double-click fit, and each change is saved. **Deliberate divergence from K2**, where it is auto-sized and cannot be resized. *(Amended 2026-10-03 at the user's request: was "neither saved nor restored".)* | [Planned] |
| SRS-F4 | Folders-only mode is defined as K2 defines it: *Folder criteria* **and** *only list folders in results* are both ticked for the search (`searchOnFolderCriteria && showFoldersOnly`). The same condition drives `SRS-F1`–`SRS-F3`, the results title and the status-bar result wording; with only the second box ticked the search returns files and is presented as files. The texts themselves are unchanged. Approved 2026-10-03 (corrects a K3 divergence that tested the second box alone). | [Planned] |
| SRS-F5 | The K3 Search results file-row context menu offers the copy entries in the `EXP-F19` order: name without extension, name with extension, folder path, file absolute path. The labels stay unchanged. **The order deliberately differs from K2's.** Approved 2026-10-03. | [Planned] |
| SRS-F6 | In folders-only results (`SRS-F4`), the file-row context menu keeps "Copy folder path" active and shows "Copy file name without extension", "Copy file name with extension" and "Copy file absolute path" disabled, since a folder row has no file. They stay visible, in the `SRS-F5` order. Requested by the user on 2026-10-03. | [Planned] |
| SRS-F7 | The row context menu entry "Explore folder" is enabled when the row belongs to a catalog device (row device ID > 0), and disabled otherwise — in practice for results of a search run directly on a disk folder (no catalog), or whose catalog device no longer exists. This applies to file rows and to folders-only rows (`SRS-F4`). As K2 `searchContextOpenExplore` (`qt_widgets/mainwindow_tab_search_ui.cpp:895-925`). Approved 2026-10-03. | [Planned] |
| SRS-F8 | Triggering "Explore folder" opens the Explore page on the row's catalog, after Results in the page stack (Search, Results, Explore), selects the row's Directory in the folder tree (revealed per `EXP-F8`) and lists that folder's files. It does not check the device's active status (`DAS-F11`/`F12` cover opening only), as K2. While Explore sits after Results, Explore is the only page shown, at any window width: Results, Search and Selection are hidden, not shown as columns beside it, as K2 switches to its Explore tab. Explore's Close, and therefore `Esc` (`KBS-F1`), then removes only Explore and shows the same Results page again, unchanged (same scroll and selection), with the pages that were visible before. Approved 2026-10-03 (option b: Results kept, as K2 keeps its Search tab); *amended 2026-10-13: only Explore shown while it sits after Results*. | [Planned] |
| SRS-F9 | *Export to CSV* on all results writes the CSV file to the per-mode folder used by K2 and by K3 Backup (`BKP-F26`, `AppManager::getCollectionBrowsePath`): the folder of the `.db` in File mode, the collection folder in Memory mode, the user's home folder in Hosted mode. It no longer writes to the Downloads folder. On success, the page shows a `Kirigami.InlineMessage`, `type: Positive`, `showCloseButton: true`, at the top of the page. Its text is `Exported to: %1` in every mode, where %1 is the written file's path, rendered as a clickable link that opens the file. The clickable link is parity with K2's export dialog. Approved by the user on 2026-10-13. | [Implemented] |
| SRS-F10 | The CSV file written by `SRS-F9` keeps K3's current content: tab-separated, a header row `Name\tSize\tDate\tFolder\tCatalog`, then one row per result with those five values. **Accepted divergence from K2**, which writes full path, size and date. Approved by the user on 2026-10-13. | [Implemented] |
| SRS-F11 | **Running a search gives the Results table keyboard focus.** Each time a search is run from the Search page (the Search action, or `Enter` in a search row, `SRL-F5`), the Search results table takes keyboard focus as soon as Results is shown, while rows may still be arriving. No row is selected: the first navigation key selects the first row (`CDT-F5`, `CDT-F6`), and the keys that act on the selected row (`Enter` `CDT-F7`, Menu key / Shift+F10 `CDT-F8`, `Ctrl+E` `KBS-F5`) do nothing until a row is selected. Focus is not moved when the search is refused (`runSearch` returns early), nor when Results becomes the current page without a new search (back from Explore, `SRS-F8`, or page navigation). The search field therefore loses focus after `Enter`. **Deliberate divergence from K2**, where focus stays in the search field. | [Planned] |
| SRS-F12 | **Copy files.** The K3 Search results batch action combo carries a `Copy files` entry. Running it opens a folder picker titled `Select a folder`, starting in the per-mode default folder of `SRS-F9` (the `.db` folder in File mode, the collection folder in Memory mode, the home folder in Hosted mode). Confirming a folder creates, from all current results, a source catalog of the results, a target catalog device whose path is the chosen folder, and a *Results Backup* link between them (`BKP-F32`). Nothing is created before a folder is confirmed: the picker comes first. Cancelling the picker creates nothing — no results catalog, no target catalog and no link; the Backup page and the device list are unchanged. There is no further confirmation: once the folder is confirmed and the link and catalogs are created, the Backup page opens with the new link and its run starts at once, as if the user had pressed its Run (`BKP-F43`). Decided 2026-12-21. Issue #835, approved 2026-12-21. In folders-only results (`SRS-F4`) the `Copy files` entry is shown greyed out and cannot be chosen, as `Delete` is greyed out when file deletion is not allowed; copying whole folders is not part of this feature (decided 2026-12-21). | [Planned] |
| SRS-F13 | Selecting part of the search results for batch actions; *Copy files* would then build its source catalog from the selection only. | [Backlog] |
| SRS-F18 | **Move files.** The K3 Search results batch action combo carries a `Move files` entry right after `Copy files` (approved 2026-12-22). Running it opens the same folder picker as `SRS-F12`; then a confirmation dialog titled `Move files` asks `Move all %1 result(s) to %2?` (%1 the number of results, %2 the chosen folder; approved 2026-12-22, modelled on `Move all %1 result(s) to trash?`). Cancelling either step creates nothing. On OK, the results catalog, the target catalog and a *Results Archive* link are created (`BKP-F46`), the Backup page opens and the move starts. Like *Move to Trash* it is not gated by the file-deletion setting: no file is lost, each one is moved. Greyed out in folders-only results, like *Copy files*. | [Implemented] |
| SRS-F17 | **Remove moved, trashed or deleted files from their original catalogs.** After *Move files* (Results Archive, `BKP-F46`), *Move to Trash* or *Delete* on search results, the entries of the files actually moved or removed are taken out of the catalogs they came from, and those catalogs' and devices' totals updated (Memory mode: the `.idx` file rewritten), instead of leaving the catalogs listing files that are gone until the user updates them. One shared `core/` method for the three actions (to be approved). Chosen over re-scanning each affected catalog (exact for a few files, no full re-read). Decided 2026-12-22. Related: #837 (updating a Search Results catalog by re-running its search). | [Backlog] |
| SRS-F14 | **Holder devices are found by ID, not by name.** The virtual parent devices that receive generated catalogs — since 2026-12-22 only *Search Results*, which holds the results catalogs and the Results Backup / Results Archive target catalogs (`BKP-F37`) — are each remembered by the collection through their device ID. On use, the remembered device is used whatever its current name, so the user may rename it, or change the interface language, without a second holder device being created; another device given the same name is never used as a holder. When no ID is remembered, a device of type `Virtual` carrying the translated name is **adopted once** if one exists (collections made before this change), and its ID is remembered; otherwise, or when the remembered device no longer exists, a new virtual device is created with the translated name and its ID is remembered. Only the first lookup may match by name, and only a `Virtual` device; after that the name is never used again. Applies to K2 and K3 *Export to Catalog* alike (same `core/` code). Decided 2026-12-21, adoption of an existing holder included. | [Planned] |
| SRS-F15 | **Export to Catalog persists in Memory mode.** In a Memory collection, the catalog made by *Export to Catalog* (and so the Results Backup source catalog, `SRS-F12`) is written to the collection folder like any catalog: its `.idx` and `.folders.idx` files, and the device table file (holder device and catalog device). After closing and reopening the collection, the catalog, its parent device and its files are all there. Parity with K2. Bug fix approved by the user 2026-12-21; done by calling the existing `core/` methods `Catalog::saveCatalogToFile()`, `Catalog::saveFoldersToFile()` and `Collection::saveDeviceTableToFile()` from K3 — no `core/` change, no new string. | [Implemented] |
| SRS-F16 | **Generated catalogs are deleted, not unassigned.** On the K3 Devices page, every catalog under the *Search Results* holder (`SRS-F14`) — results catalogs (path `EXPORT`) and Results Backup / Results Archive target catalogs — and any catalog with path `EXPORT` offer *Delete this catalog* and never *Unassign this catalog*. The holder is recognised by its remembered ID, so a renamed holder still applies. Read through `Collection::getHolderDeviceId()`, a read-only `core/` method split out of `getOrCreateHolderDevice()` (approved by the user 2026-12-22). No new string. | [Implemented] |

## Constructional requirements — *how it is built / limits / MUST-NOTs*

| ID | Requirement | Status |
|----|-------------|--------|
| SRS-C1 | Folders-only mode does not show the internal columns K2 may also show in that mode (Catalog ID, order value, Path, the raw video/audio columns); they are not ported. The change adds no user-visible string, changes nothing under `core/`, creates no new source file, leaves K2 unchanged and adds no settings key other than `Search/ColumnWidthFolderDirectory` (`SRS-F3`, `CDT-C9`; amended 2026-10-03). A hidden column never stores a width of 0 (`CDT-C9`). Approved 2026-10-03. | [Planned] |
| SRS-C2 | `SRS-F5` only reorders entries. It adds, renames and removes no string, changes no action, leaves every other entry where it is, and leaves K2 unchanged. Approved 2026-10-03. | [Planned] |
| SRS-C3 | `SRS-F8` MUST open the catalog through the same path as the Devices page Explore action (`exploreFolders.openByDeviceId`, last page "Explore") and MUST NOT duplicate catalog loading, so `EXP-C9` holds. Running a new search while Explore sits after Results MUST remove only the pages after Results and reuse the Results page in place — never remove and re-push the static Results page in one pass. It reuses the existing "Explore folder" string and adds no new user-visible string. It changes nothing in `core/` or `qt_widgets/`, creates no new file and adds no settings key. Getting the row's device ID is a `qt_quick` (AppManager) helper shared with the existing row active-status lookup. Approved 2026-10-03. | [Planned] |
| SRS-C4 | The `SRS-F9` message is a **deliberate exception** to the rule "transient success → `showPassiveNotification`" (CLAUDE.md, `SpecValidationRules.md`): it carries an action (the link) and its path must stay readable, and a beta tester found the passive notification unreadable. It reuses the existing string `Exported to: %1` verbatim and adds no user-visible string. K2's `Results exported to the collection folder:` is not used, because it is wrong in Hosted mode (the file goes to the home folder). The folder comes from the existing `AppManager::getCollectionBrowsePath`, shared with Backup. *Export to Catalog* keeps its passive notification `Results exported to catalog: %1`, unchanged. K2 is unchanged. Approved by the user on 2026-10-13. | [Implemented] |
| SRS-C5 | Hiding the other pages for `SRS-F8` MUST be undone on every path that removes Explore from after Results: its Close, `Esc`, a new search removing the pages after Results (`SRS-C3`), and any other removal. After that, the page stack MUST adapt to the window width exactly as before Explore was opened (several columns when wide, one when narrow, and still following later resizes). It MUST NOT leave a fixed column mode in place. Explore opened any other way (Devices, drawer, `EXP-F27`) is unaffected. It adds no string, no settings key, no file and no `core/` or `qt_widgets/` change. Approved 2026-10-13. | [Planned] |
| SRS-C6 | `SRS-F11` MUST NOT select a row, MUST NOT move focus again when the search completes, and MUST NOT change `Esc` (`KBS-F1`, `CDT-C7`). It uses the existing table's focus handling and does not replace the Tab path of `CDT-F5`, which remains required. The change adds no user-visible string, changes nothing under `core/`, leaves K2 unchanged, creates no new file, adds no settings key and persists nothing. | [Planned] |
| SRS-C7 | `SRS-F12` builds the source catalog with the existing *Export to Catalog* mechanism (`AppManager::exportSearchResultsAsCatalog`: a Catalog device under the virtual "Search Results" device, device path placeholder `EXPORT`, files stored with their full source paths) and MUST NOT duplicate it. The default folder comes from the existing `AppManager::getCollectionBrowsePath`. It spends **two** new translation slots, `Copy files` and `Results Backup` (the target catalogs' virtual parent device, `BKP-F37`, and the link type label, `BKP-F32`), both approved by the user 2026-12-21, and reuses `Select a folder` verbatim. The renaming risk of the holder devices is recorded in the known-risk note below. Any other new string needs its own per-string approval. No schema change (`BKP-C18`); `core/` changes only as `BKP-C19`/`BKP-C20` allow, after the user's core-change approval. K2 is unchanged. | [Planned] |
| SRS-C8 | `SRS-F14` stores each holder ID as a row of the existing `parameter` table, `parameter_type = 'collection'` (as `version`, `imageFolderPath`, `checksum_algorithm`), `parameter_value1` = the device ID; name `search_results_device_id` (`results_copy_device_id` was planned for a separate Results Backup holder and is no longer written since 2026-12-22; the `core/` constant remains unused). **No schema change**, no migration. Memory mode persists it through `parameters.csv` like every other parameter row. Collection import does not copy collection-level parameter rows (`SpecCollection.md`), so an imported collection's holders are not adopted; the target collection keeps its own. The released K3 3.0 ignores these rows and keeps its name lookup. The find-or-create logic is **one** `core/` method used by K2 and K3, replacing the two `getIDFromDeviceName()` lookups (`qt_quick/appmanager.cpp`, `qt_widgets/mainwindow_tab_search_ui.cpp`); K2's change is limited to calling it. The method is `Collection::getOrCreateHolderDevice()`. `core/` and K2 change approved by the user 2026-12-21. | [Implemented] |

---

> **Known risk — renaming the *Search Results* or *Results Backup* device (logged
> 2026-12-21, not decided).** *Export to Catalog* (K2 and K3) and *Copy files* find
> their virtual parent device **by its displayed, translated name** (`tr("Search
> Results")`, and `Results Backup` for `BKP-F37`), matching any device of that name,
> of any type, with no ordering. Consequences:
> 1. **User renames the device.** The next export or Copy files finds no device of
>    that name and creates a new one. Earlier catalogs stay under the renamed device;
>    nothing is lost, but the user gets a second holder device. The same happens when
>    the interface language changes, or when collection users run different languages
>    (see #831), since the translated name differs.
> 2. **User gives another device that name** (a Storage, a physical device, even a
>    catalog). New results catalogs and Results Backup target catalogs are created under that
>    device, mixing them into the user's own hierarchy. With several devices of the
>    name, which one is used is not predictable.
> 3. **Existing Results Backup links are not affected** by any renaming: a link refers to its
>    source and target catalogs by ID, so renaming the holder devices or the catalogs
>    themselves does not break a link or its runs.
>
> **Mitigation decided 2026-12-21:** remember each holder device's ID in the
> collection (`SRS-F14`, `SRS-C8`), which removes risks 1 and 2.
> An existing *Search Results* device of a collection made before this change is
> adopted once (name **and** type `Virtual`), then remembered by ID (decided
> 2026-12-21).

## Manual test charter

- **SRS-F1** — Run a search with *Folder criteria* and *only list folders in results* ticked: no Name, Size or Date column; Directory and Catalog Name are shown as in file mode. Run a file search: Name, Size and Date are back.
- **SRS-F2** — In folders-only results each row shows the folder icon in Directory and none in other columns. Toggle *Use bigger icon size*: the icon follows.
- **SRS-F3** — With no saved folders-only width, run a folders-only search: Directory fits its longest loaded path. Drag it to another width and run the folders-only search again: that width is restored, not refitted. Run a file search: Directory has its own file-mode width, unchanged by the folders-only session.
- **SRS-F4** — Tick *only list folders in results*, then untick *Folder criteria* and search: the rows are files, all file columns are shown, and the title and status bar speak of files, not folders.
- **SRS-C1** — Set Name to 300 in file mode, run a folders-only search, then a file search: Name is 300. The settings file never holds `Search/ColumnWidthName=0`. `ninja translations_lupdate` shows no new string; the `core/` and `qt_widgets/` diffs are empty.
- **SRS-F5 / SRS-C2** — In K3 Search results, right-click a file. The copy entries appear in the same order as in Explore, with unchanged labels and copied text, and the other entries are unchanged.
- **SRS-F6** — In folders-only results, right-click a row: "Copy folder path" is active and copies the folder; the three file copy entries are greyed out. In file results all four are active.
- **SRS-F7** — Right-click a result from a catalog: "Explore folder" is enabled. Right-click a result of a search run directly on a disk folder: it is greyed out. In folders-only results it is enabled on catalog rows.
- **SRS-F8** — On a wide window, pick "Explore folder" on a result whose folder is several levels deep. Explore opens on that catalog alone, filling the window (no Results, Search or Selection column beside it), with the folder selected and visible (its ancestors expanded) and its files listed. Press `Esc`, or Explore's Close: you are back on the same Results, same scroll and selection, with Search beside it as before. Repeat in folders-only results with a folder row. Unmount the drive and repeat: Explore still opens.
- **SRS-F9** — In File mode, run a search and pick *Export to CSV*. The file is written next to the `.db`, not in Downloads. A positive inline message with a close button appears at the top of Results, reading `Exported to: ` followed by the path. Click the path: the file opens. Close the message: it disappears. Repeat in Memory mode (file in the collection folder) and Hosted mode (file in the home folder): same message text.
- **SRS-F10** — Open the exported file: tab-separated, header `Name\tSize\tDate\tFolder\tCatalog` (tabs), one row per result.
- **SRS-C4** — `ninja translations_lupdate` shows no new source text. Pick *Export to Catalog*: the passive notification `Results exported to catalog: ...` still appears. The `qt_widgets/` diff is empty.
- **SRS-C3** — With Explore open after Results, go to Search and run a new search: Results shows the new results, Explore is gone, nothing crashes. In Memory mode, use "Explore folder": files and folder sizes are listed, not zeros. `ninja translations_lupdate` shows no new source text; the `core/` and `qt_widgets/` diffs are empty.
- **SRS-C5** — After using "Explore folder" and closing Explore, resize the window from wide to phone width and back: the pages switch between one column and several as before. With Explore after Results, run a new search from Search (reached by Esc): Results is shown with Search as before. Open Explore from Devices on a wide window: it still shows beside the other pages as today. From Explore after Results, use "Tag this folder" (`EXP-F23`): the Tags layer covers the window. `Esc` returns to Explore, still alone. A second `Esc` returns to Results.
- **SRS-F11** — On Search, type a term and press Enter. Results appears and, without clicking, pressing Down selects the first row. Press Down again: the next row is selected. Repeat using the Search action button: same result. Run a search, then press Enter straight away without pressing Down: nothing opens. Press Ctrl+E and the Menu key: nothing happens. Start a long search and click a Search field before it ends: focus stays in that field when the search completes. From Results, use "Explore folder", then Esc: Results is current and focus has not been moved by a search.
- **SRS-C6** — After a search, press Esc with the table focused: Results closes back to Search (`KBS-F1`). Run several searches in a row: no row is ever preselected. `ninja translations_lupdate` shows no new string. The `core/` and `qt_widgets/` diffs are empty, and the `.ini` gains no key.
- **SRS-F12** — Run a file search and open the batch action combo: `Copy files` is listed. Run it: a picker titled `Select a folder` opens in the `.db` folder (File mode); repeat in Memory mode (collection folder) and Hosted mode (home folder). Cancel: no catalog and no link are created — the Backup page lists no new link and the device list shows no new catalog. Run a folders-only search: `Copy files` is listed but greyed out and cannot be chosen; run a file search again: it is active. Run it again and choose a folder: a *Results Backup* link, its results catalog and its target catalog exist, the Backup page opens and the link's run starts without any further confirmation.
- **SRS-F18** — Run a file search: `Move files` is listed right after `Copy files`. Run it and cancel the picker: nothing is created. Run it again, pick a folder, and cancel the dialog titled `Move files` reading `Move all <n> result(s) to <folder>?`: nothing is created. Run it again and press OK: a *Results Archive* link and its two catalogs exist, the Backup page opens and the move starts. With file deletion not allowed in Settings, `Move files` is still active. In folders-only results it is greyed out.
- **SRS-C7** — `ninja translations_lupdate` shows `Copy files` and `Results Backup` as the only new source texts. *Export to Catalog* still behaves as before. The `qt_widgets/` diff is empty.
- **SRS-F16** — On the Devices page, open the ⋮ menu of a Search Results catalog and of a Results Backup target catalog: each shows *Delete this catalog*, not *Unassign this catalog*. Rename the *Search Results* device and check again: still *Delete*. A catalog under any other virtual device still shows *Unassign*.
- **SRS-F15** — In a Memory collection, export results to a catalog. The collection folder holds `Search Results_<datetime>.idx` and `.folders.idx`, and `device.csv` lists the new catalog and its *Search Results* device. Close and reopen the collection: the catalog is listed and its files are found by a search. In a File collection, nothing new is written next to the `.db`.
- **SRS-F14** — Export results to a catalog: a *Search Results* device is created. Rename it, export again: the new catalog goes under the renamed device and no second holder appears. Switch the interface language and export again: same device. Name a Storage `Search Results` and export: the catalog does not go under that Storage. Delete the holder device and export: a new one is created. On a collection made before this change that already holds a virtual *Search Results* device, export: the catalog goes under that existing device, no second one appears, and its ID is now remembered; rename it and export again: still the same device. On a collection where the only `Search Results` device is a Storage, export: a new virtual holder is created. Repeat with *Copy files* and the *Results Backup* device. Repeat in Memory mode, closing and reopening the collection between steps.
- **SRS-C8** — After an export, the `parameter` table (or `parameters.csv` in Memory mode) holds the holder ID row; the schema version is unchanged. Open the collection in released K3 3.0 and export: it still works. The `core/` change was approved before the code.
