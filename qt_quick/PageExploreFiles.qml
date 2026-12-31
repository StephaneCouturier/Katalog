import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import QtQuick.Controls   // required for ScrollBar attached property (namespace alias prevents it)
import org.kde.kirigami as Kirigami

// Right panel of the Explore page: file and folder list for the selected folder.
Item {
    id: root

    // The row icon follows the icon size the user chose, shared with K2
    // (THM-F7). The row grows with it: smallMedium + largeSpacing is the
    // table's 30px, so with the option off nothing moves.
    readonly property real rowIconSize: appManager1.biggerIconSize
                                        ? Kirigami.Units.iconSizes.medium
                                        : Kirigami.Units.iconSizes.smallMedium
    readonly property real rowHeight: rowIconSize + Kirigami.Units.largeSpacing
    // rowHeightProvider is not a binding: the table must be told to ask again.
    onRowHeightChanged: exploreTableView.forceLayout()

    property int    catalogId:         0
    property string currentFolderPath: ""
    property string catalogPath:       ""
    property string catalogName:       ""
    property bool   showFolders:       true
    property bool   showSubFolders:    false
    property int    folderFileCount:   0
    property var    folderTotalSize:   0

    // Metadata columns follow the open catalog's metadata setting (EXP-F17).
    readonly property bool showMetadataColumns: catalogId > 0 && appManager1.catalogIncludesMetadata(catalogId)
    onShowMetadataColumnsChanged: exploreTableView.forceLayout()

    function formatDuration(secs) {
        let s = Number(secs)
        if (!s || s <= 0) return ""
        let h   = Math.floor(s / 3600)
        let m   = Math.floor((s % 3600) / 60)
        let sec = Math.floor(s % 60)
        return String(h).padStart(2, '0') + ":" + String(m).padStart(2, '0') + ":" + String(sec).padStart(2, '0')
    }

    // Persisted column width (CDT-F12/C9): Name.
    readonly property var persistedColumnKeys: ({ 0: "Explore/ColumnWidthName" })
    property var savedColumnWidths: ({})
    function reloadColumnWidths() {
        savedColumnWidths = applicationWindow().loadPersistedColumnWidths(exploreTableView, persistedColumnKeys)
        exploreTableView.forceLayout()
    }
    Connections {   // another collection: its own widths (CDT-F12)
        target: appManager1
        function onDatabaseModeChanged() { root.reloadColumnWidths() }
    }

    // Sort state
    property int  sortColumn:    -1
    property bool sortAscending: true

    Component.onCompleted: {
        reloadColumnWidths()
        var col   = appManager1.getExploreSortColumn()
        var order = appManager1.getExploreSortOrder()
        if (col >= 0) {
            root.sortColumn    = col
            root.sortAscending = (order === 0)
        }
    }

    // Active entry state for context menu and checksum dialogs
    property string _activeFilePath:   ""
    property string _activeFileName:   ""
    property string _activeFolderPath: ""
    property string _activeChecksum:   ""
    property string _activeEntryType:  ""

    signal folderNavigated(string folderPath)
    signal entriesRemoved(bool foldersChanged)   // trashed or deleted (EXP-F37)

    // The row is gone from disk and from the catalog: refresh the list and figures
    function afterRemoval(isFolder) {
        if (isFolder) {   // its sub-folders may be listed too, and folder sizes change
            const y = exploreTableView.contentY
            loadEntries()
            exploreTableView.forceLayout()
            exploreTableView.contentY = Math.max(0, Math.min(y, exploreTableView.contentHeight - exploreTableView.height))
        } else {
            appManager1.exploreRemoveRow(exploreTableView.selectedRow)
            _refreshFigures()
        }
        root.entriesRemoved(isFolder)
    }
    function _refreshFigures() {
        const stats = appManager1.getExploreFolderStats(currentFolderPath)
        root.folderFileCount = stats.fileCount
        root.folderTotalSize = stats.totalSize
    }

    function loadEntries() {
        exploreTableView.selectedRow = -1
        // A search-results catalog opens with no folder selected (it has no path,
        // SRS-C10): list its top-level folders (EXP-F36), which hold no file directly
        if (currentFolderPath === "") {
            appManager1.loadExploreEntries("", showFolders, showSubFolders)
            root.folderFileCount = 0
            root.folderTotalSize = 0
            return
        }
        appManager1.loadExploreEntries(currentFolderPath, showFolders, showSubFolders)
        _refreshFigures()
    }

    // Refuse-and-inform when the explored device is not reachable, or the device is
    // but the path is gone, instead of handing the path to the desktop
    // environment and letting it report a generic "does not exist"
    // (SpecDeviceActiveStatus.md DAS-O7 / DAS-F11 / DAS-F13).
    function openEntryFile(path) {
        if (!appManager1.probeExploreDeviceActive()) {
            showPassiveNotification(qsTr("The device is not active. It may be disconnected, or its path may have changed."), 3000)
            return
        }
        if (!appManager1.pathExists(path)) {
            showPassiveNotification(qsTr("File not found or could not be read"), 3000)
            return
        }
        appManager1.openFile(path)
    }
    function openEntryFolder(path) {
        if (!appManager1.probeExploreDeviceActive()) {
            showPassiveNotification(qsTr("The device is not active. It may be disconnected, or its path may have changed."), 3000)
            return
        }
        if (!appManager1.pathExists(path)) {
            showPassiveNotification(qsTr("Folder not found."), 3000)
            return
        }
        appManager1.openFolder(path)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Header: current folder path + options. Fixed height, matching the
        // Selection page and the Explore directory tree.
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin:  Kirigami.Units.smallSpacing
            Layout.rightMargin: Kirigami.Units.smallSpacing
            Layout.preferredHeight: applicationWindow().headerRowHeight
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Icon {
                source: "folder"
                implicitWidth:  Kirigami.Units.iconSizes.small
                implicitHeight: Kirigami.Units.iconSizes.small
            }
            // Path and options share the row: each starts from its natural
            // width and both give way as the window narrows.
            Controls.Label {
                text: root.currentFolderPath !== "" ? root.currentFolderPath : qsTr("No folder selected")
                elide: Text.ElideLeft
                Layout.fillWidth: true
                Layout.preferredWidth: implicitWidth
                font.italic: true
                color: Kirigami.Theme.disabledTextColor
            }

            // An ActionToolBar rather than a plain row, as on Devices: what no
            // longer fits moves into the overflow menu instead of being clipped
            // (EXP-F24). Folding runs from the end, so "Order folders first"
            // goes first and "Display folders" last. The two options keep their
            // tick boxes in the row; in the menu they are checkable entries.
            Kirigami.ActionToolBar {
                Layout.fillWidth: true
                Layout.preferredWidth: maximumContentWidth
                alignment: Qt.AlignRight
                background: null

                actions: [
                    Kirigami.Action {
                        id: showFoldersAction
                        text: qsTr("Display folders")
                        checkable: true
                        checked: root.showFolders
                        displayComponent: Controls.CheckBox {
                            text: showFoldersAction.text
                            checked: showFoldersAction.checked
                            onToggled: showFoldersAction.trigger()
                        }
                        onTriggered: {
                            root.showFolders = checked
                            if (!checked)
                                root.showSubFolders = false
                            root.loadEntries()
                            checked = Qt.binding(() => root.showFolders)
                        }
                    },
                    Kirigami.Action {
                        id: showSubFoldersAction
                        text: qsTr("and all subfolders")
                        checkable: true
                        checked: root.showSubFolders
                        enabled: root.showFolders
                        displayComponent: Controls.CheckBox {
                            text: showSubFoldersAction.text
                            checked: showSubFoldersAction.checked
                            enabled: showSubFoldersAction.enabled
                            onToggled: showSubFoldersAction.trigger()
                        }
                        onTriggered: {
                            root.showSubFolders = checked
                            root.loadEntries()
                            checked = Qt.binding(() => root.showSubFolders)
                        }
                    },
                    Kirigami.Action {
                        text: qsTr("Order folders first")
                        icon.name: "view-sort"
                        enabled: root.showFolders
                        onTriggered: {
                            root.sortColumn    = -1
                            root.sortAscending = true
                            appManager1.sortExplore(6, 0)   // folders-first key, K2's index (EXP-F18)
                        }
                    }
                ]
            }
        }

        Kirigami.Separator { Layout.fillWidth: true }

        // Files count and total size row. A Flow of two label/value groups:
        // when both do not fit, the total size moves to a second line rather
        // than being clipped. On one line it keeps the header row height, so
        // it still lines up with the directory tree's second row.
        Flow {
            Layout.fillWidth: true
            Layout.leftMargin:   Kirigami.Units.smallSpacing
            Layout.rightMargin:  Kirigami.Units.smallSpacing

            // The gap between the groups is the first group's right padding, not
            // the Flow spacing, which would also open a gap between wrapped lines.
            Row {
                height: applicationWindow().headerRowHeight
                spacing: Kirigami.Units.smallSpacing
                rightPadding: Kirigami.Units.gridUnit
                Controls.Label { text: qsTr("Number of Files"); anchors.verticalCenter: parent.verticalCenter }
                Controls.Label {
                    text: root.folderFileCount.toLocaleString(Qt.locale(), "f", 0)
                    font.bold: true
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
            Row {
                height: applicationWindow().headerRowHeight
                spacing: Kirigami.Units.smallSpacing
                Controls.Label { text: qsTr("Total Size"); anchors.verticalCenter: parent.verticalCenter }
                Controls.Label {
                    text: appManager1.formatDataSize(root.folderTotalSize) || "0"
                    font.bold: true
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }

        Kirigami.Separator { Layout.fillWidth: true }

        // ── Column headers + Table ────────────────────────────────────────
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            Controls.HorizontalHeaderView {
                id: exploreHeaderView
                anchors { top: parent.top; left: parent.left; right: parent.right }
                syncView: exploreTableView
                clip: true
                implicitHeight: 34
                resizableColumns: true

                delegate: Rectangle {
                    required property int    column
                    required property string display
                    color: Kirigami.Theme.backgroundColor
                    implicitHeight: exploreHeaderView.implicitHeight
                    // Full, unelided width (6 + label + 2 + room for the sort
                    // mark + 4), read by the double-click fit (CDT-F4).
                    implicitWidth: 12 + headerLabel.implicitWidth + Kirigami.Units.gridUnit

                    RowLayout {
                        anchors {
                            left: parent.left; right: sortIndicator.left
                            verticalCenter: parent.verticalCenter
                            leftMargin: 6; rightMargin: 2
                        }
                        Controls.Label {
                            id: headerLabel
                            Layout.fillWidth: true
                            text: display
                            elide: Text.ElideRight
                            color: Kirigami.Theme.textColor
                        }
                    }

                    Controls.Label {
                        id: sortIndicator
                        anchors { right: parent.right; verticalCenter: parent.verticalCenter; rightMargin: 4 }
                        text: root.sortColumn === column ? (root.sortAscending ? "▲" : "▼") : ""
                        color: Kirigami.Theme.textColor
                    }

                    Rectangle { // Vertical separator
                        anchors { top: parent.top; bottom: parent.bottom; right: parent.right }
                        width: 1
                        color: Kirigami.Theme.separatorColor ?? "transparent"
                    }

                    TapHandler {
                        onTapped: function(eventPoint) {
                            // A divider tap fits a column and never sorts (CDT-C6).
                            if (applicationWindow().headerTapped(exploreTableView, exploreHeaderView, column,
                                                                 parent.width, eventPoint.position.x))
                                return
                            exploreTableView.selectedRow = -1
                            if (root.sortColumn === column) {
                                root.sortAscending = !root.sortAscending
                            } else {
                                root.sortColumn    = column
                                root.sortAscending = true
                            }
                            appManager1.sortExplore(root.sortColumn, root.sortAscending ? 0 : 1)
                        }
                    }
                }
            }

            Kirigami.Separator {
                id: exploreHeaderSep
                anchors { top: exploreHeaderView.bottom; left: parent.left; right: parent.right }
            }

            Rectangle { // List background (empty area)
                anchors.fill: exploreTableView
                color: applicationWindow().listBackgroundColor
            }

            TableView {
                id: exploreTableView
                anchors { top: exploreHeaderSep.bottom; left: parent.left; right: parent.right; bottom: parent.bottom }
                columnSpacing: 0
                rowSpacing: 0
                model: appManager1.exploreSortModel

                property int selectedRow: -1

                ScrollBar.vertical:   ScrollBar { policy: ScrollBar.AsNeeded }
                ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }

                rowHeightProvider: function(row) { return root.rowHeight }

                // Keyboard navigation (CDT-F5–F11), shared in Main.qml. Enter and
                // the Menu key go through the selected row's own cell.
                activeFocusOnTab: true
                Keys.onPressed: function(event) {
                    applicationWindow().tableKeyPressed(exploreTableView, event, {
                        activate: function(r) {
                            let cell = exploreTableView.itemAtCell(exploreTableView.leftColumn, r)
                            if (cell) cell.activate()
                        },
                        openMenu: function(r) {
                            let cell = exploreTableView.itemAtCell(exploreTableView.leftColumn, r)
                            if (cell) cell.openExploreContextMenu(cell)
                        },
                        nameAt: function(r) {
                            let m = appManager1.exploreSortModel
                            return m.data(m.index(r, 0), Qt.DisplayRole)
                        }
                    })
                }

                // TableView estimates its contentWidth from the columns loaded so
                // far, scaled to the full column count - hidden zero-width ones
                // included - which left a large empty band at the right end of
                // the scroll range (measured: 2745 for 2170 of real columns).
                // The real sum is set instead, after every layout pass, so it
                // follows drags, the double-click fit and shown/hidden columns.
                function columnsTotalWidth() {
                    let total = 0
                    for (let c = 0; c < columns; c++)
                        total += Math.max(0, exploreTableView.columnWidthProvider(c))
                    return total
                }
                onLayoutChanged: {
                    contentWidth = columnsTotalWidth()
                    columnWidthSaveTimer.restart()
                }

                // Persisted column widths (CDT-F12): saved once a resize settles,
                // not on every step of a drag.
                Timer {
                    id: columnWidthSaveTimer
                    interval: 500
                    onTriggered: root.savedColumnWidths =
                        applicationWindow().savePersistedColumnWidths(exploreTableView, root.persistedColumnKeys,
                                                                      root.savedColumnWidths)
                }
                onColumnsChanged: contentWidth = columnsTotalWidth()

                // A hidden column (default width 0) stays hidden whatever width
                // Qt's drag-resize gives it: grabbing just right of a divider that
                // hidden columns share resizes a hidden one (measured), which made
                // it appear. Other columns: the user's width, else the default.
                columnWidthProvider: function(column) {
                    const d = defaultColumnWidth(column)
                    if (d === 0) return 0
                    const w = exploreTableView.explicitColumnWidth(column)
                    return w >= 0 ? w : d
                }

                function defaultColumnWidth(column) {
                    // Same index layout as Search results (EXP-C13); the shown
                    // set mirrors K2's Explore file list (EXP-F16/F17).
                    let meta = root.showMetadataColumns
                    switch (column) {
                        case  0: return root.savedColumnWidths[0] ?? 260  // Name (CDT-F12)
                        case  1: return 90   // Size
                        case  2: return 150  // Date
                        case  3: return 0    // Directory (hidden — every row is in the open folder, as K2)
                        case  4: return 0    // Catalog Name (not used in Explore)
                        case  5: return 0    // Catalog ID (not used in Explore)
                        case  6: return 0    // folders-first sort key (hidden)
                        case  7: return 0    // Path (hidden)
                        case  8: return 80   // File Type
                        case  9: return 140  // MIME Type
                        case 10: return meta ? 60  : 0  // Width (merged image + video)
                        case 11: return meta ? 60  : 0  // Height (merged image + video)
                        case 12: return meta ? 80  : 0  // Duration (merged video + audio)
                        case 13: return 0    // Video Width  (merged into Width)
                        case 14: return 0    // Video Height (merged into Height)
                        case 15: return 0    // Audio Duration (merged into Duration)
                        case 16: return meta ? 140 : 0  // Artist
                        case 17: return meta ? 140 : 0  // Album
                        case 18: return meta ? 140 : 0  // Title
                        case 19: return 260  // Checksum (SHA256)
                        case 20: return 130  // Checksum Date
                    }
                    return 0
                }

                delegate: Rectangle {
                    required property int    row
                    required property int    column
                    required property var    display
                    required property string entryType
                    required property string fileType
                    required property string fullPath
                    required property string folderPath
                    required property string name
                    required property string checksumSha256
                    implicitHeight: root.rowHeight
                    // Full, unelided content width, read by the double-click fit (CDT-F4).
                    implicitWidth: cellLabel.x + cellLabel.implicitWidth + 4

                    readonly property string checksum: checksumSha256

                    // Selected row and the alternating pair both follow the
                    // desktop — see applicationWindow() for the definitions.
                    // Even rows sit on the desktop's View surface, odd ones on
                    // the Window background beside it (SpecTheme THM-F1/F2/F3).
                    color: exploreTableView.selectedRow === row
                           ? applicationWindow().selectionHighlightColor
                           : (row % 2 === 0
                              ? applicationWindow().rowBaseColor
                              : applicationWindow().rowStripeColor)

                    // Column separator
                    Rectangle {
                        visible: column > 0
                        anchors { top: parent.top; bottom: parent.bottom; left: parent.left }
                        width: 1
                        color: Kirigami.Theme.separatorColor ?? Kirigami.Theme.textColor
                        opacity: applicationWindow().columnSeparatorOpacity
                    }

                    // File type icon (column 0 only)
                    Kirigami.Icon {
                        id: fileTypeIcon
                        visible: column === 0
                        anchors {
                            left: parent.left
                            verticalCenter: parent.verticalCenter
                            leftMargin: 6
                        }
                        source: {
                            if (entryType === "folder") return "folder"
                            switch (fileType) {
                                case "audio":  return "audio-x-mpeg"
                                case "image":  return "image-jpeg"
                                case "video":  return "video-mp4"
                                case "text":   return "view-list-text"
                                case "other":  return "document-open"
                                default:       return "application-x-zerosize"
                            }
                        }
                        implicitWidth:  root.rowIconSize
                        implicitHeight: root.rowIconSize
                    }

                    Controls.Label {
                        id: cellLabel
                        anchors {
                            left: column === 0 ? fileTypeIcon.right : parent.left
                            right: parent.right
                            verticalCenter: parent.verticalCenter
                            leftMargin:  column === 0 ? 4 : 6
                            rightMargin: 4
                        }
                        text: {
                            // Merged metadata columns, as in Search results: the
                            // primary value is `display`, the secondary is read
                            // from its sibling column.
                            let m = appManager1.exploreSortModel
                            if (column === 10) {   // Width  — image (10) ∥ video (13)
                                let w = Number(display) || Number(m.data(m.index(row, 13), Qt.DisplayRole))
                                return w > 0 ? String(w) : ""
                            }
                            if (column === 11) {   // Height — image (11) ∥ video (14)
                                let h = Number(display) || Number(m.data(m.index(row, 14), Qt.DisplayRole))
                                return h > 0 ? String(h) : ""
                            }
                            if (column === 12) {   // Duration — video (12) ∥ audio (15)
                                let d = Number(display) || Number(m.data(m.index(row, 15), Qt.DisplayRole))
                                return root.formatDuration(d)
                            }
                            if (display === undefined || display === null) return ""
                            // Folder rows carry their recursive total, so the
                            // cell is no longer suppressed by entry type
                            // (EXP-C11); and a folder holding nothing at any
                            // depth must read as a zero rather than as a blank
                            // that looks like missing data (EXP-F10). The same
                            // now applies to an empty file.
                            if (column === 1) return appManager1.formatDataSizeDelta(Number(display))
                            return String(display)
                        }
                        horizontalAlignment: (column === 1 || column === 12) ? Text.AlignRight : Text.AlignLeft
                        color: exploreTableView.selectedRow === row
                               ? Kirigami.Theme.highlightedTextColor
                               : (column === 0 ? Kirigami.Theme.textColor : Kirigami.Theme.disabledTextColor)
                        elide: column === 3 ? Text.ElideLeft : Text.ElideRight
                        clip: true
                    }

                    // The row's left-click action and context menu, on the cell
                    // so the mouse and the keyboard share them (CDT-F7/F8, CDT-C8).
                    function activate() {
                        if (entryType === "folder")
                            root.folderNavigated(fullPath)
                        if (entryType === "file")
                            root.openEntryFile(fullPath)
                    }

                    // anchorItem null: opens at the pointer; otherwise under that cell.
                    function openExploreContextMenu(anchorItem) {
                        root._activeFilePath   = fullPath
                        root._activeFileName   = name
                        root._activeFolderPath = folderPath
                        root._activeChecksum   = checksum
                        root._activeEntryType  = entryType
                        if (anchorItem)
                            exploreContextMenu.popup(anchorItem, 0, anchorItem.height)
                        else
                            exploreContextMenu.popup()
                    }

                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onClicked: function(mouse) {
                            exploreTableView.selectedRow = row
                            exploreTableView.forceActiveFocus()   // keyboard follows the click (CDT-F5)
                            if (mouse.button === Qt.LeftButton)
                                parent.activate()
                            if (mouse.button === Qt.RightButton)
                                parent.openExploreContextMenu(null)
                        }
                        onPressAndHold: {
                            exploreTableView.selectedRow = row
                            exploreTableView.forceActiveFocus()
                            parent.openExploreContextMenu(null)
                        }
                    }
                }
            }
        }
    }

    // ── Context menu ─────────────────────────────────────────────────────
    Controls.Menu {
        id: exploreContextMenu

        Controls.MenuItem {
            text: root._activeEntryType === "folder" ? qsTr("Open folder") : qsTr("Open file")
            icon.name: "document-open"
            onTriggered: {
                if (root._activeEntryType === "folder")
                    root.openEntryFolder(root._activeFilePath)
                else
                    root.openEntryFile(root._activeFilePath)
            }
        }

        Controls.MenuItem {
            text: qsTr("Open folder")
            icon.name: "document-open-data"
            visible: root._activeEntryType === "file"
            height: visible ? implicitHeight : 0
            onTriggered: root.openEntryFolder(root._activeFolderPath)
        }

        Controls.MenuSeparator {}

        Controls.MenuItem {
            text: qsTr("Show extended metadata (JSON)")
            icon.name: "configure"
            // Explore is always scoped to one catalog, so the level is read from
            // that catalog rather than from a per-row column as in Search.
            readonly property bool hasMetadata:
                root._activeEntryType === "file" &&
                root.catalogId > 0 &&
                appManager1.catalogIncludesExtendedMetadata(root.catalogId)
            visible: hasMetadata
            height:  hasMetadata ? implicitHeight : 0
            onTriggered: metadataDialog.showFor(root.catalogId,
                                                root._activeFileName,
                                                root._activeFolderPath)
        }

        Controls.MenuSeparator {
            visible: root._activeEntryType === "file" && root.catalogId > 0
                     && appManager1.catalogIncludesExtendedMetadata(root.catalogId)
            height: visible ? implicitHeight : 0
        }

        // Copy entries, shortest copied text first (EXP-F19/F20), with K2's
        // wording (EXP-C17). Each shows only on the row type it applies to, so
        // file rows read: name without extension, name with extension, folder
        // path, absolute path; folder rows: folder name, folder path.
        Controls.MenuItem {
            text: qsTr("Copy file name without extension")
            icon.name: "edit-copy"
            visible: root._activeEntryType === "file"
            height: visible ? implicitHeight : 0
            onTriggered: {
                var n = root._activeFileName
                var dot = n.lastIndexOf(".")
                appManager1.copyToClipboard(dot > 0 ? n.substring(0, dot) : n)
            }
        }

        Controls.MenuItem {
            text: qsTr("Copy file name with extension")
            icon.name: "edit-copy"
            visible: root._activeEntryType === "file"
            height: visible ? implicitHeight : 0
            onTriggered: appManager1.copyToClipboard(root._activeFileName)
        }

        Controls.MenuItem {
            text: qsTr("Copy folder name")
            icon.name: "edit-copy"
            visible: root._activeEntryType === "folder"
            height: visible ? implicitHeight : 0
            onTriggered: appManager1.copyToClipboard(root._activeFileName)
        }

        Controls.MenuItem {
            text: qsTr("Copy folder path")
            icon.name: "edit-copy"
            onTriggered: appManager1.copyToClipboard(root._activeFolderPath)
        }

        Controls.MenuItem {
            text: qsTr("Copy file absolute path")
            icon.name: "edit-copy"
            visible: root._activeEntryType === "file"
            height: visible ? implicitHeight : 0
            onTriggered: appManager1.copyToClipboard(root._activeFilePath)
        }

        Controls.MenuItem {
            text: qsTr("Copy Checksum")
            icon.name: "edit-copy"
            visible: root._activeEntryType === "file" && root._activeChecksum !== ""
            height: visible ? implicitHeight : 0
            onTriggered: appManager1.copyToClipboard(root._activeChecksum)
        }

        Controls.MenuSeparator {
            visible: root._activeEntryType === "file"
            height: visible ? implicitHeight : 0
        }

        Controls.MenuItem {
            text: qsTr("Calculate Checksum") + " (SHA-256)"
            icon.name: "document-properties"
            visible: root._activeEntryType === "file" && root._activeChecksum === ""
            height: visible ? implicitHeight : 0
            onTriggered: {
                var cksum = appManager1.calculateAndSaveChecksum(
                    root._activeFilePath,
                    root._activeFileName,
                    root._activeFolderPath,
                    root.catalogId)
                if (cksum.length > 0) {
                    root._activeChecksum = cksum
                    exploreChecksumResultDialog.checksumText = cksum
                    exploreChecksumResultDialog.wasSaved = root.catalogId > 0
                    exploreChecksumResultDialog.open()
                } else {
                    showPassiveNotification(qsTr("File not found or could not be read"))
                }
            }
        }

        Controls.MenuItem {
            text: qsTr("Verify Checksum") + " (SHA-256)"
            icon.name: "document-properties"
            visible: root._activeEntryType === "file" && root._activeChecksum !== ""
            height: visible ? implicitHeight : 0
            onTriggered: {
                var result = appManager1.verifyFileChecksum(
                    root._activeFilePath,
                    root._activeChecksum)
                if (result === "match") {
                    exploreChecksumResultDialog.checksumText = root._activeChecksum
                    exploreChecksumResultDialog.wasSaved = false
                    exploreChecksumResultDialog.open()
                } else if (result.startsWith("mismatch:")) {
                    exploreChecksumMismatchDialog.expectedChecksum = root._activeChecksum
                    exploreChecksumMismatchDialog.actualChecksum   = result.substring(9)
                    exploreChecksumMismatchDialog.open()
                } else {
                    showPassiveNotification(qsTr("Error: ") + result.substring(6))
                }
            }
        }

        Controls.MenuItem {
            text: qsTr("Calculate Checksum") + " (MD5)"
            icon.name: "document-properties"
            visible: root._activeEntryType === "file"
            height: visible ? implicitHeight : 0
            onTriggered: {
                var cksum = appManager1.calculateChecksumMd5(root._activeFilePath)
                if (cksum.length > 0) {
                    exploreChecksumResultDialog.algorithm    = "MD5"
                    exploreChecksumResultDialog.checksumText = cksum
                    exploreChecksumResultDialog.open()
                } else {
                    showPassiveNotification(qsTr("File not found or could not be read"))
                }
            }
        }

        Controls.MenuSeparator {}

        Controls.MenuItem {
            text: qsTr("Move file to Trash")
            icon.name: "user-trash"
            visible: root._activeEntryType === "file"
            height: visible ? implicitHeight : 0
            onTriggered: {
                if (appManager1.moveFileToTrash(root._activeFilePath, root.catalogId))
                    root.afterRemoval(false)
            }
        }

        Controls.MenuItem {
            text: qsTr("Move folder to Trash")
            icon.name: "user-trash"
            visible: root._activeEntryType === "folder"
            height: visible ? implicitHeight : 0
            onTriggered: {
                if (appManager1.moveFolderToTrash(root._activeFilePath, root.catalogId))
                    root.afterRemoval(true)
            }
        }

        Controls.MenuItem {
            text: qsTr("Delete file")
            icon.name: "edit-delete"
            visible: root._activeEntryType === "file"
            height: visible ? implicitHeight : 0
            // Greyed rather than hidden while permanent deletion is switched off,
            // so the action stays discoverable and the setting can be found.
            enabled: appManager1.allowFileDeletion
            onTriggered: exploreDeleteFileDialog.open()
        }
    }

    // Permanent deletion asks first, as the Search Results one does. Without this
    // the Explore menu destroyed a file on a single click, unrecoverably.
    Kirigami.Dialog {
        id: exploreDeleteFileDialog
        title: qsTr("Delete File")
        preferredWidth: Kirigami.Units.gridUnit * 28
        padding: Kirigami.Units.largeSpacing

        // Each button carries a role and the style places it, so every platform
        // gets the order it expects (SpecValidationRules D1/D2). The pair cannot
        // go through customFooterActions: Kirigami builds those as role-less
        // buttons inside this same button box, so they sort after every
        // role-carrying button and would always land right of Cancel.
        footer: Controls.DialogButtonBox {
            background: null   // no grey strip, as in Kirigami's own dialogs
            Controls.Button {
                text: qsTr("Delete")
                icon.name: "edit-delete"
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.AcceptRole
            }
            Controls.Button {
                text: qsTr("Cancel")
                icon.name: "dialog-cancel"
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.RejectRole
            }
            onAccepted: {
                if (appManager1.deleteSingleFile(root._activeFilePath, root.catalogId)) {
                    root.afterRemoval(false)
                    showPassiveNotification(qsTr("File deleted"))
                } else {
                    showPassiveNotification(qsTr("Could not delete file"))
                }
                exploreDeleteFileDialog.close()
            }
            onRejected: exploreDeleteFileDialog.close()
        }

        contentItem: ColumnLayout {
            Controls.Label {
                Layout.fillWidth: true
                text: qsTr("Permanently delete this file? This cannot be undone.\n\n%1")
                          .arg(root._activeFilePath)
                wrapMode: Text.WordWrap
            }
        }
    }

    onCurrentFolderPathChanged: loadEntries()
    // From one search-results catalog to another the folder path stays empty, so
    // the line above does not run
    onCatalogIdChanged: if (currentFolderPath === "") loadEntries()

    // ── Checksum result dialog ────────────────────────────────────────────
    Kirigami.Dialog {
        id: exploreChecksumResultDialog
        property string checksumText: ""
        property bool   wasSaved: false
        // "MD5" for an on-demand MD5, which is never stored (SpecCatalogChecksum CKS-F2)
        property string algorithm: "SHA-256"
        title: qsTr("Checksum") + " (" + algorithm + ")"
        onClosed: algorithm = "SHA-256"
        standardButtons: Kirigami.Dialog.Close
        preferredWidth: Kirigami.Units.gridUnit * 36
        padding: Kirigami.Units.largeSpacing

        contentItem: ColumnLayout {
            spacing: Kirigami.Units.smallSpacing
            Controls.Label {
                text: exploreChecksumResultDialog.algorithm + ": " + exploreChecksumResultDialog.checksumText
                wrapMode: Text.WrapAnywhere
                Layout.fillWidth: true
                font.family: "monospace"
            }
            Controls.Label {
                text: exploreChecksumResultDialog.wasSaved
                      ? qsTr("Checksum saved to database.")
                      : qsTr("Checksums match.")
                opacity: 0.7
                visible: exploreChecksumResultDialog.algorithm !== "MD5"
            }
            Controls.Button {
                text: qsTr("Copy to Clipboard")
                icon.name: "edit-copy"
                onClicked: {
                    appManager1.copyToClipboard(exploreChecksumResultDialog.checksumText)
                    showPassiveNotification(qsTr("Checksum copied to clipboard"))
                }
            }
        }
    }

    // ── Checksum mismatch dialog ──────────────────────────────────────────
    Kirigami.Dialog {
        id: exploreChecksumMismatchDialog
        property string expectedChecksum: ""
        property string actualChecksum:   ""
        title: qsTr("Checksum Mismatch")
        preferredWidth: Kirigami.Units.gridUnit * 36
        padding: Kirigami.Units.largeSpacing

        // Each button carries a role and the style places it, so every platform
        // gets the order it expects (SpecValidationRules D1/D2). The pair cannot
        // go through customFooterActions: Kirigami builds those as role-less
        // buttons inside this same button box, so they sort after every
        // role-carrying button and would always land right of Cancel.
        footer: Controls.DialogButtonBox {
            background: null   // no grey strip, as in Kirigami's own dialogs
            Controls.Button {
                text: qsTr("Update Checksum")
                icon.name: "document-save"
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.AcceptRole
            }
            Controls.Button {
                text: qsTr("Cancel")
                icon.name: "dialog-cancel"
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.RejectRole
            }
            onAccepted: {
                appManager1.calculateAndSaveChecksum(
                    root._activeFilePath,
                    root._activeFileName,
                    root._activeFolderPath,
                    root.catalogId)
                root._activeChecksum = exploreChecksumMismatchDialog.actualChecksum
                showPassiveNotification(qsTr("Checksum saved to database"))
                exploreChecksumMismatchDialog.close()
            }
            onRejected: exploreChecksumMismatchDialog.close()
        }

        contentItem: ColumnLayout {
            spacing: Kirigami.Units.smallSpacing
            Controls.Label { text: qsTr("Checksums do not match."); font.bold: true }
            Controls.Label { text: qsTr("Expected:"); opacity: 0.7 }
            Controls.Label {
                text: exploreChecksumMismatchDialog.expectedChecksum
                wrapMode: Text.WrapAnywhere
                Layout.fillWidth: true
                font.family: "monospace"
            }
            Controls.Label { text: qsTr("Actual:"); opacity: 0.7 }
            Controls.Label {
                text: exploreChecksumMismatchDialog.actualChecksum
                wrapMode: Text.WrapAnywhere
                Layout.fillWidth: true
                font.family: "monospace"
            }
        }
    }

    // ── Metadata dialog ───────────────────────────────────────────────────
    MetadataDialog { id: metadataDialog }
}
