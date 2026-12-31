---
version: "3.1"
---
# Explore
![3.1](https://img.shields.io/badge/Version-3.1-blue)

## Summary
This page describes the **Explore** page, which shows the content of **one catalog** as a folder tree and a file list, **even when its device is not connected**:
* the [folder tree](#folder-tree) of the catalog, on the left,
* the [file list](#file-list) of the selected folder, on the right, with the size of each subfolder,
* the [context menu](#file-context-menu) of a file or a folder,
* [tagging a folder](#tag-folder) of the tree.

![Explore page: folder tree on the left, file list of the selected folder on the right](/img/explore_01_overview.png)

## Opening a catalog {#opening}
A catalog is opened in Explore with *Explore*, in the context menu of a catalog:
* on the [Selection](Selection#context-menu) page: the catalog is also selected,
* on the [Devices](Devices) page,
* from a search result, with *Explore folder* (see [Search results](SearchResults#file-context-menu)): Explore opens directly on the folder of the file.

An [archived](Devices#archive) catalog can be explored too: show it first with *Show archived*, in the [display options](Selection#display-options) of the Selection page.

While the Explore page is open, clicking a card on the [Selection](Selection) page can change the catalog shown:
* **Catalog**: opens it in Explore.
* **Storage with a single catalog**: opens that catalog; the storage stays selected. Archived catalogs do not count.
* **Any other device** (storage with several catalogs or none, virtual device): Explore keeps what it shows.

In *Memory* mode, a catalog's files are first loaded into memory. For a large catalog this can take a while: the progress is shown in the activity panel at the bottom of the window, and *Stop* cancels the load (Explore then keeps showing the previous catalog). Opening another catalog during a load replaces it. A catalog already loaded opens at once.

*Explore* in the drawer shows the page again with the last catalog explored since Katalog was started.<br/>
*Close* (or `Esc`) closes the page. When it was opened from a search result, it goes back to the same results.

## Folder tree {#folder-tree}
The left panel shows the number of folders of the catalog and its **total size**, then the tree of its folders.<br/>
Drag the line between the tree and the file list to make the tree wider or narrower; the width is kept for the next time.

When a catalog is opened, the tree shows the catalog folder and the first two levels of folders below it; deeper levels start folded.<br/>
A folder that contains subfolders has an arrow: click it to fold or unfold that branch.<br/>
Click a folder to list its content in the file list.

Four buttons above the tree change how much of the tree is shown at once:

| Button | Effect |
|--------|--------|
| *Collapse one level* | Folds the deepest level currently shown. |
| *Expand one level* | Unfolds one more level. |
| *Collapse all* | Folds everything back to the catalog folder. |
| *Expand all* | Unfolds every folder of the catalog. |

A button is greyed out when there is nothing left to fold or unfold.<br/>
Opening a subfolder from the file list unfolds its branch, so the selected folder is always visible in the tree.<br/>
The folded and unfolded branches are not kept: the tree starts again from the first two levels each time a catalog is opened.

### Tag this folder {#tag-folder}
**Right-click** a folder of the tree (or press and hold) to open its menu, with one entry: *Tag this folder*.<br/>
It opens the [Tags](Tags) page over the whole Explore page, with the path of that folder already filled in; choose the tag and confirm there. The folder selected in the tree and the file list do not change.<br/>
*Close* (or `Esc`) on Tags then comes back to the same Explore page and folder.

## File list {#file-list}
The top of the file list shows the path of the selected folder, and the display options:

| Option | Effect |
|--------|--------|
| *Display folders* | Lists the subfolders together with the files. |
| *and all subfolders* | Lists the content of all the subfolders, at any depth. Available with *Display folders*. |
| *Order folders first* | Sorts the list with the folders first, then the files. Available with *Display folders*. |

Below, *Number of Files* and *Total Size* give the files **directly** in the selected folder, without its subfolders.

### Folder sizes
Each folder listed shows, in the *Size* column, the total size of **everything it contains**, at any depth. A folder with no file shows a size of 0.<br/>
The biggest folders can then be found without connecting the device.

The same folder can show two different figures: its size in the list of its parent folder (everything it contains), and its *Total Size* once it is selected (only the files directly in it).<br/>
With *and all subfolders*, a folder is also counted in the size of each folder above it: the sizes of the list do not add up to the total.

### Columns
| Column | Content |
|--------|---------|
| *Name* | File or folder name, with an icon for its type. |
| *Size* | File size, or total size of a folder. |
| *Date* | Last modification date. |
| *File Type*, *MIME Type* | Type of the file. |
| *Width*, *Height*, *Duration* | Dimensions of images and videos, duration of audio and video files. |
| *Artist*, *Album*, *Title* | For audio files. |
| *Checksum (SHA256)*, *Checksum Date* | Checksum of the file, and when it was calculated. |

The columns *Width* to *Title* are shown only for catalogs that include metadata, and the checksum columns are filled only for catalogs created with checksums (see [Create](Create)).

### Using the list
* **Click** a file to open it with its default application. **Click** a folder to open it in Explore.
* **Right-click** a row (or press and hold) to open its [context menu](#file-context-menu).
* **Click a column title** to sort by that column; click again to reverse the order. The sort is kept for the next visits.
* **Drag** the line between two column titles to change a column width; **double-click** it to fit the column to its content. The width of *Name* is kept.
* The keyboard works as in the [search results](SearchResults#keyboard): arrows, `Page Up` `Page Down`, `Home` `End`, `Enter` to open, `Menu` or `Shift+F10` for the context menu, typing letters to go to a name.

When the device of the catalog is not available (disconnected, or its path changed), the catalog can still be browsed, but opening a file, or a folder in the file manager, is refused and a short message appears at the bottom of the window: *The device is not active. It may be disconnected, or its path may have changed.*

When the device is available but the file or folder is no longer there (for instance the catalog needs an update), opening it is refused as well and the message is *File not found or could not be read* or *Folder not found.*

## Context menu {#file-context-menu}

![Context menu of a file in Explore](/img/explore_02_context_menu.png)

Right-clicking a row opens a menu adapted to the type of the row.

### For a file
| Item | Action |
|------|--------|
| *Open file* | Opens the file with its default application. |
| *Open folder* | Opens the folder of the file in the file manager. |
| *Show extended metadata (JSON)* | Shows all the metadata stored for the file, as a table, with *Copy JSON*. Shown when the catalog includes extended metadata. |
| *Copy file name without extension* | Copies `report_2025` from `/home/username/Documents/report_2025.pdf`. |
| *Copy file name with extension* | Copies `report_2025.pdf`. |
| *Copy folder path* | Copies `/home/username/Documents`. |
| *Copy file absolute path* | Copies `/home/username/Documents/report_2025.pdf`. |
| *Copy Checksum* | Copies the saved checksum. Shown when the file has one. |
| *Calculate Checksum (SHA-256)* | Calculates the checksum of the file and saves it. Shown when the file has no checksum yet. |
| *Verify Checksum (SHA-256)* | Calculates the checksum again and compares it with the saved one. If they differ, the two values are shown, with *Update Checksum* to save the new one. |
| *Calculate Checksum (MD5)* | Calculates the MD5 checksum of the file and shows it, with *Copy to Clipboard*. The MD5 checksum is not saved. Shown for every file. |
| *Move file to Trash* | Moves the file to the trash of the system. |
| *Delete file* | Deletes the file **permanently**, after confirmation. Available only when *Authorize actions that delete files (no recovery)* is enabled in the [Settings](Settings#behavior). |

### For a folder
| Item | Action |
|------|--------|
| *Open folder* | Opens the folder in the file manager. |
| *Copy folder name* | Copies `Documents` from `/home/username/Documents`. |
| *Copy folder path* | Copies `/home/username/Documents`. |
| *Move folder to Trash* | Moves the folder and its content to the trash of the system. |

### After a move to trash or a deletion {#items-gone}
* **The catalog is updated at once:** the file, or the folder with its subfolders and files, is removed from it. Its number of files and size are updated, and those of the devices above it.
* **If the action fails**, nothing changes.
* **Another catalog listing the same file** keeps it until you update that catalog.
* **[Archived](Devices#archive) catalogs** are not changed.
* **The update date** of the catalog stays the same.
* **Search results already on screen** still show the file until the next search.

## Development
* See the backlog of [Explore development](https://github.com/users/StephaneCouturier/projects/7/views/1?filterQuery=explore).
