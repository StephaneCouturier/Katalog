---
id: SpecK2Divergence
title: K2 Divergence — What K2 Would Need to Align Back With K3
description: Decision to stop K2 support, and the log of database and major UI differences that would have to be closed to bring K2 back in line with K3
---

# K2 DIVERGENCE — WHAT K2 WOULD NEED TO ALIGN BACK WITH K3

## Decision

**K2 support stops (decided by the maintainer 2026-12-22).** From now on, K3 is the only
version developed. K2 is no longer changed to follow K3, and K2 alignment is not asked
about when a K3 change is made.

**Rationale.** K3 3.0 is released and no blocking or major bug has been reported against
it. No user is known to have a reason to stay on K2.

**Backup plan.** In case a reason to bring K2 back appears, the differences that would
have to be closed are logged on this page. The log is kept at least until the next
release (3.1); the maintainer may stop it then.

## Constructional requirements

| ID | Requirement | Status |
|----|-------------|--------|
| K2R-C1 | Katalog 2 is fully removed from the repository: code, build option, packaging, translation dependency and `core/` code used only by it. Opening 2.12 collections MUST keep working, and no Katalog 3 translation may be lost. Approved by the user 2026-12-29, for 3.2. | [Backlog] |

## What is logged

Only what would block or confuse a K2 user of a collection that K3 has used:

1. **Database differences** — schema changes, new stored values, new parameter rows.
   These come first: K2 must read and write the same collection safely before any UI
   alignment matters.
2. **Major UX/UI divergences** — a feature, label or behaviour that K2 shows differently
   or lacks, where a user switching between the two would be misled.

Small visual differences are not logged. Each entry names the spec rows concerned and
what K2 would need.

`core/` is shared: a `core/` change reaches K2 with no K2 work, so it is logged only when
K2's UI must also change to use it correctly.

---

## Database differences

| Date | Difference | Spec | What K2 would need |
|------|------------|------|--------------------|
| 2026-12-22 | New link type value `ResultsCopy` in `device_mapping.mapping_type` (no schema change). K2 lists such links with the raw value as type, cannot run them (the source has an empty path, which counts as inactive), and its Edit form can change their type or catalogs. | `BKP-F32`, `BKP-F36` | Show the label *Results Backup*; disable Invert for this type, as K3 does (since 2026-12-27 K3 allows Edit, with restricted choices, Duplicate, and Replicate folders keeping each folder's full path, `BKP-F24`, `BKP-F22`, `BKP-F11`). |
| 2026-12-22 | New `parameter` row `search_results_device_id` (`parameter_type = 'collection'`). K2's *Export to Catalog* already uses it through `core/`. (`results_copy_device_id` is no longer written: Results Backup targets go under *Search Results*.) | `SRS-C8` | Nothing. |
| 2026-12-22 | Generated catalog names: K3 names the results catalog `Search Results_<datetime>`; K2 still names it `search_results_<datetime>` (translated `search_results`). | `BKP-F37` | Use `tr("Search Results")` in K2's *Export to Catalog*. |
| 2026-12-22 | New link type value `ResultsArchive` in `device_mapping.mapping_type` (no schema change). K2 lists it with the raw value and treats it as a backup; it cannot run it (source with an empty path, inactive). | `BKP-F46` | Show the label *Results Archive* and treat it as an archive link; restrict its menu as for `ResultsCopy`. |
| 2026-12-22 | **Schema 3.1:** new text column `device_mapping.mapping_target_structure` (`Mirror` by default, or `SameFolder`) holding the folder layout of results links, added by the 3.1 migration (decided 2026-12-27, replaces the unreleased `mapping_flat`). Memory mode: field 12 in `device_mapping.csv`. A K2 built from the current tree gets the migration and the column through `core/`; its raw mapping insert (`mainwindow_tab_backup.cpp`) leaves the column at its default, which is correct for the Catalog Backup / Catalog Archive links it creates. | `BKP-F38`, `BKP-C21`, `SpecVersions.md` | Nothing for the schema. K2 never creates results links; if it ever ported *Copy files* / *Move files*, it would need the options dialog (`SRS-F19`). |
| 2026-12-27 | **Schema 3.1:** new text column `catalog.catalog_source_type` (`Folder` by default, or `SearchResults`), added by the 3.1 migration. Memory mode: `.idx` header line `<catalogSourceType>`. Results catalogs now have an empty device path; the migration empties the former `EXPORT`. K2's *Export to Catalog* still writes `EXPORT` in the path and does not set the type, so in a File or Hosted collection its results catalogs are stored as `Folder` and K3 does not recognise them. K2 recognises results catalogs only by the path `EXPORT`, so for those with an empty path it offers *Unassign* instead of *Delete*. | `SRS-C10`, `SpecVersions.md` | Set the source type and an empty path in K2's *Export to Catalog* (`mainwindow_tab_search_ui.cpp`), and replace its tests on the path `EXPORT` (`mainwindow_tab_device_ui.cpp`, `mainwindow_tab_explore.cpp`). |
| 2026-12-29 | **Schema 3.2:** new column `device.device_archived` (0 by default, 1 = archived), added by the 3.2 migration. Memory mode: last column of the device file. A K2 built from the current tree gets both through `core/`, but shows archived devices as current. | `DAR-C2`, `DAR-C4` | Hide, skip and protect archived devices as K3 does, with *Archive* and *Restore* actions. |

## Major UX/UI divergences

| Date | Difference | Spec | What K2 would need |
|------|------------|------|--------------------|
| 2026-12-22 | Link type labels renamed in K3: *Backup* → *Catalog Backup*, *Archive* → *Catalog Archive*, plus *Results Backup*. K2 keeps *Backup* / *Archive* in its two link-type combos (`mainwindow_setup.cpp:448-453`, and the `.ui` file). | `BKP-F45` | Use the three labels in both combos. |
| 2026-12-22 | Status bar operation names for link runs renamed in K3: *CATALOG BACKUP*, *CATALOG ARCHIVE*, *RESULTS BACKUP*. K2 keeps *BACKUP* / *ARCHIVE* in its status bar and run summary title (`mainwindow_tab_backup.cpp`). | `BKP-F45`, `SpecProgressReport.md` | Use the three labels as operation names. |
| 2026-12-22 | *Copy files* and *Move files* batch options on search results (create a Results Backup / Results Archive link and run it), with their options dialog (folder layout, delete when done) and the automatic deletion after a clean first run. K2 has no equivalent. | `SRS-F12`, `SRS-F18`, `SRS-F19`, `BKP-F38`, `BKP-F48` | Port the batch options, or accept the gap. |
| 2026-12-22 | Generated catalogs (Search Results, Results Backup targets) offer *Delete*, never *Unassign*, on the K3 Devices page. K2 offers Unassign for a Results Backup target catalog. | `SRS-F16` | Same rule in K2's device context menu. |
| 2026-12-24 | The K3 Devices context menu offers *Duplicate* for a physical Catalog or Storage. K2 has no equivalent. | `DDU-F3` | Add the menu entry and the error message; the `core/` method is shared. |
| 2026-12-26 | The K3 Devices page has a third display mode, *Gallery* (large picture cards), stored per collection in the `.ini` key `Devices/DisplayAsGallery`. K2 has only its table and ignores the key. | `DVP-F36`, `DVP-C31` | Nothing for the key. Port the display, or accept the gap. |
| 2026-12-27 | The strict copy checkbox of a Catalog link reads `Keep multiple occurrences of the same file (name & size)` in K3. K2 keeps its own text. The behaviour is the same. | `BKP-F4`, `BKP-F24` | Use the K3 text. |
| 2026-12-27 | The K3 link form can also create Results Backup and Results Archive links, and adapts its pickers and options to the type. K2's form creates only Backup and Archive links. | `BKP-F23`, `BKP-F24` | Port the four types and their rules, or accept the gap. |
| 2026-12-29 | The K3 Selection page has a display options menu that can list active or inactive devices only, and hide catalogs, stored application-wide in the `.ini` keys `Selection/ShowActiveOnly`, `Selection/ShowInactiveOnly` and `Selection/HideCatalogs`. K2 has no equivalent and ignores the keys. | `SEL-F12`, `SEL-F13`, `SEL-F19` | Nothing for the keys. Port the options, or accept the gap. |
