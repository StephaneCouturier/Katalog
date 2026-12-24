---
id: SpecDeviceDuplicate
title: DEVICE Duplicate
description: Specification for duplicating a Catalog or a Storage device in Katalog 3, without rescanning
---

# DEVICE Duplicate

![Status](https://img.shields.io/badge/Status-Approved-brightgreen) ![Implementation](https://img.shields.io/badge/Implementation-complete-brightgreen) ![K3](https://img.shields.io/badge/K3-3.1-blue)

## Context

Requested by the maintainer on 2026-12-24 (#844), to help with testing and
screenshots: duplicate a device of the collection. The first phase covers one
Catalog, and one Storage without its catalogs. Copying a hierarchy may follow.

> **Approved** by the maintainer on 2026-12-24, including the new `core/` method
> (`DDU-C5`) and the exact texts (`DDU-C6`). IDs are permanent: never renumbered or reused.
>
> Accepted by the maintainer for the next release on 2026-12-24. Hosted mode was
> not tested.

## Scope at a glance

| | |
|---|---|
| **In scope** | Duplicating one Catalog with its content; duplicating one Storage without its catalogs; K3, in Memory, File and Hosted modes |
| **Out of scope** | Copying files on disk; duplicating into another collection (Collection Import does that); K2 |
| **Later** | Virtual devices and hierarchies (`DDU-F12`, `DDU-F13`) |

---

## Operational requirements — *why / for whom*

| ID | Requirement | Status |
|----|-------------|--------|
| DDU-O1 | A user obtains a second, similar device in the collection, for example for tests or screenshots, without creating and scanning it again. A duplicated catalog may also be moved under another device, "as a catalog snapshot for later comparison" (the maintainer, 2026-12-24); no feature is added for that use. | [Implemented] |

## Functional requirements — *what the system does*

| ID | Requirement | Status |
|----|-------------|--------|
| DDU-F1 | The user can duplicate a single **Catalog** device. | [Implemented] |
| DDU-F2 | The user can duplicate a single **Storage** device. Its catalogs are not duplicated. | [Implemented] |
| DDU-F3 | A **Duplicate** entry follows *Edit* in the Devices context menu (cards and Table, `DVP-F6`), for Catalog and Storage devices of the Physical group. It is not shown for Virtual devices, nor in the Virtual group, where a row is an assignment of an existing catalog or storage, or a generated catalog. It runs without a confirmation dialog. | [Implemented] |
| DDU-F4 | The copy of a Catalog is added under the same storage as the original. The copy of a Storage has the same parent as the original. Either copy keeps the original's group, and editing, updating or deleting one device leaves the other unchanged. | [Implemented] |
| DDU-F5 | The copy is named `<name> (2)`, or `(3)`, `(4)`… the first name not used by any device of the collection. For a Storage this replaces the `Storage_<number>` name of `STI-F7`. | [Implemented] |
| DDU-F6 | A Catalog copy has the original's source path, content options, exclusions, comment, totals, active status and last update date. | [Implemented] |
| DDU-F7 | A Catalog copy has the original's content: files, with their metadata and checksums, and folders. Nothing is scanned, so it works with the drive disconnected. | [Implemented] |
| DDU-F8 | A Storage copy has the original's path, comment, storage details, chosen picture, active status, last update date, and total and free space. Its file count and size are 0. | [Implemented] |
| DDU-F9 | A Storage copy gets the next free user Storage ID, as any new storage (`STI-F7`), never the original's. | [Implemented] |
| DDU-F10 | Not copied: statistics history, backup links, search history, and assignments to Virtual devices. | [Implemented] |
| DDU-F11 | *Duplicate* is disabled while a catalog creation, a device update, a search or an Explore load runs. | [Implemented] |
| DDU-F12 | The user can duplicate a Virtual device. | [Backlog] |
| DDU-F13 | The user can duplicate a device with its hierarchy (e.g. a Storage with its catalogs). | [Backlog] |
| DDU-F14 | Duplicating a Catalog does not update the totals of its storage, nor of any device above it. See [Known limits](#known-limits). | [Implemented] |
| DDU-F15 | The busy state is visible before the copy of a catalog starts. | [Implemented] |
| DDU-F16 | If the copy fails, an error is shown and nothing of the copy remains, neither rows nor files. | [Implemented] |
| DDU-F17 | Duplicating a Storage does not update the totals or the space figures of the devices above it. The copy is counted at their next recalculation. | [Implemented] |

## Constructional requirements — *how it is built / limits / MUST-NOTs*

| ID | Requirement | Status |
|----|-------------|--------|
| DDU-C1 | The copy has its own `device_id`, and its own `catalog_id` or `storage_id`. Its `device_external_id` names that new row (`STI-C2`), never the original's. | [Implemented] |
| DDU-C2 | In Memory mode, catalog content is not preloaded: it is loaded from the original's `.idx` and `.folders.idx` files first, and the copy is written to its own two files. The original's files are not modified. | [Implemented] |
| DDU-C3 | The copied file rows carry the copy's name in `file_catalog`, as after a rename (`STI-F14`). | [Implemented] |
| DDU-C4 | No schema change, no migration and no new persisted setting. | [Implemented] |
| DDU-C5 | SQL and domain operations are in `core/`, none in `qt_quick/`. One `core/` method is added: `Collection::duplicateDevice(int deviceId)` (approved 2026-12-24). | [Implemented] |
| DDU-C6 | The only new user-visible texts are the menu label `Duplicate`, reusing the wording and translations of the Backup page's *Duplicate*, and the error text of `DDU-F16`, `Failed to duplicate device.` (both approved 2026-12-24). | [Implemented] |

---

## Known limits

Facts about the existing behaviour, not requirements.

- **Totals after a later update.** A storage's totals are the sum of all its
  catalogs. While the copy is still under the original's storage, the next
  recalculation counts it: updating that storage or one of its catalogs, or
  moving a catalog in or out. Moving the copy to another storage recalculates
  both, so the original storage is right again. Excluding the copy for good
  would need a stored marker, against `DDU-C4`. *Limit accepted by the
  maintainer on 2026-12-24.*
- **Moving a copy.** A Catalog of the Physical group can only be placed under a
  Storage.
- **Updating a copy.** The copy has the original's source path, so updating it
  rescans that path and replaces the content kept as a snapshot.
- **Memory mode, catalog not loaded yet.** Its index file is read first, which
  takes as long as its first opening in Explore. The busy state is shown, with
  no progress count and no Stop.

---

## Manual test charter

Run in Memory and File modes, and Hosted when available.

- **DDU-O1 / F1 / F6 / F7** — Disconnect the drive of a catalog that has metadata, checksums and exclusions. Duplicate it. The copy shows the same options, exclusions, comment, totals, status and date; Explore and Search find the same files, with the same metadata and checksums.
- **DDU-F2 / F8 / F9** — Duplicate a Storage that has catalogs and a chosen picture. The copy has the same details, picture, last update date and space, no catalog, 0 files, and the next Storage ID.
- **DDU-F3** — The entry follows *Edit* on a card and in Table mode, for a physical Catalog and Storage. It is absent for a Virtual device, an assigned catalog and a Search Results catalog.
- **DDU-F4 / C1 / C2** — The copy of a catalog is under the same storage as the original; the copy of a storage has the same parent. Rename, edit, then delete the copy: the original and its content are intact. Duplicate again and delete the original: the copy is intact. Close and reopen the collection at each step.
- **DDU-F5 / C3** — Duplicate the same device twice: `(2)`, then `(3)`. Search results show the copy's own name as catalog.
- **DDU-F10** — The copy has no statistics history before the duplication, no backup link and no Virtual assignment.
- **DDU-F11** — During an update, a search and an Explore load, the entry is disabled.
- **DDU-F14** — Note the file count and size of the storage and of each device above it, then duplicate one of its catalogs: all are unchanged, also after closing and reopening the collection. Move the copy under another storage: the original storage still shows the noted figures.
- **DDU-F15** — Duplicate a very large catalog: the busy state appears at once.
- **DDU-F16** — In Memory mode, make the collection folder read-only and duplicate: an error is shown; after reopening, no copy and no extra file exist.
- **DDU-F17** — Note the file count, size and space of each device above a storage, then duplicate the storage: all are unchanged, also after closing and reopening the collection.
- **DDU-C4 / C5 / C6** — Review the diff: no schema change, no SQL in `qt_quick/`, no unapproved text.
- **DDU-F12 / F13** — Backlog, not testable yet.
