---
version: "3.1"
---

# TEST Backup

![Status](https://img.shields.io/badge/Status-Ready%20to%20run-blue) ![Spec](https://img.shields.io/badge/Spec-SpecBackup-lightgrey) ![K3](https://img.shields.io/badge/K3-3.1-blue)

Test plan for [SpecBackup](SpecBackup.md).
Conventions common to all test plans are in [Tests](Tests.md).

---

## Before you start

- Use **test files only**, never your own: several cases move files.
- **Two file systems are needed** for the move cases (for example the internal disk and a USB drive): a move within one file system is a simple rename.
- *Results link* means a Results Backup (*Copy files*) or a Results Archive (*Move files*) created from Search results.

---

## Part A — No loss of files

| ID | Verifies | Test |
|----|----------|------|
| BKP-T1 | BKP-F6, BKP-F46 | Move files to another file system. Every file is complete at the target (same size and checksum) and gone from the source. |
| BKP-T2 | BKP-F6, BKP-F46 | **Target fills up during the last bytes of a file.** Run a move to a target a few KB too small for the file, bypassing the space check. The file is **still in the source**, no partial file is left in the target, and the report shows an error. |
| BKP-T3 | BKP-F3, BKP-F32 | Same as BKP-T2 with a copy. The report shows an error, not `Copied`, and no partial file is left in the target. |
| BKP-T4 | BKP-F12, BKP-F46 | Cancel a move while a large file is being transferred. That file is still complete in the source, with no partial file in the target. |
| BKP-T5 | BKP-F42, BKP-C1 | Run a Results Backup and a Results Archive, folder structure kept, where the target already has a file at the same path with a **different size**. The target file is unchanged, the source file stays, and a conflict is reported. |
| BKP-T6 | BKP-F38, BKP-C1 | Run a flat Results Archive of two different files with the same name. Both are in the target, one of them renamed. Nothing is overwritten. |
| BKP-T7 | BKP-F48, BKP-C1, BKP-C3 | Copy, then move, files with the delete-when-done box ticked. The link and its two catalogs are gone, and every file is still on disk. |

## Part B — Duplicate a Results link

| ID | Verifies | Test |
|----|----------|------|
| BKP-T8 | BKP-F22 | *Copy files* with `All files in the same target folder` and the delete-when-done box unticked. Duplicate the link, then preview the duplicate: nothing is left to copy. *(If the Folders choice were lost, every file would be listed again.)* |
| BKP-T9 | BKP-F22 | *Copy files* with `Mirror folder structure exactly (default)` and the delete-when-done box unticked. Duplicate the link, then preview the duplicate: nothing is left to copy. |
| BKP-T10 | BKP-F22 | Duplicate a link that has already run. The name is the original's plus a date and time, the last run is `never`, and the original is unchanged. Nothing starts by itself. |
| BKP-T11 | BKP-F22, BKP-F48 | **Before the first run.** Have a Results link with the delete-when-done box ticked whose first run could not start (target drive unplugged before the run). Duplicate it, plug the drive back in and run the original. Both links and their two catalogs are still there. |
| BKP-T12 | BKP-F22, BKP-F48 | **After a clean run, sequence still going.** With a link as in BKP-T11, not yet run, start *Run listed links* with a longer link after it. When the first one ends, duplicate it while the second runs. At the end of the sequence, both links and their two catalogs are still there. |
| BKP-T13 | BKP-F22 | In File mode and in Memory mode: duplicate a flat link, close and reopen the collection. The duplicate is there and still flat (check as in BKP-T8). |

## Part C — Export a Results link to CSV

| ID | Verifies | Test |
|----|----------|------|
| BKP-T14 | BKP-F26, BKP-F36 | On a Results Backup and a Results Archive with files left to copy or move, choose *Export to CSV*. The file opens from the link in the summary line and lists the same files as the link's preview, with their full source folders. Nothing is copied or moved, and the results catalog keeps its files. |

## Part D — Edit a Results link

| ID | Verifies | Test |
|----|----------|------|
| BKP-T15 | BKP-F24 | Edit a flat Results Backup and save without changing anything, then preview it: nothing is left to copy, and its card is unchanged. |
| BKP-T16 | BKP-F24 | In the form of a Results link, the types are only Results Backup and Results Archive, the source list has only Search Results catalogs, and the target list has every catalog except those. A Catalog link offers the two Catalog types, and neither its source nor its target list has a Search Results catalog. |
| BKP-T20 | BKP-F24, BKP-F38 | The form of a Results link shows Folders and On conflict, with the link's current values, and not Include empty, Strict copy, Source mode or the `EXPORT` path. Change Folders, save, and open Edit again: the new choice is kept. The form of a Catalog link shows Include empty, Strict copy and Source mode as before. |
| BKP-T21 | BKP-C21 | Open a collection last used with 3.0, in File mode and in Memory mode. Its links are all there and run as before. |
| BKP-T17 | BKP-F24, BKP-F48 | With a link as in BKP-T11, not yet run: edit it, save, then run it. The link and its two catalogs are still there. |
| BKP-T18 | SRS-F23 | Edit a Search Results catalog on the Devices page: the source path and its folder button are greyed out. The name can still be changed. |
| BKP-T19 | BKP-C23, BKP-F48 | With a link as in BKP-T11, not yet run: on the Devices page, move its target catalog out of *Search Results* to another virtual device, then run the link. The link and its results catalog are deleted; the moved catalog is still there. |

## Part E — Create a Results link from the form

| ID | Verifies | Test |
|----|----------|------|
| BKP-T22 | BKP-F23 | Create a Results Backup from the form, with a catalog made by *Export to Catalog* as source and one of your own catalogs as target. The link is listed and nothing runs. Press Run: the files are copied, and the link and both catalogs are still there. |
| BKP-T23 | BKP-F23 | In the form for a new link, choose a source, a target and a Catalog type, then switch to a Results type, and back. Each time, the source is cleared and On conflict returns to that type's default: Skip for Results, Rename oldest for Catalog. |
| BKP-T24 | BKP-F23 | Create a Catalog Backup from the form, as before this change. It has the chosen options and runs normally. |

## Part F — Replicate folders on a Results link

| ID | Verifies | Test |
|----|----------|------|
| BKP-T25 | BKP-F11, BKP-C1 | On a Results link that never ran, choose *Replicate folders*, once with each Folders option. The target gets every folder of the results, each with its full path, and no file. Existing files and folders of the target are unchanged. Repeat with the source drive unplugged, and in Memory mode: same result. |
| BKP-T26 | BKP-F11 | *Replicate folders* on a Catalog link still creates the folders relative to the source catalog, as before. |

---

## Results

| Case | Date | Result |
|------|------|--------|
| BKP-T2 | 2026-12-26 | **FAIL.** Copy job run alone (no interface) on Linux, flat Results Archive settings, target 8 KB too small: 1,048,576 of 1,056,768 bytes written, **source deleted**, reported as moved with no error. |
| BKP-T3 | 2026-12-26 | **FAIL.** Same setup with a copy: incomplete file reported as `Copied`, no error. The source is untouched. |
| BKP-T1 | 2026-12-26 | **PASS.** After the fix, copy job run alone on Linux, one file: same checksum at the target, source gone. |
| BKP-T2 | 2026-12-26 | **PASS** after the fix (`copyFileChunked()` now checks the copy is complete): source kept, no partial file, 1 error reported. |
| BKP-T3 | 2026-12-26 | **PASS** after the fix: 1 error reported, no partial file. |
| BKP-T16, T20, T23 | 2026-12-27 | **PARTIAL PASS.** Real form run alone with made-up devices, no display: types, source clearing, options shown, defaults and values sent on save are right. The device lists and saving to a collection were not tested. |
| BKP-T25, T26 | 2026-12-27 | **PARTIAL PASS.** Folder creation run alone on throwaway folders: full paths for a Results link (a Windows `C:` becomes `C`), relative paths for a Catalog link, an existing file kept, a second run creates nothing. The menu action and Memory mode were not tested. |

The other cases have not been run.

## Coverage

This plan covers file safety and Duplicate, Export to CSV, Edit, creation and Replicate folders of Results links (issue #840) only. The other `BKP` requirements have no case here yet; their manual checks are in the test charter of [SpecBackup](SpecBackup.md).
