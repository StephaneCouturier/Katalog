---
version: "3.1"
---
# Backup
![3.1](https://img.shields.io/badge/Version-3.1-blue)

## Summary
This page describes the **Backup** page, where files are copied or moved from one catalog to another, using the data of the catalogs to know what is missing:
* the [concepts](#concepts): links, backup and archive, results backup and archive, conflicts, source mode,
* the [list of links](#links), with their coverage and last run,
* [creating and editing a link](#link-form),
* [preview](#preview) and [run](#run) of a link, or of [all listed links](#run-listed),
* the [other actions](#more-actions) on a link: duplicate, replicate folders, invert, export, delete, LuckyBackup.

![Backup page: list of links with their source, target, difference and last backup](/img/backup_01_overview.png)

## Concepts {#concepts}

### Links
A **link** associates a **source** catalog with a **target** catalog, where its files are backed up. Both are catalogs of the collection (see [Devices](Devices#model)): to back up a folder to an external drive, the folder and the backup folder on the drive each need a catalog first (see [Create](Create)).

Katalog compares the two catalogs to find the files of the source **missing from the target**, then copies or moves them. It needs no external tool.

### Link types {#type}

| Type | Created from | What it does |
|------|--------------|--------------|
| **Catalog Backup** | The [link form](#link-form) | **Copies** the files missing from the target, in the same folders as in the source. The source is never changed. |
| **Catalog Archive** | The [link form](#link-form) | **Moves** the files to the target, to free the source. |
| **Results Backup** | *Copy files* on [Search results](SearchResults#copy-files), or the [link form](#link-form) | **Copies** the files found by a search into one folder. |
| **Results Archive** | *Move files* on [Search results](SearchResults#move-files), or the [link form](#link-form) | **Moves** the files found by a search into one folder. |

For every type:
* a file already in the target is never overwritten (see [conflicts](#conflicts)),
* files of the target that are not in the source are never deleted,
* a moved file leaves its source only once its copy is complete; empty folders stay.

An archive link moves files. To set aside a device that is no longer in use, without moving anything, see [Archiving a device](Devices#archive).

### Results links {#results-copy}
* **Created and started** by *Copy files* or *Move files*, with the options chosen there.
* **Created from the form**: the source is a catalog made by *Export to Catalog* on [Search results](SearchResults#batch-process). Nothing starts until you run the link.
* **Delete when done:** editing or duplicating a link cancels its automatic deletion.
* **Files from several devices:** only the target must be connected. A file that cannot be read is skipped and reported as *Error*.
* **Resume:** run the link again to finish an interrupted copy or move.
* **Renamed files** (with *All files in the same target folder*): reported as *Copied & Renamed* or *Moved & Renamed*.
* **After *Move files***, the files moved leave their original catalogs (see [Files gone](SearchResults#files-gone)). The results catalog still lists them.
* **Original catalogs to update yourself:** when the link was created from the form, or resumed after restarting Katalog or opening another collection.

### Conflicts {#conflicts}
A **conflict** is a file present at the same place in the source and the target, but with a different date, size or checksum. The option *On conflict* of the link decides what happens:

| Situation | *Skip - leave target untouched* | *Rename oldest - rename target, copy source* |
|-----------|------|---------------|
| Source newer than target | conflict reported | target renamed, then source copied |
| Target newer than source | conflict reported | skipped, to protect the newer target |
| Same date, different size | conflict reported | skipped (no clear winner) |
| Source file missing on disk | error | error |

With *Rename oldest*, the old target file is renamed `name_YYYYMMDD-HHmmss.ext` (for example `report_20260225-102559.docx`): the date is inserted before the extension so the file can still be opened. If the copy of the source then fails, the renamed file gets its name back: nothing is lost.<br/>
These renamed files stay on the target and take space: they are cleaned up manually.

### Source mode {#source-mode}
* By default, the list of source files comes from the **catalog**: it works with the source disconnected for the comparison, and the folders excluded from the catalog are not backed up.
* With *Scan source drive directly (requires connected source)*, the source folder is read from the **drive**: every file is included, whatever the catalog and its exclusions. The source must be connected.

### Space on the target {#space}

| Operation | Space needed on the target | Effect on the source |
|-----------|---------------------------|----------------------|
| **Catalog Backup** | All files to copy. | None. |
| **Catalog Archive, same file system** | None: the files are only moved. | Space freed. |
| **Catalog Archive, another file system** | All files to move. | Space freed after each file is deleted. |
| ***Rename oldest*** **conflicts** | The renamed files are kept: one more copy each. | None. |

The [preview](#preview) checks the space available on the target and warns when it is insufficient or low (less than 512 MB left after the operation). A run is checked again before it starts: with insufficient space it is refused, and the message gives the space required, available and missing. When the space of the target cannot be read (network or virtual drives), there is no check.

## List of links {#links}
The page lists the links as cards.

**Hidden links**: a link is hidden, and does not run, while its source or its target is an [archived device](Devices#archive). It comes back unchanged once the device is restored.

### Filters
| Filter | Effect |
|--------|--------|
| *Type* | *All*, *Catalog Backup*, *Catalog Archive*, *Results Backup* or *Results Archive*. |
| *Filter* | *All* links, or only those where the device selected on the [Selection](Selection) page is the *Source* or the *Target*. |

A line above the cards gives, for the selected device, the number of links, the size of their sources and, for backups, the percentage **covered**: how much of the sources is already in the targets.

### Cards
Each card shows:
* the link name and its type,
* the **Source** and **Target** catalogs, with their size and number of files,
* *Diff* for a backup: what the target is missing, or *Up to date*; *To move* for an archive: what is still in the source, or *Nothing to move*,
* *Last backup* or *Last archive*: date and size of the last run, or *never*,
* the buttons *Run Backup* / *Run Archive*, *Preview Backup* / *Preview Archive*, and *More actions*.

When there is no link yet, the page says so and *Add* creates the first one.

## Creating or editing a link {#link-form}
*Add* in the page toolbar opens the *Add Link* form; *Edit* in *More actions* opens the same form, *Edit Link*, for an existing link.

![Add Link form](/img/backup_02_link_form.png)

| Field | Description |
|-------|-------------|
| *Type* | One of the four [link types](#type). When editing, a catalog link stays a catalog link, and a results link stays a results link. |
| *Source catalog* | The catalog whose files are copied or moved. For a results link, only the catalogs made from search results are offered; for a catalog link, all the others. Its path is shown below the selection, except for search results. |
| *Target catalog* | The catalog where they are written. Its path is shown below the selection. |
| *Name* | Name of the link. The button beside it (*Auto-generate name*) makes `<source> -> <target>`. |
| *Folders* (catalog links) | *Include empty* (ticked by default): folders that hold nothing, no file and no subfolder, are recreated on the target too. Unticked, only folders that hold something are created. It never removes a folder already on the target. |
| *Folders* (results links) | *Mirror folder structure exactly (default)* or *All files in the same target folder*, see [Copy files](SearchResults#copy-files). |
| *Strict copy* (catalog links) | *Keep multiple occurrences of the same file (name & size)*: every file is copied to its own place, even if the same file is already somewhere else in the target. Unticked, a file is skipped when a file with the same name and size is already anywhere in the target: no duplicates. Always off for an archive. |
| *On conflict* | See [conflicts](#conflicts). |
| *Source mode* (catalog links) | See [source mode](#source-mode). |

*Save* creates or updates the link; *Cancel* closes the form. A message at the top of the form says what is missing.

## Preview {#preview}
*Preview Backup* / *Preview Archive* computes what a run would do, **without copying anything**. When *Update catalogs* is ticked, both catalogs are updated first. The result opens on its own page:
* a summary: files to copy or move, conflicts, files already in the target, and a warning when the source or the target is offline,
* the [space check](#space) of the target,
* the list of files, with their *Status* (*Copy*, *Move* or *Conflict*), *File Name*, *Path* and *Size*,
* *Export to CSV* saves the list in the collection folder (the home folder in *Hosted* mode), and shows the file path; clicking it opens the file.

![Backup preview: summary, space check and list of files](/img/backup_03_preview.png)

## Run {#run}
*Run Backup* / *Run Archive* starts the link. It needs both the source and the target to be available.

* With *Update catalogs* ticked (recommended), both catalogs are updated **before** the comparison, so the backup works on current data. After a run that was not cancelled, the target is updated again (and the source too, for an archive), so the catalogs show the result.
* While it runs, the card shows the progress, the file being copied, the speed and the time left (*ETA*). *Pause* suspends it after the current file, *Resume* continues, *Cancel* stops it: a file being copied is removed from the target, so no partial file is left.
* At the end, a line at the top of the page gives the result: files copied or moved, archived & copied (*Rename oldest*), conflicts and errors. *Last backup* is updated on the card.
* *Report*, on that line, opens the list of the files of the run, one row per file with its status (*Copied*, *Moved*, *Archived & Copied*, *Copied & Renamed*, *Moved & Renamed*, *Conflict*, *Error*), name, path and size, and the totals. It is the report of the last run (of the last link, after *Run listed links*); it is kept until the next run or until Katalog is closed.

### Run listed links {#run-listed}
*Run listed links* runs **the links listed on the page**, one after another, so a set of backups can be started at once and left to finish.
* The filters decide what runs: to run another set, change the filters first.
* Only links whose source **and** target are available run; the others are skipped.
* A confirmation comes first: the number of links that will run, the volume of the archives (an upper bound) and of the backups (approximate), and the number of links skipped. These are estimates from the catalog totals; for an exact figure, use *Preview* on a link.
* Each link runs as if started from its own card, including *Update catalogs*.
* *Cancel* stops the **whole** run: the links still waiting are not started. *Pause* and *Resume* act on the link running.

## More actions {#more-actions}

| Action | Description |
|--------|-------------|
| *Edit* | Opens the link in the [form](#link-form). |
| *Duplicate* | Creates a new link with the same settings, to adapt it. |
| *Replicate folders* | Creates the folder structure of the source on the target, without the files. The result gives the folders created, already existing, and errors. For a results link, each folder of the results is created with its full path, whatever its *Folders* option, and only the target must be connected. |
| *Invert (swap source and target)* | Swaps the source and the target, for example to restore. When the name contains an arrow, its two halves are swapped too. Not available for results links. |
| *Export to CSV* | Computes the preview of this link, then saves its list of files in a CSV file in the collection folder (the home folder in *Hosted* mode), and shows the file path; clicking it opens the file. |
| *Delete* | Deletes the link, after confirmation. No file is touched, on the source or the target. |

### LuckyBackup profile {#luckybackup}
*LuckyBackup* in the page toolbar creates a [LuckyBackup](https://luckybackup.sourceforge.net) profile from the **links listed** on the page: each link becomes a task. The profile is saved in `~/.luckyBackup/profiles/`. See [LuckyBackup profile](development/SpecBackupLuckyBackupProfile).

## Development
Some ideas of developments for this screen:

### Future Features
- [ ] Snapshot management
- [ ] Exclude/include patterns
- [ ] Scheduling (cron/systemd/Task Scheduler)
- [ ] Restore functionality
- [ ] Compression options
- [ ] Remote backups (ssh)

### Future conflict modes

| Mode | Behaviour |
|------|-----------|
| **Overwrite** | Source always wins — overwrites the target silently. For users who want the source to be authoritative regardless of date. |
| **Rename always** | Always renames the target and copies the source, even when the target is newer — aggressive, explicit archiving. |

### Future Options

- **Archive source cleanup**: opt-in option to delete empty folders left behind in the source after an Archive (move) operation.
- **Delete mode**: opt-in option to remove target files absent from source.
- **Checksum comparison**: detect content changes even when name/size/date match.
- **Scheduled/automated backup**: run on timer or on catalog update.
- **Backup history**: log of past backup runs with dates and statistics.

### Future Features for Disk Space
- **Per-link minimum free space setting**: user-configurable floor (e.g., always keep 5 GB free).
- **In-flight space exhaustion early abort**: detect ENOSPC errors during copy and stop immediately rather than continuing to fail file after file.
- **Post-archive source verification**: confirm actual source space was freed after Archive completes.
- **Space trend display**: show target space over time in the Statistics tab.
- **Archived file cleanup tool**: list and bulk-delete `stem_YYYYMMDD-HHmmss.ext` files produced by RenameOldest mode.

* For more, see the backlog of [BackUp development](https://github.com/users/StephaneCouturier/projects/7/views/1?filterQuery=BackUp).
