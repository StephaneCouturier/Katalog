---
id: Dev-DocUpdates-3.1
title: Documentation update 3.1
description: "User documentation sections changed since 3.0, to review before or after the 3.1 release"
---

# Documentation update 3.1
![3.1](https://img.shields.io/badge/Version-3.1-blue)

The user documentation sections that changed since release 3.0, with a short summary of each change. Open a section, read it, and report anything wrong or unclear.

English pages are listed; the French and Czech pages follow the same changes.

## Search results
- [Copy files](/docs/SearchResults#copy-files) **NEW** — copy all results to a chosen folder; options dialog (*Folders*: mirror the structure or all files in the same folder; delete the link when done); naming rule for the second choice.
- [Move files](/docs/SearchResults#move-files) **NEW** — the same, but moves the files; the original catalogs are not updated.
- [Open with](/docs/SearchResults#open-with) **NEW** — open all the files found in one application; list of applications already used; [Flatpak version](/docs/SearchResults#open-with-flatpak): the permission to give first.
- [Actions on all results](/docs/SearchResults#batch-process) — three new rows (Copy files, Move files, Open with); Move to Trash and Delete not available for folders-only results.
- [Context menu](/docs/SearchResults#file-context-menu) — Move to Trash and Delete file disabled for folders.

## Backup
- [Link types](/docs/BackUp#type) **NEW** — one table for the four link types: Catalog Backup and Catalog Archive (renamed from Backup and Archive), and the new Results Backup and Results Archive.
- [Results links](/docs/BackUp#results-copy) **NEW** — what is specific to these links: made by Copy files, Move files or the link form, several devices, resume, delete when done, renamed files.
- [Creating or editing a link](/docs/BackUp#link-form) — new order of the fields; the four types; which catalogs are offered as source; *Folders* for results links; new text of *Strict copy*.
- [More actions](/docs/BackUp#more-actions) — *Replicate folders* on results links; *Invert* not available for them.
- [Space on the target](/docs/BackUp#space) — small update for results links.

## Selection
- [Device cards](/docs/Selection#device-cards) **NEW** — storage pictures on the cards, off by default; click a picture to open it full size.
- [Filter and tree buttons](/docs/Selection#filter) — *Show device info* also shows or hides the pictures.
- [Summary](/docs/Selection#summary) — while Explore is open, it follows the selected device.

## Devices
- [Gallery](/docs/Devices#gallery) **NEW** — third display, with large pictures: cards without a picture, actions, order.
- [Views](/docs/Devices#views) — *Gallery* added; *Cards* is the default display.
- [Cards](/docs/Devices#cards) — small picture at the right of a storage card, click to open it full size.
- [Context menu](/docs/Devices#context-menu) — *Duplicate* **NEW** (copy a catalog or a storage device); *Search* added to the table; catalogs made by Katalog can only be deleted, not unassigned; deleting a device also deletes its Backup links, and the confirmation gives their number.

## Settings
- [Summary](/docs/Settings#summary) — *Collection* is now the first tab, and the page opens on it. The sections of the page follow the same order.
- [Behavior](/docs/Settings#behavior) — new option *Show storage pictures on Selection cards*.

## Explore
- [Opening a catalog](/docs/Explore#opening) — what a click on a Selection card does while Explore is open: catalog, storage with a single catalog, other devices.
- [File list](/docs/Explore#file-list) **NEW** — *Calculate Checksum (MD5)* on a file: shown, can be copied, not saved.
- [Folder tree](/docs/Explore#folder-tree) — wording only ("directory" became "folder").

## Statistics
- [Options](/docs/Statistics#options) — *From date* can be typed.

## Wording only
"Directory" and "sub-folder" became "folder" and "subfolder". No behaviour change.
- [Create — Include subfolders](/docs/Create#include-subfolders), [Global exclude folder](/docs/Create#exclude-folders)
- [Devices — Catalogs](/docs/DevicesCatalogs) (Split by subfolder, Edit)
- [Device edit — Path](/docs/DevicesEdit#location) (was "Location"), Content options
- [Overview](/docs/Overview) — also fixes the Slovenian language code
- [Tutorial — First start](/docs/tutorial#first-start)

## New screenshots
All done, none is missing.

| File | Page |
|------|------|
| `settings_01_overview.png` | [Settings — Collection & Database](/docs/Settings#collection-database) |
| `settings_04_import.png` | [Settings — Collection Import & Synchronization](/docs/Settings#import-update) |
| `settings_05_application.png` | [Settings — Application](/docs/Settings#application) |
| `searchresults_04_copy_files.png` | [Search results — Copy files](/docs/SearchResults#copy-files) |
| `backup_02_link_form.png` | [Backup — Creating or editing a link](/docs/BackUp#link-form) |
| `devices_02_table.png` | [Devices — Views](/docs/Devices#views) |
| `devices_03_cards.png` | [Devices — Views](/docs/Devices#views) |
| `devices_03_context_menu.png` | [Devices — Context menu](/docs/Devices#context-menu) |
| `devices_04_gallery.png` | [Devices — Gallery](/docs/Devices#gallery) |
