---
version: "3.1"
---
# Search results
![3.1](https://img.shields.io/badge/Version-3.1-blue)

## Summary
This page describes the **Results** page, which opens to the right of the [Search](Search) page when a search runs:
* the [summary](#summary-line) of what was found,
* the [list of results](#results-list), sorted and navigated with the mouse or the keyboard,
* the [selection](#select-results) of some of the results,
* the [filters](#filters) that narrow the list without searching again,
* the [context menu](#file-context-menu) of a file,
* the [actions on the results](#batch-process), all or selected: export, copy, move, open with an application, checksums, metadata, trash and delete.

![Results page: summary line, list of files found, filters at the bottom](/img/searchresults_01_overview.png)

## Summary line {#summary-line}
The top of the page shows:
* the device that was searched (for example *Physical Group / Photo Drive*),
* the number of results: files, folders, duplicates or differences found,
* the total size of the files found, their smallest and largest size, and the range of their dates.

When the device of a file is not available (disconnected, or its path changed), opening the file or its folder is refused and a short message appears at the bottom of the window: *The device is not active. It may be disconnected, or its path may have changed.*

When the device is available but the file or folder is no longer there (for instance the catalog needs an update), opening it is refused as well and the message is *File not found or could not be read* or *Folder not found.*

## Results list {#results-list}

### Columns
| Column | Content |
|--------|---------|
| *Name* | File name, with an icon for its type. |
| *Size* | File size. |
| *Date* | Last modification date. |
| *Folder* | Folder containing the file. |
| *Catalog Name* | Catalog the file belongs to. |
| *File Type*, *MIME Type* | Type of the file. |
| *Width*, *Height* | Dimensions, for images and videos. |
| *Duration* | Duration, for audio and video files. |
| *Artist*, *Album*, *Title* | For audio files. |
| *Checksum (SHA256)*, *Checksum Date* | Checksum of the file, and when it was calculated. |

The metadata and checksum columns are filled only for catalogs created with these options (see [Create](Create)).<br/>
When the search lists **folders only** (see [Folder criteria](Search#folder-criteria)), the *Name*, *Size* and *Date* columns are not shown, and each row is a folder.

### Using the list
* **Click** a row to open the file with its default application.
* **Right-click** a row (or press and hold) to open its [context menu](#file-context-menu).
* **Click a column title** to sort by that column; click again to reverse the order. The sort is kept for the next searches.
* **Drag** the line between two column titles to change a column width; **double-click** it to fit the column to its content. The widths of *Name*, *Folder* and *Catalog Name* are kept.

### Selecting results {#select-results}
*Select*, at the top of the page, turns the selection mode on and off. Use it to run an [action](#batch-process) on some of the results only.

| In the mode | Effect |
|-------------|--------|
| **Click** a row, or `Enter` | Ticks or unticks it, instead of opening the file. |
| **Right-click** a row | Opens the [context menu](#file-context-menu) as usual, for example to open the file. |
| *All* | Ticks all the rows shown by the [filters](#filters), in addition to those already ticked. |
| *None* | Unticks everything, including the rows hidden by a filter. |

* **Number selected:** shown under the summary line, with *All* and *None*.
* **Pause and resume:** turn *Select* off to open files with a click, then on again to continue. The ticked results are kept; *None* stays available, *All* is only shown in the mode.
* **What keeps the selection:** sorting, filtering and running an action. Only the [files gone](#files-gone) after the action leave it.
* **What clears it:** *None*, or a new search, which also turns the mode off.

### Keyboard {#keyboard}
After a search, or after clicking a row, the list can be used with the keyboard. After a search no row is selected yet: `↓` selects the first one.

| Key | Action |
|-----|--------|
| `↑` `↓` | Previous or next row. |
| `Page Up` `Page Down` | One page up or down. |
| `Home` `End` | First or last row. |
| `Enter` | Opens the file, as a click does. In the [selection mode](#select-results), ticks or unticks the row. |
| `Menu` or `Shift+F10` | Opens the context menu of the row. |
| `Ctrl+E` (`Cmd+E` on macOS) | *Explore folder* on the row. |
| `←` `→` | Scrolls the list horizontally. |
| Typing letters | Goes to the next row whose name starts with the typed text. |

## Filters {#filters}

![Filters at the bottom of the Results page: quick filter and catalogs list](/img/searchresults_02_filters.png)

The bar at the bottom of the page narrows the list **without running the search again**:
* *Search...*: shows only the files whose **name** contains the typed text, as it is typed, whatever the case.
* *Catalogs with results*: lists the catalogs where results were found. All of them are ticked at first; untick a catalog to hide its results. *All* ticks every catalog; *None* unticks them all, so no result is shown until a catalog is ticked again. The button shows the number of ticked catalogs.

Both filters apply together. When a new search ends, the text is cleared and every catalog is ticked again.

**Selected results hidden by a filter** stay selected. Their number is shown next to the text field, for example *2 selected result(s) are hidden*.

## Context menu {#file-context-menu}

![Context menu of a file in the results](/img/searchresults_03_context_menu.png)

Right-clicking a row opens a menu that starts with the file name:

| Item | Action |
|------|--------|
| *Open file* | Opens the file with its default application. |
| *Open folder* | Opens the folder of the file in the file manager. |
| *Explore folder* | Opens the folder in the [Explore](Explore) page, inside its catalog. Explore then fills the window. *Close* (or `Esc`) on Explore comes back to the same results. Shortcut: `Ctrl+E` (`Cmd+E` on macOS) on the selected result. Not available for a search in a connected drive. |
| *Show extended metadata (JSON)* | Shows all the metadata stored for the file, as a table, with *Copy JSON*. |
| *Copy file name without extension* | Copies `report_2025` from `/home/username/Documents/report_2025.pdf`. |
| *Copy file name with extension* | Copies `report_2025.pdf`. |
| *Copy folder path* | Copies `/home/username/Documents`. |
| *Copy file absolute path* | Copies `/home/username/Documents/report_2025.pdf`. |
| *Calculate Checksum (SHA-256)* | Calculates the checksum of the file and saves it. Shown when the file has no checksum yet. |
| *Copy Checksum* | Copies the saved checksum. Shown when the file has one. |
| *Verify Checksum (SHA-256)* | Calculates the checksum again and compares it with the saved one. If they differ, the two values are shown, with *Update Checksum* to save the new one. |
| *Calculate Checksum (MD5)* | Calculates the MD5 checksum of the file and shows it, with *Copy to Clipboard*. The MD5 checksum is not saved. Shown for every file. |
| *Move to Trash* | Moves the file to the trash of the system. |
| *Delete file* | Deletes the file **permanently**, after confirmation. Available only when *Authorize actions that delete files (no recovery)* is enabled in the [Settings](Settings#behavior). |

When the results are folders, the items about a file name are shown but disabled, and so are *Move to Trash* and *Delete file*: to remove a folder, open it with *Open folder* and delete it in the file manager.

A file moved to the trash or deleted also leaves its catalog and the results, see [Files gone](#files-gone).

## Actions on the results {#batch-process}
The list next to *Export* chooses an action, and the button beside it runs it:

| Ticked results | Button | The action applies to |
|----------------|--------|-----------------------|
| **None** | *Run process on all results* | All the results. In the [selection mode](#select-results), the button is disabled until a result is ticked. |
| **One or more** | *Run process on selected results* | The ticked results only, in or out of the selection mode, **including those hidden by a filter**. |

The actions available are:

| Action | Description |
|--------|-------------|
| *Export to CSV* | Saves the results to a CSV file in the collection folder (the home folder in *Hosted* mode); its path is shown when done, and clicking it opens the file. |
| *Export to Catalog* | Saves the results as a new catalog, under a virtual device *Search Results* (see [Devices](Devices)). |
| *Copy files* | Copies the files found to a folder of your choice, see [below](#copy-files). Not available when the results list folders only. |
| *Move files* | Moves the files found to a folder of your choice, see [below](#move-files). Not available when the results list folders only. |
| *Open with* | Opens the files found in one application of your choice, see [below](#open-with). Not available when the results list folders only. |
| *Verify Checksums* | Calculates the checksums of the results and compares them with the saved ones, after confirmation. A report gives the number of files matched, mismatched, newly calculated and in error. |
| *Extract Metadata* | Reads the metadata of the results and saves it, after confirmation. A report gives the number of files updated, skipped and in error. |
| *Move to Trash* | Moves the results to the trash, after confirmation. Not available when the results list folders only. |
| *Delete* | Deletes the results **permanently**, after confirmation. Available only when *Authorize actions that delete files (no recovery)* is enabled in the [Settings](Settings#behavior), and not when the results list folders only. |

### Files gone after an action {#files-gone}
After *Move to Trash*, *Delete*, *Delete file* or *Move files*, the files that are really gone from their folder are removed from:
* **Their catalog:** its number of files and size are updated, and those of the devices above it. There is no need to update the catalog.
* **The results list:** the other ticked results stay ticked.

What does not change:
* **Files that failed** stay in the catalog and in the results.
* **Another catalog listing the same file** keeps it until you update that catalog, unless that result was part of the action too.
* **[Archived](Devices#archive) catalogs** keep listing the file.
* **The update date** of the catalog stays the same.

### Copy files {#copy-files}
Copies the files found, or only the [selected](#select-results) ones, into one folder, from every device that is connected:
1. **Choose the folder.** The picker opens on the last folder used for *Copy files* (the collection folder the first time).
2. **Check the options** (below), then *OK*.
3. **The copy starts** on the [Backup](BackUp#results-copy) page.

| Option | Description |
|--------|-------------|
| *Folders*: *Mirror folder structure exactly (default)* | Full path kept: `/media/USB/a.jpg` → `<folder>/media/USB/a.jpg` |
| *Folders*: *All files in the same target folder* | All files in the folder itself; a name already taken gets the date: `a_20240512-143000.jpg` |
| *Delete the link and its two catalogs when done* (ticked by default) | Once all files are copied, the link and its catalogs are deleted. Files are kept. Unticked, the link stays on the Backup page. |

![Copy files dialog: number of results, target folder and the two options](/img/searchresults_04_copy_files.png)

* **Nothing is overwritten** in the chosen folder.
* **Cancel** at any step creates nothing.
* **Report:** the [Backup report](BackUp#run) lists each file copied, and each file not copied with the reason (device not connected, file moved or deleted since the search).
* **Behind the scenes**, Katalog creates a *Results Backup* link and two catalogs under the *Search Results* device (see [Results links](BackUp#results-copy)).

### Move files {#move-files}
Same as *Copy files*, but the files are **moved**: each file leaves its source once copied. Katalog creates a *Results Archive* link.
* **At the end of the move**, even if it was stopped, the files moved leave their original catalogs and the results, see [Files gone](#files-gone).
* **If you resume a stopped move** after restarting Katalog or opening another collection, the original catalogs are left unchanged: update them.

### Open with {#open-with}
Opens the files found, or only the [selected](#select-results) ones, at once in one application, for example to convert `.wav` files with SoundConverter or to rename files with KRename.

| *Application* | How |
|---------------|-----|
| **Choose the program** | Folder button (*Select the path*). |
| **Type its command** | For example `krename`, followed by options if needed. |
| **Use it again** | Applications already started are in the list, the last one used first. The bin button (*Remove*) takes one off the list. |

* **Several files:** the application must accept several files at once.
* **Files not available** (device not connected, file moved or deleted) are left out, and their number is shown.
* **Update the catalogs afterwards** if the application renamed, converted or moved files: Katalog does not follow what it does.
* **The list of applications** is kept in the [settings file](Settings#app-information).

#### Flatpak version {#open-with-flatpak}
*Open with* is hidden until you allow Katalog to start other applications:
1. **Run this command** in a terminal:
   ```
   flatpak override --user --talk-name=org.freedesktop.Flatpak io.github.stephanecouturier.Katalog
   ```
2. **Restart Katalog.** *Open with* is now in the list of actions.
3. **Type the command** of the application: there is no folder button in this version.

:::note
This permission lets Katalog start **any program** on your computer.
:::

## Development
* See the backlog of [Search development](https://github.com/users/StephaneCouturier/projects/7/views/1?filterQuery=search).
