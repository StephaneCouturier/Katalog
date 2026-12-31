---
id: Dev-DocUpdates-3.2
title: Documentation update 3.2
description: "User documentation sections changed since 3.1, to review before or after the 3.2 release"
---

# Documentation update 3.2
![3.2](https://img.shields.io/badge/Version-3.2-blue)

The user documentation sections that changed since release 3.1, with a short summary of each change. Open a section, read it, and report anything wrong or unclear.

English pages are listed; the French and Czech pages follow the same changes.

## Search results
- [Selecting results](/docs/SearchResults#select-results) **NEW** — the *Select* button: tick some of the results to run an action on them only; *All* and *None*; open files and resume; what keeps or clears the selection.
- [Actions on the results](/docs/SearchResults#batch-process) (was "Actions on all results") — when an action applies to all the results, and when to the ticked ones only.
- [Files gone after an action](/docs/SearchResults#files-gone) **NEW** — files moved to the trash, deleted or moved leave their catalog and the results list; what does not change.
- [Move files](/docs/SearchResults#move-files) — the original catalogs are updated at the end of the move; when they still have to be updated by hand.
- [Context menu](/docs/SearchResults#file-context-menu) — a file moved to the trash or deleted leaves its catalog and the results.
- [Filters](/docs/SearchResults#filters) — message giving the number of selected results hidden by a filter.
- [Keyboard](/docs/SearchResults#keyboard) — `Enter` ticks or unticks the row in the selection mode.
- [Copy files](/docs/SearchResults#copy-files), [Open with](/docs/SearchResults#open-with) — first sentence: also for the selected results only.

## Devices
- [Archiving a device](/docs/Devices#archive) **NEW** — keep the record of a device no longer in use, out of the current collection: archive, show, restore; not to be confused with the archive links of Backup; what 3.1 and older versions do.
- [What can be archived or restored](/docs/Devices#archive-order) **NEW** — conditions for a catalog, a storage and a virtual device.
- [What changes for an archived device](/docs/Devices#archive-effects) **NEW** — effect on search, explore, update, changes, totals, statistics, backup and device lists.
- [Context menu](/docs/Devices#context-menu) — *Archive* / *Restore* added; a device with devices below it, even archived ones, cannot be deleted.
- [Views](/docs/Devices#views) — archived devices are never counted in the totals.
- [Device edit — Opening](/docs/DevicesEdit#opening), [Path change](/docs/DevicesEdit#path-change) — restore an archived device before editing it; *Replace path root* leaves archived catalogs unchanged.

## Selection
- [Display options](/docs/Selection#display-options) **NEW** — the *Options* menu: *Show device info*, *Show active only*, *Show inactive only*, *Hide Catalogs*, *Show archived*.
- [Filter and tree buttons](/docs/Selection#filter) — the *Options* button replaces the *Show device info* box.
- [Context menu](/docs/Selection#context-menu) — *Archive* / *Restore* added; *Update* and *Edit* not shown for an archived device.

## Archived devices on the other pages
One or two sentences on each page.
- [Search — Source](/docs/Search#search-source) — skipped, unless the archived device itself is selected.
- [Explore — Opening a catalog](/docs/Explore#opening) — an archived catalog can be explored.
- [Statistics — Data](/docs/Statistics#data) — past records kept, no new ones.
- [Backup — Link types](/docs/BackUp#type), [Links](/docs/BackUp#links) — an archive link is not an archived device; links of an archived device are hidden.
- [Create](/docs/Create) — an archived storage is not offered.
- [Command lines](/docs/CommandLines) — `list_catalogs` and `update_catalog`.

## Create
- [Creating](/docs/Create#creating) — when other operations are queued, one report is shown at the end for all of them.

## Explore
- [After a move to trash or a deletion](/docs/Explore#items-gone) **NEW** — the file or folder leaves the open catalog at once; what does not change.
- [Folder tree](/docs/Explore#folder-tree) — the width of the tree is no longer said to be shared with Katalog 2.

## Backup
- [Results links](/docs/BackUp#results-copy) — which catalogs are updated after a move, and which have to be updated by hand.

## Overview
- [Overview](/docs/Overview) — the "Katalog 2" section is removed: Katalog 2 is no longer maintained.

## New screenshots
To do.

| File | Page | To show |
|------|------|---------|
| `searchresults_01_overview.png` | [Search results](/docs/SearchResults) | *Select* button, current labels |
| `searchresults_02_filters.png` | [Search results — Filters](/docs/SearchResults#filters) | *Select* button, current labels |
| `searchresults_03_context_menu.png` | [Search results — Context menu](/docs/SearchResults#file-context-menu) | *Select* button |
| `selection_01_overview.png` | [Selection](/docs/Selection) | *Options* button in the filter row |
| `selection_02_filter.png` | [Selection — Filter and tree buttons](/docs/Selection#filter) | *Options* button in the filter row |
| `selection_03_context_menu.png` | [Selection — Context menu](/docs/Selection#context-menu) | *Archive* entry |
| `devices_03_context_menu.png` | [Devices — Context menu](/docs/Devices#context-menu) | *Archive* entry |

Lower priority: only the filter row of the Selection panel is outdated in `devices_01_overview`, `devices_02_table`, `devices_03_cards`, `devices_04_gallery`, `devicesedit_01_catalog`, `devicesedit_02_storage`, `interface_01_overview`, `search_01_overview`, `explore_01_overview`, `backup_01_overview`, `create_01_overview`, `statistics_01_overview`, `tags_01_overview`, `tutorial_01_welcome` and `tutorial_02_create`.
