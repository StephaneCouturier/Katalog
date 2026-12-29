---
id: SpecDeviceArchive
title: DEVICE Archive
description: Specification for archiving a device in Katalog 3, starting with a Catalog - keeping it as a record outside the current collection
---

# DEVICE Archive

## Context

Issue #162. A collection accumulates catalogs of drives that are dead, sold or
replaced. Today the user either deletes them and loses the record, or keeps them
and sees them in every list, search and total.

**An archived device is kept as a record but is no longer part of the current
collection.** Archived is set by the user. It is not the *active* status
(`SpecDeviceActiveStatus.md`), which only says whether the path is reachable now.

It is also not the *Catalog Archive* or *Results Archive* backup link
(`SpecBackup.md`), which **moves files**. Archiving a device never touches files
on disk.

The work goes from the simplest case to the most complex: a Catalog, then a
Storage, then a Virtual device.

> The meaning of *archived*, its effect on each area and the hiding of backup
> links were **approved** by the maintainer on 2026-12-29. What remains to decide is in
> [Open, not authorised](#open-not-authorised).

## Scope at a glance

| | |
|---|---|
| **In scope** | Archiving and restoring one Catalog; K3, in Memory, File and Hosted modes |
| **Out of scope** | Moving, deleting or compressing files on disk; archiving automatically; K2 |
| **Later** | Storage (`DAR-F16`) and Virtual devices (`DAR-F17`) |

---

## Operational requirements — *why / for whom*

| ID | Requirement | Status |
|----|-------------|--------|
| DAR-O1 | A user keeps the record of a catalog that is no longer current, without it cluttering the lists, searches and totals of the current collection. | [Planned] |
| DAR-O2 | A user can still consult an archived catalog, and can make it current again at any time without rescanning it. | [Planned] |

## Functional requirements — *what the system does*

General rule: an archived catalog is **left out by default, and included only when
the user asks for it**.

| ID | Requirement | Status |
|----|-------------|--------|
| DAR-F1 | The user can archive a Catalog, and restore an archived one. | [Planned] |
| DAR-F2 | Only the user changes the archived state. No scan, update or active-status check changes it. | [Planned] |
| DAR-F3 | Archiving or restoring a Catalog applies to all its places in the device tree: under its storage and in every Virtual device it is assigned to. | [Planned] |
| DAR-F4 | Archived catalogs are hidden on the Selection and Devices pages. An option shows them; they are then dimmed. | [Planned] |
| DAR-F5 | A search, including duplicates and differences, skips archived catalogs when its scope is *All*, a Storage or a Virtual device. | [Planned] |
| DAR-F6 | A search whose scope is the archived catalog itself searches it. | [Planned] |
| DAR-F7 | An archived catalog can be opened in Explore once it is selected. | [Planned] |
| DAR-F8 | Updating a Storage, a Virtual device or the whole collection skips archived catalogs. | [Planned] |
| DAR-F9 | An archived catalog is not counted in the file count and total size of the devices above it. These totals are recalculated when it is archived and when it is restored. | [Planned] |
| DAR-F10 | The statistics history of an archived catalog is kept. New snapshots do not record it. The curves of the devices above it therefore change at the archive date; past points are not rewritten. | [Planned] |
| DAR-F11 | A backup link is hidden from the Backup page while its source or its target is archived. It is not deleted: it comes back with its options and last run once neither is archived. | [Planned] |
| DAR-F12 | A link hidden by `DAR-F11` is left out of the run of several links, of its estimates and of its count of skipped links. The Backup page has no option to show it. | [Planned] |
| DAR-F13 | Archived catalogs are not offered as source or target in the backup link form. | [Planned] |
| DAR-F14 | When the catalog to archive has backup links, a confirmation states how many will be hidden, so the user knows a backup stops being followed. | [Planned] |
| DAR-F15 | Saving, exporting and importing a collection always include archived catalogs, with their content and their archived state. | [Planned] |
| DAR-F16 | The user can archive and restore a Storage together with its catalogs. | [Backlog] |
| DAR-F17 | The user can archive and restore a Virtual device. | [Backlog] |

## Constructional requirements — *how it is built / limits / MUST-NOTs*

| ID | Requirement | Status |
|----|-------------|--------|
| DAR-C1 | Archiving MUST NOT delete or change files on disk, catalog content, metadata, checksums, tags or statistics history. | [Planned] |
| DAR-C2 | The state is stored on the **device** (one new column of the `device` table), not on the catalog, so that Storage and Virtual devices can use it later. For a Catalog, all device rows naming the same catalog hold the same value (`DAR-F3`). | [Planned] |
| DAR-C3 | The column is added by a **new versioned migration, 3.1 to 3.2**. The 3.0 and 3.1 migrations are frozen and MUST NOT change. Every existing device starts as not archived. | [Planned] |
| DAR-C4 | In Memory mode the state is a new last column of the device file. A file without it reads as not archived. | [Planned] |
| DAR-C5 | Archived catalogs MUST NOT be removed from the shared device-tree and sub-device lists for every caller. Export, and moving a device to another group, need the complete list; leaving them out is the choice of each caller. | [Planned] |
| DAR-C6 | SQL and domain operations are in `core/`, none in `qt_quick/`. | [Planned] |
| DAR-C7 | K2 is not changed. The new column and the K2 behaviour it would need are logged in `SpecK2Divergence.md` when this is implemented. | [Planned] |
| DAR-C8 | The device context menu labels are exactly `Archive` and `Restore` (approved by the maintainer on 2026-12-29), translated in all languages in the same job. Both are **verbs**: the existing translations of `Archive` are the noun naming the K2 link type (German *Archiv*, French *Archive*) and MUST NOT be reused. | [Planned] |

---

## Open, not authorised

| Item | Detail |
|------|--------|
| User-visible texts | `Show archived` is approved (`SEL-C17`). Not approved yet: the confirmation of `DAR-F14`. The wording must not be confused with *Catalog Archive*, which moves files. |
| `core/` changes | The methods to add or change are to be listed and approved before any code. |
| The option of `DAR-F4` | On the Selection page it is `Show archived`, in the display options menu of `SpecSelection.md` (`SEL-F12`, `SEL-F15`, #223). To decide: whether the Devices page follows the same option. |
| Archiving the selected catalog | Which device becomes selected when the current one is archived and hidden. |
| Search history | What restoring a past search does when its device is now archived. |
| Updating an archived catalog directly | Whether *Update* and *Edit* stay available on it. |
| Storage (`DAR-F16`) | What happens, when a Storage is restored, to catalogs that were already archived before it; and whether its space still counts above it. |
| Virtual device (`DAR-F17`) | Its catalogs may also belong to other groups: whether they are archived with it. |

---

## Known limits

- **Older versions.** Katalog 3.1 does not know the archived state. In Memory
  mode, it drops the state when it saves the device file, and every catalog is
  current again.

---

## Manual test charter

Run in Memory and File modes, and Hosted when available.

- **DAR-O1 / F1 / F4** — Archive a catalog: it leaves the Selection and Devices pages, in every view. Turn the option on: it is shown dimmed. Restore it: it is back as before.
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
- **DAR-C6 / C7** — Review the diff: no SQL in `qt_quick/`, no change in `qt_widgets/`.
- **DAR-C8** — The menu shows `Archive` on a current catalog and `Restore` on an archived one, translated in each language.
- **DAR-F16 / F17** — Backlog, not testable yet.
