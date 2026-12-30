---
id: SpecDeviceArchive
title: DEVICE Archive
description: Specification for archiving a device in Katalog 3, starting with a Catalog - keeping it as a record outside the current collection
---

# DEVICE Archive

## Context

Issue #162. A collection accumulates devices that are dead, sold or replaced. Today the user either deletes them and loses the record, or keeps them
and sees them in every list, search and total.

**An archived device is kept as a record but is no longer part of the current
collection.** It is frozen: it can be read, not changed. Archived is set by the user. It is not the *active* status
(`SpecDeviceActiveStatus.md`), which only says whether the path is reachable now.

It is also not the *Catalog Archive* or *Results Archive* backup link
(`SpecBackup.md`), which **moves files**. Archiving a device never touches files
on disk.

The work goes from the simplest case to the most complex: a Catalog, then a
Storage, then a Virtual device.

> The meaning of *archived*, its effect on each area, the hiding of backup links and
> the read-only rule were **approved** by the maintainer on 2026-12-29. What remains to decide is in
> [Open, not authorised](#open-not-authorised).

## Scope at a glance

| | |
|---|---|
| **In scope** | Archiving and restoring a Catalog, a Storage or a Virtual device; K3, in Memory, File and Hosted modes |
| **Out of scope** | Moving, deleting or compressing files on disk; archiving automatically; K2 |

---

## Operational requirements — *why / for whom*

| ID | Requirement | Status |
|----|-------------|--------|
| DAR-O1 | A user keeps the record of a device that is no longer current, without it cluttering the lists, searches and totals of the current collection. | [Implemented] |
| DAR-O2 | A user can still consult an archived device, and can make it current again at any time without rescanning it. | [Implemented] |

## Functional requirements — *what the system does*

General rules: an archived device is **left out by default, and included only when
the user asks for it**; it is a **frozen record**, read and never changed.

*Device* in a requirement means any device type. *Catalog* or *Storage* is written
only when the requirement is specific to that type.

| ID | Requirement | Status |
|----|-------------|--------|
| DAR-F1 | The user can archive a device, and restore an archived one. A Catalog comes first; a Storage and a Virtual device follow (`DAR-F16`, `DAR-F17`). | [Implemented] |
| DAR-F2 | Only the user changes the archived state. No scan, update or active-status check changes it. | [Implemented] |
| DAR-F3 | Archiving or restoring a device applies to all its places in the device tree: its place in the Physical group and every Virtual device it is assigned to. | [Implemented] |
| DAR-F4 | Archived devices are hidden on the Selection and Devices pages. One option, `Show archived` (`SEL-F15`, `SpecSelection.md`), shows them on both pages; they are then dimmed. The other display options of the Selection page do not apply to the Devices page. | [Implemented] |
| DAR-F5 | A search, including duplicates and differences, skips the archived devices found under its scope. | [Implemented] |
| DAR-F6 | A search whose scope is the archived device itself searches it. For an archived Storage or Virtual device, its archived catalogs are searched (approved by the maintainer on 2026-12-29). | [Implemented] |
| DAR-F7 | An archived **Catalog** can be opened in Explore once it is selected. (Catalog only: no other device is explored.) | [Implemented] |
| DAR-F8 | Updating a device, or the whole collection, skips the archived devices under it. | [Implemented] |
| DAR-F9 | An archived device is not counted in the totals of the devices above it. These totals are recalculated when it is archived and when it is restored. | [Implemented] |
| DAR-F10 | The statistics history of an archived device is kept. New snapshots do not record it. The curves of the devices above it therefore change at the archive date; past points are not rewritten. | [Implemented] |
| DAR-F11 | A backup link is hidden from the Backup page while its source or its target is archived. It is not deleted: it comes back with its options and last run once neither is archived. | [Implemented] |
| DAR-F12 | A link hidden by `DAR-F11` is left out of the run of several links, of its estimates and of its count of skipped links. The Backup page has no option to show it. | [Implemented] |
| DAR-F13 | Archived devices are not offered as source or target in the backup link form. | [Implemented] |
| DAR-F14 | When the device to archive has backup links, a confirmation states how many will be hidden, so the user knows a backup stops being followed. | [Implemented] |
| DAR-F15 | Saving, exporting and importing a collection always include archived devices, with their content and their archived state. | [Implemented] |
| DAR-F16 | The user can archive and restore a **Storage**, under the same rules as a Catalog. A Storage can be archived only when it has no catalog, or when all its catalogs are archived; otherwise `Archive` is disabled. Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F32 | A catalog cannot be restored while its Storage is archived: `Restore` is disabled on it until the Storage is restored. Restoring a Storage does not restore its catalogs. An archived Storage therefore holds no current catalog, except in the import case under *Known limits*. Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F33 | The space of an archived Storage is not counted in the devices above it, nor in the summary line of the Devices page (`DAR-F9`, `DAR-F27`). Its own details are kept. Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F34 | An archived Storage is not offered, nor preselected, as the Storage of a new catalog or as the parent of a device being edited. Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F35 | No device inside an archived Virtual device can be restored before that device: `Restore` is disabled on it, as in `DAR-F32`. This also holds for a catalog assigned to an archived Virtual device. Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F36 | The *Physical Group* and *Search Results* devices cannot be archived: `Archive` is disabled on them. Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F37 | Nothing can be added to, or assigned to, an archived Virtual device (`DAR-F18`), and it is not offered as a parent (`DAR-F34`). Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F17 | The user can archive and restore a **Virtual device**, under the same rule as a Storage (`DAR-F16`): only when it is empty, or when every device in it, at any level, is archived. Otherwise `Archive` is disabled. The rule is the same in and outside the Physical group. Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F18 | An archived device is **read-only**: it can be selected, searched, explored and opened, and its files opened. Nothing that changes it is possible until it is restored: edit, update, save, duplicate, verify, split, assign, unassign. The context menu offers only the reading actions, `Restore` and *Delete* (`DAR-F21`). | [Implemented] |
| DAR-F19 | Archiving the selected device keeps it selected. The reminder at the top of the Selection page still names it when it is hidden (`SEL-F5`, `SEL-F16`). | [Implemented] |
| DAR-F20 | Restoring a past search run on a device archived since then selects that device again and searches it (`DAR-F6`). If the search was run on a device above it, the archived device is skipped (`DAR-F5`), so fewer files may be found than before. | [Implemented] |
| DAR-F21 | An archived device can be deleted without being restored first, with the usual confirmation. Its hidden backup links are deleted with it and counted in that confirmation (`BKP-F44`). The totals of the devices above it do not change, as it was not counted in them. Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F22 | *Replace path root* on a Storage (`DSR-F2`) leaves its archived catalogs unchanged: they keep their old path, which can be edited after a restore. Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F23 | `Archive` and `Restore` are disabled while an update, a creation, a search or a backup runs, as *Duplicate* is (`DDU-F11`). Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F24 | `Archive` or `Restore` is in the context menu of the Selection and Devices pages, before *Delete* where there is one. *Delete* stays on the Devices page only. For an archived Catalog shown under a Virtual device, the menu offers `Restore` but not *Delete*, which would remove the catalog everywhere. Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F25 | For `EXP-F27` (a), a Storage counts only its current catalogs: with one current and one archived, selecting it opens the current one in Explore. Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F26 | The device lists of duplicates and differences do not offer archived devices, except one already chosen or restored from a past search. Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F27 | The summary line of the Devices page and the update report do not count archived devices, not even as skipped, also when `Show archived` is on. Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F28 | Moving files of an archived catalog to the trash, deleting them, or tagging its folders stays possible: it acts on the disk or on a path, not on the record. Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F29 | The command `list_catalogs` does not list archived catalogs. Searching one by its ID still works (`DAR-F6`). Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F30 | When a device cannot be deleted because it has sub-devices and some are archived and hidden, the refusal message ends with one more sentence: `Some of them are archived. Turn on <b>Show archived</b> to see them.` Approved by the maintainer on 2026-12-29. | [Implemented] |
| DAR-F31 | The command `update_catalog` on an archived catalog changes nothing, returns an error code and prints `The Catalog was not updated as it is archived.` with its ID and name. Approved by the maintainer on 2026-12-29. | [Implemented] |

## Constructional requirements — *how it is built / limits / MUST-NOTs*

| ID | Requirement | Status |
|----|-------------|--------|
| DAR-C1 | Archiving MUST NOT delete or change files on disk, nor the content, metadata, checksums, tags or statistics history of the device. | [Implemented] |
| DAR-C2 | The state is one new column of the `device` table, so that it serves every device type. For a **Catalog**, it is not stored in the `catalog` table, and all device rows naming the same catalog hold the same value (`DAR-F3`). | [Implemented] |
| DAR-C3 | The column is added by a **new versioned migration, 3.1 to 3.2**. The 3.0 and 3.1 migrations are frozen and MUST NOT change. Every existing device starts as not archived. | [Implemented] |
| DAR-C4 | In Memory mode the state is a new last column of the device file. A file without it reads as not archived. | [Implemented] |
| DAR-C5 | Archived devices MUST NOT be removed from the shared device-tree and sub-device lists for every caller. Export, and moving a device to another group, need the complete list; leaving them out is the choice of each caller. | [Implemented] |
| DAR-C6 | SQL and domain operations are in `core/`, none in `qt_quick/`. | [Implemented] |
| DAR-C7 | K2 is not changed. The new column and the K2 behaviour it would need were logged in the former K2 divergence page (removed 2026-12-30). | [Removed] |
| DAR-C8 | The device context menu labels are exactly `Archive` and `Restore` (approved by the maintainer on 2026-12-29), translated in all languages in the same job. Both are **verbs**: the existing translations of `Archive` are the noun naming the K2 link type (German *Archiv*, French *Archive*) and MUST NOT be reused. | [Implemented] |
| DAR-C9 | `DAR-F18` holds for every path, not only for the context menu: an operation already queued, a link run, an import that updates existing devices and the command line MUST NOT change an archived device. Three things may still be written: its active status (`DAR-F2`), its archived state, and its group when a parent device is moved (`DAR-C5`). | [Implemented] |
| DAR-C10 | The confirmation of `DAR-F14` has the title `Katalog` (`SpecValidationRules.md`), the existing `Yes` and `No` buttons, and two new texts, approved by the maintainer on 2026-12-29: `Do you want to <b>archive</b> this %1 device?<br/><br/>Name: <b>%2</b>` and `%1 Backup link(s) using this device will be hidden until it is restored.` Without backup links, *Archive* acts at once. | [Implemented] |
| DAR-C11 | Changes in `core/`, approved by the maintainer on 2026-12-29. **New:** `Database::runMigration_3_2`; `Device::setArchived(bool)`, which sets the state on all rows of the same device and recalculates the totals above each. **Changed:** the device table definition, load, insert and tree list; the Memory mode device file; `Device::updateNumbersFromChildren`; the sub-device list, which marks archived devices; the search, duplicates and differences job; the two device update classes; `Collection::recordDevicesSnapshot`; `BackupMappingManager`; `CollectionImporter`; and `CommandLineHandler::initializeDatabase`, which runs the migrations as the window does (`CLI-C7`). Added the same day: `Device::replaceStorageRootInIndexes`; `CommandLineHandler` (update and list commands); `CatalogDifferenceEngine::resolveCatalogDeviceIds`; `Search::initializeProgressTracking`. For a Virtual device: `Device::setArchived` accepts it, with the refusals of `DAR-F17` and `DAR-F35`. For a Storage: the two refusals of `DAR-F16` and `DAR-F32` in `Device::setArchived`; the scope rule of `DAR-F6` in the search classes; `Device::getFirstStorageDescendantId` (`DAR-F34`). Any other `core/` change needs its own approval. | [Implemented] |
| DAR-C12 | `Device::saveDevice()` MUST NOT write the archived state: a device loaded earlier and saved later would otherwise change it (`DAR-F2`). | [Implemented] |

---

## Open, not authorised

| Item | Detail |
|------|--------|
| Archiving a group without its catalogs | Outside the Physical group, archiving a Virtual device while its catalogs stay current elsewhere. Considered on 2026-12-29, not retained: one rule for every device. |

---

## Known limits

- **Older versions.** Katalog 3.1 opens a 3.2 collection without a warning and does
  not know the archived state. In File and Hosted modes the state is kept but not
  applied: archived devices count as current and can be updated. In Memory mode,
  3.1 drops the state when it saves the device file.

- **Import into an archived Storage.** Importing a new catalog whose Storage was
  imported earlier and is now archived puts the catalog, current, inside that Storage.
  It is hidden until the Storage is restored. Rare, left as is (maintainer, 2026-12-29).

---

## Manual test charter

Run in Memory and File modes, and Hosted when available.

- **DAR-O1 / F1 / F4** — Archive a catalog: it leaves the Selection and Devices pages, in every view. Turn `Show archived` on: it is shown dimmed on both pages. Restore it: it is back as before.
- **DAR-F2** — Unplug and replug the drive, update its storage, reopen the collection: the state does not change.
- **DAR-F3 / C2** — Archive a catalog assigned to two Virtual devices: it is hidden in all three places. Restore it: it is back in all three.
- **DAR-F5 / F6** — Search a file found only in the archived catalog, with scope *All*, its storage, then a Virtual device: no result. Repeat with the catalog selected: it is found. Repeat for duplicates and differences.
- **DAR-O2 / F7** — Select the archived catalog and open Explore: its folders and files are shown, with the drive disconnected.
- **DAR-F8** — Update the storage, then the collection: the archived catalog keeps its last update date.
- **DAR-F9** — Note the totals of each device above the catalog. Archive it: they drop by its count and size. Restore it: the noted figures are back.
- **DAR-F10** — Record a snapshot after archiving: the catalog has no new point and keeps its past ones.
- **DAR-F11 / F12 / F13 / F14** — Archive a catalog that is the source of one link and the target of another. The confirmation says 2. Both links disappear, a run of all links ignores them, and the link form does not offer the catalog. Restore it: both links are back with their options and last run.
- **DAR-F15 / C5** — Export a collection holding an archived catalog and open the result: the catalog is there, archived, with its files. Move a parent device to another place: the archived catalog follows it.
- **DAR-C1** — Compare the content, tags and statistics of a catalog before archiving and after restoring: identical.
- **DAR-C3 / C4** — Open a 3.1 collection: every catalog is current. Archive one, close and reopen: the state is kept.
- **DAR-C3 (command line)** — Run `list_catalogs` and `update_catalog` on a collection still at 3.1: they work, and the collection is then at 3.2.
- **DAR-C12** — Load a device, archive it elsewhere, save the first copy: it stays archived.
- **DAR-C6 / C7** — Review the diff: no SQL in `qt_quick/`, no change in `qt_widgets/`.
- **DAR-C8** — The menu shows `Archive` on a current catalog and `Restore` on an archived one, translated in each language.
- **DAR-F18 / C9** — On an archived device, the menu offers only the reading actions, `Restore` and *Delete*. Import a collection that would update it, and update it from the command line: it is unchanged. Unplug its drive: only its active status changes.
- **DAR-F21** — Delete an archived device that has a hidden link: the confirmation counts the link, and the totals of the devices above are the same before and after.
- **DAR-C10** — Archive a device with links, then one without: the confirmation appears only for the first, titled `Katalog`, with the two approved texts.
- **DAR-F19** — Select a device, archive it: the reminder still names it, and a search covers it.
- **DAR-F20** — Search a device, then its parent; archive the device. Restore the first search: the device is selected and its files are found. Restore the second: its files are not found.
- **DAR-F22** — Change the path of a storage holding a current and an archived catalog, and choose *Replace path root*: only the current one has the new path.
- **DAR-F23** — During an update, then a search: `Archive` and `Restore` are disabled.
- **DAR-F24** — Compare the menus on both pages, and under a Virtual device.
- **DAR-F25** — With Explore open, select a storage with one current and one archived catalog: the current one opens.
- **DAR-F26 / F27** — With `Show archived` on, check the duplicates and differences lists, the summary line and the update report.
- **DAR-F28** — In an archived catalog, tag a folder and move a test file to the trash: both work.
- **DAR-F29** — `list_catalogs` leaves the archived catalog out; `search --selectedDeviceID` with its ID finds its files.
- **DAR-F30** — Delete a storage whose only catalog is archived: refused, with the added sentence.
- **DAR-F31** — Run `update_catalog` with the ID of an archived catalog: the message is printed and the catalog is unchanged.
- **DAR-F16** — Archive a storage with no catalog: it is hidden. On a storage with one current and one archived catalog, `Archive` is disabled; archive the last one: it is enabled.
- **DAR-F6 (Storage)** — Select an archived storage and search a file of one of its catalogs: found. Search from the device above: not found.
- **DAR-F32** — With an archived storage shown, `Restore` is disabled on its catalogs. Restore the storage: its catalogs stay archived and can be restored one by one.
- **DAR-F33** — Compare the space of the devices above, before and after archiving a storage.
- **DAR-F34** — Create a catalog, with the archived storage selected: it is neither offered nor preselected.
- **DAR-F17** — On a Virtual device holding one current device, `Archive` is disabled; archive that device: it is enabled. Repeat with an empty one, and with one holding a Storage two levels down.
- **DAR-F35** — Archive a Virtual device with an assigned catalog: `Restore` is disabled on that catalog, also at its place in the Physical group, until the Virtual device is restored.
- **DAR-F36** — `Archive` is disabled on *Physical Group* and *Search Results*, even when empty.
- **DAR-F37** — On an archived Virtual device, the menu has no action to add or assign a device.
