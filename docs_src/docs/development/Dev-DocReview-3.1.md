---
id: Dev-DocReview-3.1
title: Documentation review 3.1
description: "User documentation sections changed since 3.0, to review before or after the 3.1 release"
---

# Documentation review 3.1
![3.1](https://img.shields.io/badge/Version-3.1-blue)

The user documentation sections that changed since release 3.0, with a short summary of each change. Open a section, read it, and report anything wrong or unclear.

English pages are listed; the French and Czech pages follow the same changes.

## Search results
- [Copy files](../SearchResults#copy-files) **NEW** — copy all results to a chosen folder; options dialog (keep folder structure, delete the link when done); naming rule when the folders are not kept.
- [Move files](../SearchResults#move-files) **NEW** — the same, but moves the files; the original catalogs are not updated.
- [Actions on all results](../SearchResults#batch-process) — two new rows (Copy files, Move files); Move to Trash and Delete not available for folders-only results.
- [Context menu](../SearchResults#file-context-menu) — Move to Trash and Delete file disabled for folders.

## Backup
- [Link types](../BackUp#type) **NEW** — one table for the four link types: Catalog Backup and Catalog Archive (renamed from Backup and Archive), and the new Results Backup and Results Archive.
- [Results links](../BackUp#results-copy) **NEW** — what is specific to the links made by Copy files and Move files: several devices, resume, delete when done, renamed files.
- [Creating or editing a link](../BackUp#link-form) — type filter and type names.
- [Space on the target](../BackUp#space), [More actions](../BackUp#more-actions) — small updates for results links.

## Devices
- [Context menu](../Devices#context-menu) — catalogs made by Katalog can only be deleted, not unassigned; deleting a device also deletes its Backup links, and the confirmation gives their number.

## Explore
- [File list](../Explore#file-list) **NEW** — *Calculate Checksum (MD5)* on a file: shown, can be copied, not saved.
- [Folder tree](../Explore#folder-tree) — wording only ("directory" became "folder").

## Wording only
"Directory" and "sub-folder" became "folder" and "subfolder". No behaviour change.
- [Create — Include subfolders](../Create#include-subfolders), [Global exclude folder](../Create#exclude-folders)
- [Devices — Catalogs](../DevicesCatalogs) (Split by subfolder, Edit)
- [Device edit — Path](../DevicesEdit#location) (was "Location"), Content options
- [Overview](../Overview) — also fixes the Slovenian language code
- [Tutorial — First start](../tutorial#first-start)

## New screenshots
Grey placeholder images still in the pages. Save the real screenshot under the same name in `docs_src/static/img/`.

| File | Page | What to show |
|------|------|--------------|
| `searchresults_04_copy_files.png` | [Search results — Copy files](../SearchResults#copy-files) | The Copy files dialog: number of results, target folder, the two options |
| `devices_02_table.png` | [Devices](../Devices) | Storage list as a table, with the totals bar |
| `devices_03_context_menu.png` | [Devices — Context menu](../Devices#context-menu) | Context menu of a catalog card |
