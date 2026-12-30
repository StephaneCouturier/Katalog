---
version: "3.1"
---
# Devices
![3.1](https://img.shields.io/badge/Version-3.1-blue)

## Summary
This page describes the **Devices** page, where the devices of the collection are listed and managed:
* the [device model](#model): catalogs, storage, virtual devices and groups,
* the [views](#views): all devices, storage or catalogs, as a table, cards or a gallery,
* the [actions of the page](#page-actions): update all active catalogs, snapshot, new group or storage,
* the [context menu](#context-menu) of a device: update, explore, edit, checksums, split, assign, archive, delete,
* [archiving](#archive) a device that is no longer in use.

Editing a device (name, path, catalog options, storage details) is described on the [Edit device](DevicesEdit) page.

![Devices page: all devices as a tree of cards](/img/devices_01_overview.png)

## Device model {#model}

### Definitions
* A **Catalog** is an index of the files of one folder: its **source path**. Catalogs are created on the [Create](Create) page.
* A **Storage** device is a physical drive, disk or other medium where files are stored. It has a path where it is mounted, and physical space.
* A **Virtual** device groups other devices together. It has no data of its own, and adds up the figures of the devices below it.
* A **Group** is a virtual device at the top of the tree:
    * the **Physical Group** is unique and reserved for the physical devices (computer, disk, phone…) and their catalogs,
    * any other is a **Virtual Group**, to which existing catalogs are assigned, for example all the photo catalogs in a *Photos* group.

Any device can have a **comment**: a free note, shown with its name.

### Hierarchy

![Device hierarchy: groups, virtual devices, storage devices and catalogs](/img/devices_model.png)

A catalog belongs to one storage, in the Physical Group. It can also be assigned to virtual devices of the Virtual Groups: this gives a way to search only in these catalogs, and to see their totals.

### Available devices {#available}
A device is **available** when its path can be reached: the drive is connected and mounted. Its icon is shown in colour; an unavailable device has a grey icon.<br/>
Catalogs of unavailable devices can still be searched and explored; only the actions that read the drive (update, open, checksums…) need the device.

## Views {#views}
The bar at the top of the page chooses what is listed and how.

| Button | Effect |
|--------|--------|
| *All devices* | The whole tree: Physical Group with its storage and catalogs, and the Virtual Groups with their assigned devices. |
| *Storage* | Storage devices only. |
| *Catalogs* | Catalogs only. |
| *Table* | Each device is a row, with one column per value. |
| *Cards* | Each device is a card, with its name, comment, figures and a menu of actions. |
| *Gallery* | Each device is a card with a large picture on top and its details below. See [Gallery](#gallery). |
| *Full Table* | In the table, shows all the columns, including internal IDs and the less used details. |
| *Filter from Selection* | Lists only the device selected on the [Selection](Selection) page and the devices below it. |

The choices are kept for each collection. *Cards* is the default display.

### Totals
With *Storage* or *Catalogs*, a bar below the buttons gives the totals of the listed devices:
* *Catalogs*: number of catalogs, *Total File Size*, *Total Number of Files*,
* *Storage*: number of devices, *Total Space*, *Used* and *Free* space.

[Archived](#archive) devices are never counted, even when they are shown.

### Table
* **Click a column title** to sort by that column; click again to reverse the order. Numbers, sizes and dates sort by their value.
* **Drag** the line between two column titles to change a column width; **double-click** it to fit the column to its content. The widths of *Name* and *Path* are kept, separately for each view.
* In *All devices*, the arrow before a name folds or unfolds the devices below it.
* **Right-click** a row (or press and hold) to open the same [context menu](#context-menu) as on a card.
* The keyboard works as in the [search results](SearchResults#keyboard). In *All devices*, `←` and `→` also fold and unfold the selected row.

Main columns:

| View | Columns |
|------|---------|
| *All devices* | *Name*, *Number of files*, *Total Size*, *Used space*, *Free space*, *Total space*, *Date updated*, *Path*. |
| *Storage* | *Name*, *Storage ID*, *Number of files*, *Total Size*, *Used space*, *Free space*, *Total space*, *Date updated*, *Path*, *Label*, *FileSystem*. |
| *Catalogs* | *Name*, *Number of files*, *Total Size*, *Date updated*, *Path*, *File Type*, *Hidden*, *Metadata*, *Checksum*, *Parent storage*. |

*Full Table* adds, depending on the view: *Device Type*, *Active*, the IDs, *Type*, *Brand*, *Model*, *Serial Number*, *Build Date*, *Comment 1* to *Comment 3*, *App Version*, and in Memory mode *Date Loaded* and *File Path*.

![Devices page: Storage list as a table, with the totals bar](/img/devices_02_table.png)

### Cards {#cards}
A card shows the device icon and name, its comment, and a line with its type, number of files and size, used, free and total space for storage, and the date of its last update.<br/>
A storage with a [picture](DevicesEdit#picture) also shows it, small, at the right of the card: click it to open it full size.<br/>
In *All devices*, the cards are indented to show the tree, and the arrow on the right of a card folds or unfolds the devices below it.<br/>
The menu button on the right of a card, a right-click, or a press and hold opens the [context menu](#context-menu).

![Devices page: storage devices as cards, with their small pictures](/img/devices_03_cards.png)

### Gallery {#gallery}
The gallery is a grid of cards of equal width, with as many columns as fit in the window.
* **Picture**: shown large at the top of the card. Click it to open it full size.
* **No picture**: catalogs, virtual devices and storage without a picture show a large icon of their type instead.
* **Text**: the name, the comment and the same details as in *Cards* are below the picture.
* **Actions**: the menu button of a card, a right-click, or a press and hold opens the same [context menu](#context-menu) as in *Cards*.
* **Order**: in *All devices*, the cards follow the order of the tree, without indentation. All devices are shown, including those folded in *Cards* or *Table*.

![Devices page: storage devices as a gallery, with their pictures](/img/devices_04_gallery.png)

To add a picture to a storage device, see [Edit device](DevicesEdit#picture).

## Actions of the page {#page-actions}

| Action | Description |
|--------|-------------|
| *All active* | Updates all the **available** catalogs below the device selected on the [Selection](Selection) page (the whole collection when *All* is selected). A question first offers to show a summary for each catalog (*Yes*), only the global result (*No*), or to cancel. |
| *Stop* | Stops the running update. |
| *Snapshot* | Records the current figures of the whole collection (files and size of the catalogs, free and total space of the storage), for the [Statistics](Statistics). A summary shows the new totals and what changed since the previous snapshot. |
| *Insert Virtual Group* | Creates a new Virtual Group and opens it in [Edit device](DevicesEdit). |
| *Add Storage* | Creates a new storage device in the Physical Group and opens it in [Edit device](DevicesEdit). |
| *Close* | Closes the page (also `Esc`). |

Updates requested while another one runs are not lost: they wait in a queue, shown in the activity panel (see [Interface](Interface)).

## Context menu {#context-menu}

![Context menu of a catalog card](/img/devices_03_context_menu.png)

The menu starts with the device name. Its items depend on the type of device:

| Item | For | Action |
|------|-----|--------|
| *Search* | All | Selects the device and opens the [Search](Search) page. |
| *Update* | Storage, Virtual, available Catalog | Reads the files again from the device and updates the catalog. On a storage or virtual device, updates all the catalogs below it. |
| *Explore* | Catalog | Opens the catalog in the [Explore](Explore) page. |
| *Edit* | All | Opens the device in [Edit device](DevicesEdit). |
| *Duplicate* | Catalog or Storage in the Physical Group | Creates a copy named `<name> (2)`, without scanning. A catalog is copied with its files; a storage device is copied without its catalogs and gets a new Storage ID. |
| *Open folder* | Devices with a path | Opens the path in the file manager. |
| *Filelight* | Available Storage and Catalog | Opens [Filelight](https://apps.kde.org/filelight/) on the path, to see what takes the space. Needs Filelight to be installed. |
| *Verify Checksums* | Catalog | Calculates the checksums of all the files again and compares them with the saved ones, after confirmation. A report gives the total, verified, mismatched and missing files. |
| *Verify MIME types* | Available Catalog | Reads the content of each file not verified yet, to find its real type, and corrects the type guessed from the extension at indexing. When a type differs from the extension, a message gives the number of mismatches and the path of a report saved in the collection folder (the home folder in *Hosted* mode), with *Open Report*. Not available while another device operation or a search runs. |
| *Split catalog by subfolder* | Catalog | See [Split a catalog](#split). |
| *Split catalog by file type* | Catalog | See [Split a catalog](#split). |
| *Add Virtual device* | Virtual | Creates a virtual device below this one and opens it in [Edit device](DevicesEdit). |
| *Add Storage device* | Virtual, in the Physical Group | Creates a storage device below this one and opens it in [Edit device](DevicesEdit). |
| *Assign selected catalog* | Virtual, in a Virtual Group | Assigns the catalog selected on the [Selection](Selection) page to this virtual device. Available when a catalog is selected. |
| *Unassign this catalog*, *Unassign this storage* | Catalog or storage in a Virtual Group, except catalogs made by Katalog (search results, Results Backup, Results Archive) | Removes the device from this virtual device, after confirmation. The device itself is kept. |
| *Archive*, or *Restore* when it is archived | All, except the *Physical Group* and *Search Results* | Takes the device out of the current collection, or puts it back. See [Archiving a device](#archive). |
| *Delete this catalog*, *Delete this storage*, *Delete* | All others | Deletes the device from the collection, after confirmation. A device that still has devices below it, even archived ones, cannot be deleted. The [Backup](BackUp) links that use the device are deleted with it; the confirmation gives their number. The files on the drive are not touched. |

### Split a catalog {#split}
A catalog can be replaced by several smaller catalogs. The original catalog is removed: **this cannot be undone.**

* *Split catalog by subfolder*: creates one catalog for each subfolder directly below the source path, named `<catalog name>_<subfolder>`, and one named `<catalog name>_(root)` for the files directly in the source path. A confirmation is asked first.
* *Split catalog by file type*: creates one catalog per file type found (Audio, Image, Text, Video, Other), on the same source path. The dialog offers:
    * *Verify then Split*: runs *Verify MIME types* first, for an exact result, then splits. Available when the device is available.
    * *Split without verifying*: uses the file types already saved in the catalog.

## Archiving a device {#archive}
Archive a device that is dead, sold or replaced: Katalog keeps its record, but takes it out of the current collection. The files on the drive are not touched, and nothing is lost: indexed files, tags and statistics are kept.

* **Archive**: *Archive* in the context menu of a catalog, a storage or a virtual device, on this page or on the [Selection](Selection#context-menu) page.
* **Confirmation**: asked only when [Backup](BackUp) links use the device, with the number of links that will be hidden.
* **See archived devices**: they are hidden by default. Tick *Show archived* in the [display options](Selection#display-options) of the Selection page to show them, dimmed, on both pages.
* **Restore**: *Restore* in the same menu makes the device current again, without a new scan.
* **All its places**: a device assigned to virtual devices is archived or restored everywhere at once.

### What can be archived or restored {#archive-order}

| Device | *Archive* | *Restore* |
|--------|-----------|-----------|
| Catalog | Always | When neither its storage nor a virtual device it is assigned to is archived |
| Storage, Virtual | When it is empty, or when everything below it is already archived | When the device above it is not archived. The devices below it stay archived: restore them one by one. |

*Archive* and *Restore* are disabled when this is not the case, and while another operation runs (update, search, backup…).

### What changes for an archived device {#archive-effects}

| Area | Effect |
|------|--------|
| [Search](Search) | Skipped, unless the archived device itself is selected. |
| [Explore](Explore) | An archived catalog can still be opened, and its files too when the drive is connected. |
| Update | Skipped by all updates, including *All active*. |
| Changes | Read-only: no edit, duplicate, verification, split or assignment until it is restored. It can be deleted. |
| Totals | Its files, size and space are no longer counted in the devices above it. |
| [Statistics](Statistics) | Its past records are kept, and no new one is added. |
| [Backup](BackUp) | The links that use it are hidden and do not run. They come back unchanged once it is restored. |
| Device lists | Not offered for a new catalog, a parent device, a backup link, or a comparison in Search. |

:::note
* **Not a backup link**: *Catalog Archive* and *Results Archive* are [link types](BackUp#type) that **move files**. Archiving a device moves nothing.
* **Older versions**: Katalog 3.1 and older ignore the archived state, and treat these devices as current. In *Memory* mode, the state is lost when they save the devices.
:::

## Development
* See the backlog of [Devices development](https://github.com/users/StephaneCouturier/projects/7/views/1?filterQuery=devices).
