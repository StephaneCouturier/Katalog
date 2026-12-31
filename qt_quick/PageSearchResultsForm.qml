import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import QtQuick.Dialogs as Dialogs
import QtQuick.Controls   // required for ScrollBar attached property (namespace alias prevents it)
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: pageSearchResults_column

    // The row icon follows the icon size the user chose, shared with K2
    // (THM-F7). The row grows with it: smallMedium + largeSpacing is the
    // table's 30px, so with the option off nothing moves.
    readonly property real rowIconSize: appManager1.biggerIconSize
                                        ? Kirigami.Units.iconSizes.medium
                                        : Kirigami.Units.iconSizes.smallMedium
    readonly property real rowHeight: rowIconSize + Kirigami.Units.largeSpacing
    // rowHeightProvider is not a binding: the table must be told to ask again.
    onRowHeightChanged: tableView.forceLayout()

    spacing: 0

    signal closeRequested()
    // "Explore folder" (SRS-F8): Main.qml opens Explore after Results.
    signal exploreFolderRequested(int deviceId, string folderPath)

    // Set by Main.qml: Results is the last page and no layer covers it. Ctrl+E
    // only acts then (KBS-F5).
    property bool isCurrentPage: false

    // Selection mode (SRS-F24), toggled by the Select action of the page (Main.qml): a
    // left click ticks a row instead of opening it. The ticked results outlive the mode
    // (SRS-F26); every batch action runs on them when there are any (SRS-F13).
    property bool selectionMode: false
    readonly property int  tickedCount: appManager1.searchTickedCount
    readonly property bool showTicks:   selectionMode || tickedCount > 0
    readonly property int  batchCount:  tickedCount > 0 ? tickedCount
                                                        : (newSearch1.properties.filesFoundNumber ?? 0)
    readonly property string hiddenTickedText:
        qsTr("%1 selected result(s) are hidden").arg(appManager1.searchHiddenTickedCount)

    // Persisted column widths (CDT-F12/C9): Name, Directory, Catalog Name.
    // In folders-only results Directory has its own saved width, separate
    // from the file-mode one (SRS-F3, CDT-C9).
    readonly property var persistedColumnKeys: ({
        0: "Search/ColumnWidthName",
        3: foldersOnly ? "Search/ColumnWidthFolderDirectory" : "Search/ColumnWidthDirectory",
        4: "Search/ColumnWidthCatalog" })

    // Folders-only results, defined as K2 does: both boxes ticked (SRS-F4).
    // Name, Size and Date are then empty and hidden (SRS-F1), the folder icon
    // moves to Directory (SRS-F2), and Directory uses its own saved width,
    // fitted to its content on completion while none is saved yet (SRS-F3).
    readonly property bool foldersOnly: !!(newSearch1.properties.searchOnFolderCriteria
                                           && newSearch1.properties.showFoldersOnly)
    readonly property int  iconColumn: foldersOnly ? 3 : 0
    // Switch to the other mode's saved Directory width. Deferred so that
    // persistedColumnKeys, bound to the same property, has been re-evaluated.
    onFoldersOnlyChanged: Qt.callLater(reloadColumnWidths)
    // Fitted only while no folders-only width is saved yet (SRS-F3); the fit
    // is then saved like any other width change.
    function fitDirectoryForFolders() {
        if (!foldersOnly || tableView.rows === 0 || savedColumnWidths[3] !== undefined)
            return
        // After the rows are laid out, so their widths are known.
        Qt.callLater(function() { applicationWindow().fitTableColumn(tableView, headerView, 3) })
    }
    Connections {
        target: appManager1
        function onSearchStateChanged() {
            if (!appManager1.searchIsRunning)
                pageSearchResults_column.fitDirectoryForFolders()
        }
    }
    property var savedColumnWidths: ({})
    function reloadColumnWidths() {
        savedColumnWidths = applicationWindow().loadPersistedColumnWidths(tableView, persistedColumnKeys)
        tableView.forceLayout()
    }
    Connections {   // another collection: its own widths (CDT-F12)
        target: appManager1
        function onDatabaseModeChanged() { pageSearchResults_column.reloadColumnWidths() }
    }

    // Sort state
    property int  sortColumn:    -1
    property bool sortAscending: true

    Component.onCompleted: {
        reloadColumnWidths()
        var col   = appManager1.getSearchSortColumn()
        var order = appManager1.getSearchSortOrder()
        if (col >= 0) {
            pageSearchResults_column.sortColumn    = col
            pageSearchResults_column.sortAscending = (order === 0)
        }
    }

    // ── Helpers ──────────────────────────────────────────────────────────
    function formatFileSize(size) {
        let n = Number(size)
        if (!n || n <= 0)              return ""
        if (n < 1024)                  return n + " B"
        if (n < 1024 * 1024)           return (n / 1024).toFixed(1) + " KiB"
        if (n < 1024 * 1024 * 1024)    return (n / (1024 * 1024)).toFixed(1) + " MiB"
        if (n < 1024 ** 4)             return (n / (1024 ** 3)).toFixed(2) + " GiB"
        return                                (n / (1024 ** 4)).toFixed(2) + " TiB"
    }
    function formatDate(dateStr) {
        let s = String(dateStr ?? "")
        return s.length >= 10 ? s.substring(0, 10) : s
    }
    function formatDuration(secs) {
        let s = Number(secs)
        if (!s || s <= 0) return ""
        let h   = Math.floor(s / 3600)
        let m   = Math.floor((s % 3600) / 60)
        let sec = Math.floor(s % 60)
        return String(h).padStart(2, '0') + ":" + String(m).padStart(2, '0') + ":" + String(sec).padStart(2, '0')
    }

    // Refuse-and-inform when the row's device is not reachable, or the device is
    // but the path is gone, instead of handing the path to the desktop
    // environment and letting it report a generic "does not exist"
    // (SpecDeviceActiveStatus.md DAS-O7 / DAS-F11 / DAS-F13).
    // A row's left-click action, shared by the mouse and Enter (CDT-F7, CDT-C8): ticks or
    // unticks the row in selection mode (SRS-F24, SRS-F29), opens the file otherwise.
    function activateResultRow(row) {
        if (selectionMode) {
            appManager1.toggleSearchResultTicked(row)
            return
        }
        var lm = appManager1.searchSortModel
        let lFileName = String(lm.data(lm.index(row, 0), Qt.DisplayRole) ?? "")
        let lFolder   = String(lm.data(lm.index(row, 3), Qt.DisplayRole) ?? "")
        pageSearchResults_column.openRowFile(row, lFolder + "/" + lFileName)
    }

    // "Explore folder" on a row, shared by the menu entry and Ctrl+E (KBS-C6).
    // Only a row that belongs to a catalog device can be explored (SRS-F7).
    function exploreRowFolder(row) {
        let deviceId = appManager1.searchRowDeviceId(row)
        if (row < 0 || deviceId <= 0)
            return
        var m = appManager1.searchSortModel
        exploreFolderRequested(deviceId, String(m.data(m.index(row, 3), Qt.DisplayRole) ?? ""))
    }

    // Called when a search is run: keyboard focus only, no row is selected
    // (SRS-F11, SRS-C6).
    function focusTable() {
        tableView.forceActiveFocus()
    }

    // A row's context menu, shared by the mouse and the Menu key (CDT-F8).
    // anchorItem null: opens at the pointer; otherwise under that row cell.
    function openResultContextMenu(row, anchorItem) {
        var m = appManager1.searchSortModel
        let fileName    = String(m.data(m.index(row, 0),  Qt.DisplayRole) ?? "")
        let folder      = String(m.data(m.index(row, 3),  Qt.DisplayRole) ?? "")
        let catalogName = String(m.data(m.index(row, 4),  Qt.DisplayRole) ?? "")
        let catalogId   = Number(m.data(m.index(row, 5),  Qt.DisplayRole) ?? -1)
        let checksum    = String(m.data(m.index(row, 19), Qt.DisplayRole) ?? "")
        resultContextMenu.openForRow(row, fileName, folder, checksum, catalogId, catalogName, anchorItem)
    }

    function openRowFile(row, path) {
        if (!appManager1.searchRowDeviceIsActive(row)) {
            showPassiveNotification(qsTr("The device is not active. It may be disconnected, or its path may have changed."), 3000)
            return
        }
        if (!appManager1.pathExists(path)) {
            showPassiveNotification(qsTr("File not found or could not be read"), 3000)
            return
        }
        appManager1.openFile(path)
    }
    function openRowFolder(row, path) {
        if (!appManager1.searchRowDeviceIsActive(row)) {
            showPassiveNotification(qsTr("The device is not active. It may be disconnected, or its path may have changed."), 3000)
            return
        }
        if (!appManager1.pathExists(path)) {
            showPassiveNotification(qsTr("Folder not found."), 3000)
            return
        }
        appManager1.openFolder(path)
    }

    // CSV export result: the path stays readable and opens the file when
    // clicked, as K2's dialog link did (SRS-F9 / SRS-C4).
    function showExportedFile(path) {
        exportMessage.filePath = path
        exportMessage.text = qsTr("Exported to: %1").arg(
            "<a href=\"file\">" + path.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;") + "</a>")
        exportMessage.visible = true
    }

    Kirigami.InlineMessage {
        id: exportMessage
        property string filePath: ""
        Layout.fillWidth: true
        Layout.margins: Kirigami.Units.smallSpacing
        type: Kirigami.MessageType.Positive
        showCloseButton: true
        visible: false
        onLinkActivated: appManager1.openFile(filePath)
    }

    // ── Device path ──────────────────────────────────────────────────────
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: devicePathLabel.implicitHeight + Kirigami.Units.largeSpacing * 2
        color: Kirigami.Theme.backgroundColor

        RowLayout {
            anchors {
                left: parent.left; right: parent.right
                verticalCenter: parent.verticalCenter
                leftMargin:  Kirigami.Units.largeSpacing
                rightMargin: Kirigami.Units.largeSpacing
                topMargin: Kirigami.Units.largeSpacing
                bottomMargin: Kirigami.Units.largeSpacing
            }
            spacing: Kirigami.Units.smallSpacing
            Kirigami.Icon {
                source: "drive-harddisk"
                implicitWidth:  Kirigami.Units.iconSizes.smallMedium
                implicitHeight: Kirigami.Units.iconSizes.smallMedium
                opacity: 0.7
            }
            Controls.Label {
                id: devicePathLabel
                text: newSearch1.properties.devicePath ?? ""
                elide: Text.ElideLeft
                Layout.fillWidth: true
                opacity: 0.8
            }
        }
    }

    // ── Summary bar ──────────────────────────────────────────────────────
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: summaryRow.implicitHeight + Kirigami.Units.largeSpacing * 2
        color: Kirigami.Theme.backgroundColor

        RowLayout {
            id: summaryRow
            anchors {
                left: parent.left;  right: parent.right
                verticalCenter: parent.verticalCenter
                leftMargin:  Kirigami.Units.largeSpacing
                rightMargin: Kirigami.Units.largeSpacing
            }
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Icon {
                source: "edit-find"
                implicitWidth:  Kirigami.Units.iconSizes.small
                implicitHeight: Kirigami.Units.iconSizes.small
            }

            Controls.Label {
                font.bold: true
                text: {
                    let n = Number(newSearch1.properties.filesFoundNumber ?? 0).toLocaleString(Qt.locale(), "f", 0)
                    if (newSearch1.properties.searchOnDuplicates)
                        return qsTr("%1 duplicate(s) found").arg(n)
                    if (newSearch1.properties.searchOnDifferences)
                        return qsTr("%1 difference(s) found").arg(n)
                    if (pageSearchResults_column.foldersOnly)   // SRS-F4
                        return qsTr("%1 folder(s) found").arg(n)
                    return qsTr("%1 file(s) found").arg(n)
                }
            }

            Controls.Label { text: "·"; opacity: 0.4; visible: (newSearch1.properties.filesFoundTotalSize ?? 0) > 0 }
            Controls.Label {
                visible: (newSearch1.properties.filesFoundTotalSize ?? 0) > 0
                text: qsTr("Total: %1").arg(formatFileSize(newSearch1.properties.filesFoundTotalSize))
            }

            Controls.Label { text: "·"; opacity: 0.4; visible: (newSearch1.properties.filesFoundMinSize ?? 0) > 0 }
            Controls.Label {
                visible: (newSearch1.properties.filesFoundMinSize ?? 0) > 0
                text: qsTr("Min: %1   Max: %2")
                      .arg(formatFileSize(newSearch1.properties.filesFoundMinSize))
                      .arg(formatFileSize(newSearch1.properties.filesFoundMaxSize))
                opacity: 0.8
            }
            Controls.Label {
                text: {
                    let d1 = formatDate(newSearch1.properties.filesFoundMinDate)
                    let d2 = formatDate(newSearch1.properties.filesFoundMaxDate)
                    if (d1 && d1 === d2) return "  " + d1
                    if (d1 && d2)        return "  " + d1 + " – " + d2
                    return ""
                }
                opacity: 0.7
            }

            Item { Layout.fillWidth: true }


            ComboBoxFitted {
                id: batchActionCombo
                rowLeadingWidth: Kirigami.Units.iconSizes.small + Kirigami.Units.smallSpacing * 2  // row icon
                textRole: "text"
                valueRole: "value"
                displayText: ""
                model: [
                    { text: qsTr("Export to CSV"),     value: "csv",              iconName: "document-save"    },
                    { text: qsTr("Export to Catalog"), value: "catalog",          iconName: "media-optical"    },
                    { text: qsTr("Copy files"),        value: "copy-files",       iconName: "edit-copy"        },
                    { text: qsTr("Move files"),        value: "move-files",       iconName: "archive-extract"  },
                    { text: qsTr("Open with"),         value: "open-with",        iconName: "system-run"       },
                    { text: qsTr("Verify Checksums"),  value: "verify-checksums", iconName: "dialog-ok-apply"  },
                    { text: qsTr("Extract Metadata"),  value: "get-metadata",     iconName: "video-mp4"        },
                    { text: qsTr("Move to Trash"),     value: "trash",            iconName: "user-trash"       },
                    { text: qsTr("Delete"),            value: "delete",           iconName: "edit-delete"      }
                ].filter(m => m.value !== "open-with" || appManager1.canOpenWithApplication())   // SRS-C9
                delegate: Controls.ItemDelegate {
                    width:  ListView.view ? ListView.view.width : batchActionCombo.width  // fills the list, which may be wider than the box
                    height: modelData.value === "---" ? 9 : implicitHeight
                    text:      modelData.value === "---" ? "" : modelData.text
                    icon.name: modelData.value === "---" ? "" : modelData.iconName
                    highlighted: batchActionCombo.highlightedIndex === index
                    // Permanent deletion is greyed unless enabled in Settings.
                    // "trash" is deliberately not gated: it is recoverable.
                    // Copy files, Move files and Open with are greyed out in folders-only results
                    // (SRS-F12, SRS-F18, SRS-F21).
                    // Move files is not gated by deletion: every file is moved, none lost.
                    enabled: modelData.value !== "---"
                             && (modelData.value !== "delete" || appManager1.allowFileDeletion)
                             && ((modelData.value !== "copy-files" && modelData.value !== "move-files"
                                  && modelData.value !== "open-with"
                                  && modelData.value !== "trash" && modelData.value !== "delete")
                                 || !pageSearchResults_column.foldersOnly)   // SRS-F12, SRS-F20
                    background: Rectangle {
                        color: modelData.value === "---"
                               ? Kirigami.Theme.backgroundColor
                               : (highlighted ? applicationWindow().selectionHighlightColor : "transparent")
                    }
                    Kirigami.Separator {
                        visible: modelData.value === "---"
                        anchors.centerIn: parent
                        width: parent.width - Kirigami.Units.largeSpacing * 2
                    }
                }
                contentItem: RowLayout {
                    function positionToRectangle(pos) { return Qt.rect(0, 0, 0, 0) }
                    property int selectionStart: 0
                    spacing: Kirigami.Units.smallSpacing
                    Item { width: Kirigami.Units.smallSpacing }
                    Kirigami.Icon {
                        source: {
                            let m = batchActionCombo.currentIndex >= 0
                                    ? batchActionCombo.model[batchActionCombo.currentIndex] : null
                            return (m && m.value !== "---") ? m.iconName : ""
                        }
                        implicitWidth:  Kirigami.Units.iconSizes.small
                        implicitHeight: Kirigami.Units.iconSizes.small
                    }
                    Controls.Label {
                        //text: batchActionCombo.displayText
                        text: batchActionCombo.currentIndex >= 0
                              ? batchActionCombo.model[batchActionCombo.currentIndex].text : ""
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            IconButton {
                icon.name: "document-export"
                text: pageSearchResults_column.tickedCount > 0 ? qsTr("Run process on selected results")
                                                               : qsTr("Run process on all results")
                // In the mode, nothing ticked means nothing to run on (SRS-F13)
                enabled: pageSearchResults_column.batchCount > 0
                         && (!pageSearchResults_column.selectionMode || pageSearchResults_column.tickedCount > 0)
                onClicked: {
                    let action = batchActionCombo.currentValue
                    if (action === "---") return
                    if (action === "csv") {
                        let path = appManager1.exportSearchResultsToCSV()
                        if (path)
                            pageSearchResults_column.showExportedFile(path)
                        else
                            showPassiveNotification(qsTr("Export failed — no results or write error"))
                    } else if (action === "copy-files") {
                        if (!pageSearchResults_column.foldersOnly)
                            applicationWindow().startCopyFiles()
                    } else if (action === "move-files") {
                        if (!pageSearchResults_column.foldersOnly)
                            applicationWindow().startMoveFiles()
                    } else if (action === "open-with") {
                        if (!pageSearchResults_column.foldersOnly)
                            openWithDialog.open()
                    } else if (action === "catalog") {
                        let name = appManager1.exportSearchResultsAsCatalog()
                        if (name)
                            showPassiveNotification(qsTr("Results exported to catalog: %1").arg(name))
                        else
                            showPassiveNotification(qsTr("Export failed — no results or database error"))
                    } else if ((action === "trash" || action === "delete")
                               && pageSearchResults_column.foldersOnly) {
                        return   // no deletion of folders from results (SRS-F20)
                    } else {
                        batchConfirmDialog.batchAction = action
                        batchConfirmDialog.open()
                    }
                }
            }
        }
    }

    // ── Ticked results (SRS-F25, SRS-F26) ────────────────────────────────
    Flow {   // wraps on a narrow window
        Layout.fillWidth: true
        Layout.leftMargin:   Kirigami.Units.largeSpacing
        Layout.rightMargin:  Kirigami.Units.largeSpacing
        Layout.bottomMargin: Kirigami.Units.smallSpacing
        visible: pageSearchResults_column.showTicks
        spacing: Kirigami.Units.smallSpacing

        Controls.Label {
            height: tickNoneButton.height
            verticalAlignment: Text.AlignVCenter
            rightPadding: Kirigami.Units.smallSpacing
            text: qsTr("%1 selected").arg(
                      Number(pageSearchResults_column.tickedCount).toLocaleString(Qt.locale(), "f", 0))
        }
        Controls.Button {
            text: qsTr("All")
            visible: pageSearchResults_column.selectionMode
            enabled: tableView.rows > 0
            onClicked: appManager1.tickShownSearchResults()
        }
        Controls.Button {
            id: tickNoneButton
            text: qsTr("None")
            enabled: pageSearchResults_column.tickedCount > 0
            onClicked: appManager1.clearTickedSearchResults()
        }
    }

    Kirigami.Separator {
        Layout.fillWidth: true
        //color: Kirigami.Theme.separatorColor
        color: Kirigami.Theme.alternateBackgroundColor
    }

    // ── Column headers + Table ───────────────────────────────────────────
    Item {
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true

        Controls.HorizontalHeaderView {
            id: headerView
            anchors { top: parent.top; left: parent.left; right: parent.right }
            syncView: tableView
            clip: true
            implicitHeight: 34
            resizableColumns: true

                delegate: Rectangle {
                    required property int    column
                    required property string display
                    color: Kirigami.Theme.backgroundColor
                    implicitHeight: headerView.implicitHeight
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
                        text: pageSearchResults_column.sortColumn === column
                              ? (pageSearchResults_column.sortAscending ? "▲" : "▼") : ""
                        color: Kirigami.Theme.textColor
                    }

                    Rectangle {//Vertical separator
                        anchors { top: parent.top; bottom: parent.bottom; right: parent.right }
                        width: 1
                        color: Kirigami.Theme.separatorColor ?? "transparent"
                    }

                    TapHandler {
                        onTapped: function(eventPoint) {
                            // A divider tap fits a column and never sorts (CDT-C6).
                            if (applicationWindow().headerTapped(tableView, headerView, column,
                                                                 parent.width, eventPoint.position.x))
                                return
                            tableView.selectedRow = -1
                            if (pageSearchResults_column.sortColumn === column) {
                                pageSearchResults_column.sortAscending = !pageSearchResults_column.sortAscending
                            } else {
                                pageSearchResults_column.sortColumn    = column
                                pageSearchResults_column.sortAscending = true
                            }
                            appManager1.sortSearch(pageSearchResults_column.sortColumn,
                                                   pageSearchResults_column.sortAscending ? 0 : 1)
                        }
                    }
                }
            }

        Kirigami.Separator {
            id: headerSep
            anchors { top: headerView.bottom; left: parent.left; right: parent.right }
        }

        Rectangle { // List background (empty area)
            anchors.fill: tableView
            color: applicationWindow().listBackgroundColor
        }

        TableView {
            id: tableView
            // Stops above the horizontal bar rather than running under it. The
            // attached ScrollBar.horizontal anchors itself to this view's own
            // bottom, so it always floats over the last row whatever margin is
            // applied; the bar therefore lives outside the view, below it.
            anchors { top: headerSep.bottom; left: parent.left; right: parent.right
                      bottom: horizontalScrollBar.top }
                // Without this the view paints rows past its own bottom edge, and
                // the scroll bar below — a later sibling, so drawn on top — cut
                // through the row hanging over it. Only visible mid-list: at the
                // end of the content there is no overhanging row.
                clip: true
                columnSpacing: 0
                rowSpacing: 0
                model: appManager1.searchSortModel

                property int selectedRow: -1

                ScrollBar.vertical:   ScrollBar { policy: ScrollBar.AsNeeded }

                rowHeightProvider: function(row) { return pageSearchResults_column.rowHeight }

                // Keyboard navigation (CDT-F5–F11), shared in Main.qml.
                activeFocusOnTab: true
                Keys.onPressed: function(event) {
                    applicationWindow().tableKeyPressed(tableView, event, {
                        activate: function(r) { pageSearchResults_column.activateResultRow(r) },
                        openMenu: function(r) {
                            pageSearchResults_column.openResultContextMenu(
                                r, tableView.itemAtCell(tableView.leftColumn, r))
                        },
                        nameAt: function(r) {
                            let m = appManager1.searchSortModel
                            // Name is hidden in folders-only results: match Directory (CDT-F9).
                            return m.data(m.index(r, pageSearchResults_column.foldersOnly ? 3 : 0), Qt.DisplayRole)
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
                        total += Math.max(0, tableView.columnWidthProvider(c))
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
                    onTriggered: pageSearchResults_column.savedColumnWidths =
                        applicationWindow().savePersistedColumnWidths(tableView, pageSearchResults_column.persistedColumnKeys,
                                                                      pageSearchResults_column.savedColumnWidths)
                }
                onColumnsChanged: contentWidth = columnsTotalWidth()

                // A hidden column (default width 0) stays hidden whatever width
                // Qt's drag-resize gives it: grabbing just right of a divider that
                // hidden columns share resizes a hidden one (measured), which made
                // it appear. Other columns: the user's width, else the default.
                columnWidthProvider: function(column) {
                    const d = defaultColumnWidth(column)
                    if (d === 0) return 0
                    const w = tableView.explicitColumnWidth(column)
                    return w >= 0 ? w : d
                }

                function defaultColumnWidth(column) {
                    switch (column) {
                        // Name, Size and Date are hidden in folders-only results (SRS-F1).
                        case  0: return pageSearchResults_column.foldersOnly ? 0
                                        : pageSearchResults_column.savedColumnWidths[0] ?? 250  // Name (CDT-F12)
                        case  1: return pageSearchResults_column.foldersOnly ? 0 : 90   // Size
                        case  2: return pageSearchResults_column.foldersOnly ? 0 : 140  // Date
                        case  3: return pageSearchResults_column.savedColumnWidths[3] ?? 320  // Directory, per mode (CDT-F12, SRS-F3)
                        case  4: return pageSearchResults_column.savedColumnWidths[4] ?? 140  // Catalog Name (CDT-F12)
                        case  5: return 0    // Catalog ID (hidden — used by the code, not shown)
                        case  6: return 0    // orderValue (hidden)
                        case  7: return 0    // Path (hidden)
                        case  8: return 80   // File Type
                        case  9: return 140  // MIME Type
                        case 10: return 60   // Width (merged image + video)
                        case 11: return 60   // Height (merged image + video)
                        case 12: return 80   // Duration (merged video + audio)
                        case 13: return 0    // Video Width  (merged into Width, hidden — matches K2)
                        case 14: return 0    // Video Height (merged into Height, hidden — matches K2)
                        case 15: return 0    // Audio Duration (merged into Duration, hidden — matches K2)
                        case 16: return 140  // Artist
                        case 17: return 140  // Album
                        case 18: return 140  // Title
                        case 19: return 260  // Checksum (SHA256)
                        case 20: return 130  // Checksum Date
                    }
                    return 100
                }

                delegate: Rectangle {
                    required property int     row
                    required property int     column
                    required property var     display
                    required property string  fileType
                    required property bool    ticked
                    implicitHeight: pageSearchResults_column.rowHeight
                    // Full, unelided content width, read by the double-click fit (CDT-F4).
                    implicitWidth: cellLabel.x + cellLabel.implicitWidth + 4

                    function iconForType(ft) {
                        switch (ft) {
                            case "folder": return "folder"
                            case "audio":  return "audio-x-mpeg"
                            case "image":  return "image-jpeg"
                            case "video":  return "video-mp4"
                            case "text":   return "view-list-text"
                            case "other":  return "document-open"
                            default:       return "application-x-zerosize"
                        }
                    }

                    // Selected row and the alternating pair both follow the
                    // desktop — see applicationWindow() for the definitions.
                    // Even rows sit on the desktop's View surface, odd ones on
                    // the Window background beside it (SpecTheme THM-F1/F2/F3).
                    color: tableView.selectedRow === row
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

                    // Tick box, in the same column as the icon. The row's MouseArea takes
                    // the clicks; greyed out of the mode, where a click opens the file.
                    Controls.CheckBox {
                        id: tickBox
                        visible: pageSearchResults_column.showTicks
                                 && column === pageSearchResults_column.iconColumn
                        anchors { left: parent.left; verticalCenter: parent.verticalCenter; leftMargin: 4 }
                        checked: ticked
                        enabled: pageSearchResults_column.selectionMode
                        focusPolicy: Qt.NoFocus
                    }

                    // File type icon (column 0 only)
                    Kirigami.Icon {
                        id: fileTypeIcon
                        // Name, or Directory in folders-only results (SRS-F2).
                        visible: column === pageSearchResults_column.iconColumn
                        anchors {
                            left: tickBox.visible ? tickBox.right : parent.left
                            verticalCenter: parent.verticalCenter
                            leftMargin: tickBox.visible ? 2 : 6
                        }
                        source: iconForType(fileType)
                        implicitWidth:  pageSearchResults_column.rowIconSize
                        implicitHeight: pageSearchResults_column.rowIconSize
                    }

                    Controls.Label {
                        id: cellLabel
                        anchors {
                            left: column === pageSearchResults_column.iconColumn ? fileTypeIcon.right : parent.left
                            right: parent.right
                            verticalCenter: parent.verticalCenter
                            leftMargin:  column === pageSearchResults_column.iconColumn ? 4 : 6
                            rightMargin: 4
                        }
                        text: {
                            // Merged metadata columns combine two source columns per row
                            // (image∥video for size, video∥audio for duration), matching K2's
                            // FilesView. The primary value arrives as `display`; the secondary
                            // is read from its sibling column. Do this in QML because `display`
                            // exposes the raw per-column value, not FilesView's merged output.
                            let m = appManager1.searchSortModel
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
                                return formatDuration(d)
                            }
                            if (display === undefined || display === null) return ""
                            if (column === 1)  return formatFileSize(Number(display))
                            return String(display)
                        }
                        horizontalAlignment: (column === 1 || column === 12 || column === 15)
                                             ? Text.AlignRight : Text.AlignLeft
                        color: tableView.selectedRow === row
                               ? Kirigami.Theme.highlightedTextColor
                               : Kirigami.Theme.textColor
                        elide: (column === 3 || column === 7) ? Text.ElideLeft : Text.ElideRight
                        clip: true
                    }

                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onClicked: function(mouse) {
                            tableView.selectedRow = row
                            tableView.forceActiveFocus()   // keyboard follows the click (CDT-F5)
                            if (mouse.button === Qt.LeftButton)
                                pageSearchResults_column.activateResultRow(row)
                            if (mouse.button === Qt.RightButton)
                                pageSearchResults_column.openResultContextMenu(row, null)
                        }
                        onPressAndHold: {
                            tableView.selectedRow = row
                            tableView.forceActiveFocus()
                            pageSearchResults_column.openResultContextMenu(row, null)
                        }
                    }
                }
        }

        // Its own item along the bottom edge, so it occupies space instead of
        // floating over the table. Driven by the table rather than attached to
        // it, and collapsed to nothing when the columns already fit.
        ScrollBar {
            id: horizontalScrollBar
            orientation: Qt.Horizontal
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }

            readonly property bool overflowing: tableView.contentWidth > tableView.width
            visible: overflowing
            height: overflowing ? implicitHeight : 0

            size:     tableView.width / Math.max(1, tableView.contentWidth)
            position: tableView.contentX / Math.max(1, tableView.contentWidth)
            onPositionChanged: {
                if (pressed)
                    tableView.contentX = position * tableView.contentWidth
            }
        }
    }

    // ── Context menu ─────────────────────────────────────────────────────
    Controls.Menu {
        id: resultContextMenu
        property string fileName:    ""
        property string folder:      ""
        property string fullPath:    ""
        property string checksum:    ""
        property int    catalogId:   -1
        property string catalogName: ""
        property int    row:         -1

        function openForRow(r, name, dir, cksum, catId, catName, anchorItem) {
            row         = r
            fileName    = name
            folder      = dir
            fullPath    = dir + "/" + name
            checksum    = cksum
            catalogId   = catId
            catalogName = catName
            if (anchorItem)
                popup(anchorItem, 0, anchorItem.height)
            else
                popup()
        }

        Controls.MenuItem {
            text: resultContextMenu.fileName || qsTr("(no selection)")
            enabled: false
            font.bold: true
        }
        Controls.MenuSeparator {}
        Controls.MenuItem {
            text: qsTr("Open file")
            icon.name: "document-open"
            enabled: resultContextMenu.fileName !== ""
            onTriggered: pageSearchResults_column.openRowFile(resultContextMenu.row, resultContextMenu.fullPath)
        }
        Controls.MenuItem {
            text: qsTr("Open folder")
            icon.name: "document-open"
            enabled: resultContextMenu.folder !== ""
            onTriggered: pageSearchResults_column.openRowFolder(resultContextMenu.row, resultContextMenu.folder)
        }
        Controls.MenuItem {
            id: exploreMenuItem
            // Only a row that belongs to a catalog device can be explored
            // (SRS-F7); a search run directly on a disk folder has none.
            readonly property int deviceId: appManager1.searchRowDeviceId(resultContextMenu.row)
            // The Action carries Ctrl+E, so the style shows its hint (KBS-F6).
            // Its shortcut stays live while the menu is closed (measured) and
            // then serves the table's selected row (KBS-F5); one registration
            // only, so no ambiguous duplicate. The trigger source tells a menu
            // click from the key.
            action: Controls.Action {
                text: qsTr("Explore folder")
                icon.name: "view-list-tree"
                shortcut: "Ctrl+E"
                enabled: !resultContextMenu.visible || exploreMenuItem.deviceId > 0
                onTriggered: function(source) {
                    if (source === exploreMenuItem)
                        pageSearchResults_column.exploreRowFolder(resultContextMenu.row)
                    else if (!resultContextMenu.visible && pageSearchResults_column.isCurrentPage)
                        pageSearchResults_column.exploreRowFolder(tableView.selectedRow)
                }
            }
        }
        Controls.MenuSeparator {}
        Controls.MenuItem {
            text: qsTr("Show extended metadata (JSON)")
            icon.name: "configure"
            readonly property bool hasMetadata:
                resultContextMenu.catalogName !== "" &&
                resultContextMenu.catalogName !== "Connected" &&
                appManager1.catalogIncludesExtendedMetadata(resultContextMenu.catalogId)
            visible: hasMetadata
            height:  hasMetadata ? implicitHeight : 0
            onTriggered: {
                let fields = appManager1.getFileMetadataParsedFields(
                    resultContextMenu.catalogId,
                    resultContextMenu.fileName,
                    resultContextMenu.folder)
                if (fields.length > 0) {
                    metadataDialog.fields    = fields
                    metadataDialog.jsonText  = appManager1.getFileMetadataJson(
                        resultContextMenu.catalogId,
                        resultContextMenu.fileName,
                        resultContextMenu.folder)
                    metadataDialog.fileLabel = resultContextMenu.fileName
                    metadataDialog.open()
                } else {
                    showPassiveNotification(qsTr("No extended metadata available"))
                }
            }
        }
        Controls.MenuSeparator {
            readonly property bool hasMetadata:
                resultContextMenu.catalogName !== "" &&
                resultContextMenu.catalogName !== "Connected" &&
                appManager1.catalogIncludesExtendedMetadata(resultContextMenu.catalogId)
            visible: hasMetadata
            height:  hasMetadata ? implicitHeight : 0
        }
        // Copy entries, shortest copied text first, as in Explore (SRS-F5).
        Controls.MenuItem {
            text: qsTr("Copy file name without extension")
            icon.name: "edit-copy"
            enabled: !pageSearchResults_column.foldersOnly   // folder rows have no file (SRS-F6)
            onTriggered: {
                let n = resultContextMenu.fileName
                let dot = n.lastIndexOf(".")
                appManager1.copyToClipboard(dot > 0 ? n.substring(0, dot) : n)
                showPassiveNotification(qsTr("File name copied to clipboard"))
            }
        }
        Controls.MenuItem {
            text: qsTr("Copy file name with extension")
            icon.name: "edit-copy"
            enabled: !pageSearchResults_column.foldersOnly   // folder rows have no file (SRS-F6)
            onTriggered: {
                appManager1.copyToClipboard(resultContextMenu.fileName)
                showPassiveNotification(qsTr("File name copied to clipboard"))
            }
        }
        Controls.MenuItem {
            text: qsTr("Copy folder path")
            icon.name: "edit-copy"
            onTriggered: {
                appManager1.copyToClipboard(resultContextMenu.folder)
                showPassiveNotification(qsTr("Folder path copied to clipboard"))
            }
        }
        Controls.MenuItem {
            text: qsTr("Copy file absolute path")
            icon.name: "edit-copy"
            enabled: !pageSearchResults_column.foldersOnly   // folder rows have no file (SRS-F6)
            onTriggered: {
                appManager1.copyToClipboard(resultContextMenu.fullPath)
                showPassiveNotification(qsTr("Full path copied to clipboard"))
            }
        }
        Controls.MenuSeparator {}
        Controls.MenuItem {
            text: qsTr("Calculate Checksum") + " (SHA-256)"
            icon.name: "configure"
            visible: resultContextMenu.checksum === ""
            height:  resultContextMenu.checksum === "" ? implicitHeight : 0
            onTriggered: {
                let cksum = appManager1.calculateAndSaveChecksum(
                    resultContextMenu.fullPath,
                    resultContextMenu.fileName,
                    resultContextMenu.folder,
                    resultContextMenu.catalogId)
                if (cksum.length > 0) {
                    resultContextMenu.checksum = cksum
                    checksumResultDialog.checksumText = cksum
                    checksumResultDialog.wasSaved = resultContextMenu.catalogId > 0
                    checksumResultDialog.open()
                } else {
                    showPassiveNotification(qsTr("File not found or could not be read"))
                }
            }
        }
        Controls.MenuItem {
            text: qsTr("Copy Checksum")
            icon.name: "edit-copy"
            visible: resultContextMenu.checksum !== ""
            height:  resultContextMenu.checksum !== "" ? implicitHeight : 0
            onTriggered: {
                appManager1.copyToClipboard(resultContextMenu.checksum)
                showPassiveNotification(qsTr("Checksum copied to clipboard"))
            }
        }
        Controls.MenuItem {
            text: qsTr("Verify Checksum") + " (SHA-256)"
            icon.name: "configure"
            visible: resultContextMenu.checksum !== ""
            height:  resultContextMenu.checksum !== "" ? implicitHeight : 0
            onTriggered: {
                let result = appManager1.verifyFileChecksum(
                    resultContextMenu.fullPath,
                    resultContextMenu.checksum)
                if (result === "match") {
                    checksumResultDialog.checksumText = resultContextMenu.checksum
                    checksumResultDialog.wasSaved = false
                    checksumResultDialog.open()
                } else if (result.startsWith("mismatch:")) {
                    checksumMismatchDialog.expectedChecksum = resultContextMenu.checksum
                    checksumMismatchDialog.actualChecksum   = result.substring(9)
                    checksumMismatchDialog.open()
                } else {
                    showPassiveNotification(qsTr("Error: ") + result.substring(6))
                }
            }
        }
        Controls.MenuItem {
            text: qsTr("Calculate Checksum") + " (MD5)"
            icon.name: "configure"
            enabled: !pageSearchResults_column.foldersOnly   // folder rows have no file (SRS-F6)
            onTriggered: {
                let cksum = appManager1.calculateChecksumMd5(resultContextMenu.fullPath)
                if (cksum.length > 0) {
                    checksumResultDialog.algorithm    = "MD5"
                    checksumResultDialog.checksumText = cksum
                    checksumResultDialog.open()
                } else {
                    showPassiveNotification(qsTr("File not found or could not be read"))
                }
            }
        }
        Controls.MenuSeparator {}
        Controls.MenuItem {
            text: qsTr("Move to Trash")
            icon.name: "user-trash"
            enabled: resultContextMenu.fileName !== "" && !pageSearchResults_column.foldersOnly   // SRS-F20
            onTriggered: {
                if (appManager1.moveFileToTrash(resultContextMenu.fullPath, resultContextMenu.catalogId)) {
                    showPassiveNotification(qsTr("File moved to trash"))
                    appManager1.removeSearchResult(resultContextMenu.fullPath, resultContextMenu.catalogId)
                } else
                    showPassiveNotification(qsTr("Could not move file to trash"))
            }
        }
        Controls.MenuItem {
            text: qsTr("Delete file")
            icon.name: "edit-delete"
            // Greyed rather than hidden while permanent deletion is switched off,
            // so the action stays discoverable and the setting can be found.
            enabled: resultContextMenu.fileName !== "" && appManager1.allowFileDeletion
                     && !pageSearchResults_column.foldersOnly   // SRS-F20
            onTriggered: {
                deleteFileDialog.open()
            }
        }
    }

    // ── Metadata dialog ───────────────────────────────────────────────────
    MetadataDialog { id: metadataDialog }

    // ── Checksum result dialog ────────────────────────────────────────────
    Kirigami.Dialog {
        id: checksumResultDialog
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
                text: checksumResultDialog.algorithm + ": " + checksumResultDialog.checksumText
                wrapMode: Text.WrapAnywhere
                Layout.fillWidth: true
                font.family: "monospace"
            }
            Controls.Label {
                text: checksumResultDialog.wasSaved
                      ? qsTr("Checksum saved to database.")
                      : qsTr("Checksums match.")
                opacity: 0.7
                visible: checksumResultDialog.algorithm !== "MD5"
            }
            Controls.Button {
                text: qsTr("Copy to Clipboard")
                icon.name: "edit-copy"
                onClicked: {
                    appManager1.copyToClipboard(checksumResultDialog.checksumText)
                    showPassiveNotification(qsTr("Checksum copied to clipboard"))
                }
            }
        }
    }

    // ── Checksum mismatch dialog ──────────────────────────────────────────
    Kirigami.Dialog {
        id: checksumMismatchDialog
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
                    resultContextMenu.fullPath,
                    resultContextMenu.fileName,
                    resultContextMenu.folder,
                    resultContextMenu.catalogId)
                resultContextMenu.checksum = checksumMismatchDialog.actualChecksum
                showPassiveNotification(qsTr("Checksum saved to database"))
                checksumMismatchDialog.close()
            }
            onRejected: checksumMismatchDialog.close()
        }

        contentItem: ColumnLayout {
            spacing: Kirigami.Units.smallSpacing
            Controls.Label { text: qsTr("Checksums do not match."); font.bold: true }
            Controls.Label { text: qsTr("Expected:"); opacity: 0.7 }
            Controls.Label {
                text: checksumMismatchDialog.expectedChecksum
                wrapMode: Text.WrapAnywhere
                Layout.fillWidth: true
                font.family: "monospace"
            }
            Controls.Label { text: qsTr("Actual:"); opacity: 0.7 }
            Controls.Label {
                text: checksumMismatchDialog.actualChecksum
                wrapMode: Text.WrapAnywhere
                Layout.fillWidth: true
                font.family: "monospace"
            }
        }
    }

    // ── Delete confirmation dialog ────────────────────────────────────────
    Kirigami.Dialog {
        id: deleteFileDialog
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
                if (appManager1.deleteSingleFile(resultContextMenu.fullPath, resultContextMenu.catalogId)) {
                    showPassiveNotification(qsTr("File deleted"))
                    appManager1.removeSearchResult(resultContextMenu.fullPath, resultContextMenu.catalogId)
                } else
                    showPassiveNotification(qsTr("Could not delete file"))
                deleteFileDialog.close()
            }
            onRejected: deleteFileDialog.close()
        }

        contentItem: ColumnLayout {
            Controls.Label {
                Layout.fillWidth: true
                text: qsTr("Permanently delete this file? This cannot be undone.\n\n%1")
                      .arg(resultContextMenu.fullPath)
                wrapMode: Text.WordWrap
            }
        }
    }

    // ── Batch action bar ─────────────────────────────────────────────────
    Kirigami.Separator { Layout.fillWidth: true }

    // Ticked results hidden by a filter (SRS-F28): beside the filter field when it fits
    // there, else on its own line above it.
    Controls.Label {
        Layout.fillWidth: true
        Layout.leftMargin:  Kirigami.Units.largeSpacing
        Layout.rightMargin: Kirigami.Units.largeSpacing
        Layout.topMargin:   Kirigami.Units.smallSpacing
        visible: appManager1.searchHiddenTickedCount > 0 && !footerRow.hiddenTickedFits
        text: pageSearchResults_column.hiddenTickedText
        color: Kirigami.Theme.neutralTextColor
        wrapMode: Text.WordWrap
    }

    RowLayout {
        id: footerRow
        // Against the page's width, as this row grows past it on a narrow window
        readonly property bool hiddenTickedFits:
            hiddenTickedLabel.implicitWidth <= pageSearchResults_column.width
                                               - Kirigami.Units.largeSpacing * 2 - resultsNameFilter.width
                                               - catalogFilterButton.width - spacing * 3
        Layout.fillWidth: true
        Layout.leftMargin:  Kirigami.Units.largeSpacing
        Layout.rightMargin: Kirigami.Units.largeSpacing
        Layout.topMargin:    Kirigami.Units.smallSpacing
        Layout.bottomMargin: Kirigami.Units.smallSpacing
        spacing: Kirigami.Units.smallSpacing

        // Footer filters (SpecSearchResultsFilters.md). Both narrow the rows
        // already on screen: nothing here re-runs a search, and nothing here
        // touches the application-wide Selection (SRF-C1).
        Kirigami.SearchField {
            id: resultsNameFilter
            Layout.preferredWidth: Kirigami.Units.gridUnit * 14
            // The toolkit's own placeholder, translated by Kirigami itself, so
            // this field costs no translation slot (SRF-C3).
            onTextChanged: appManager1.searchNameFilter = text

            // New results clear the filters (SRF-F7); follow that here so the
            // field cannot show text that is no longer being applied.
            Connections {
                target: appManager1
                function onSearchFiltersChanged() {
                    if (resultsNameFilter.text !== appManager1.searchNameFilter)
                        resultsNameFilter.text = appManager1.searchNameFilter
                }
            }
        }

        Controls.Label {
            id: hiddenTickedLabel
            visible: appManager1.searchHiddenTickedCount > 0 && footerRow.hiddenTickedFits
            text: pageSearchResults_column.hiddenTickedText
            color: Kirigami.Theme.neutralTextColor
        }

        Item { Layout.fillWidth: true }

        // Several catalogs can be ticked in one visit: a Menu closes on every
        // activation, so selecting three would mean opening it three times -
        // the friction that made the previous single-select list feel broken
        // (SRF-F9). Every catalog starts ticked; ticked means shown (SRF-F5).
        Controls.Button {
            id: catalogFilterButton
            enabled: appManager1.searchCatalogsFound.length > 0
            // Deliberately no `text` and no `icon.name`: the desktop style
            // paints those itself through QStyle, and with a custom contentItem
            // both would be drawn, one over the other. The label lives in the
            // property below and is rendered only by the contentItem.
            Layout.preferredWidth: Kirigami.Units.gridUnit * 16
            contentItem: RowLayout {
                spacing: Kirigami.Units.smallSpacing
                Kirigami.Icon {
                    source: "media-optical"
                    // A custom contentItem replaces the style's own padding, so
                    // the icon would otherwise sit flush against the frame.
                    Layout.leftMargin: Kirigami.Units.smallSpacing
                    implicitWidth:  Kirigami.Units.iconSizes.small
                    implicitHeight: Kirigami.Units.iconSizes.small
                    Layout.alignment: Qt.AlignVCenter
                }
                Controls.Label {
                    Layout.fillWidth: true
                    text: catalogFilterButton.labelText
                    elide: Text.ElideRight
                    verticalAlignment: Text.AlignVCenter
                }
            }
            // Always the wording plus the number of ticked catalogs, which is
            // generated rather than translatable text (SRF-F10 / SRF-C3).
            readonly property string labelText:
                qsTr("Catalogs with results") + " (" + appManager1.searchCatalogFilters.length + ")"
            onClicked: catalogFilterPopup.visible ? catalogFilterPopup.close()
                                                  : catalogFilterPopup.open()

            Controls.Popup {
                id: catalogFilterPopup
                // Anchored to the button's RIGHT edge: the button sits at the
                // right of the footer, so a popup growing rightwards from its
                // left edge ran into the window and the catalog names were cut
                // off. Growing leftwards keeps the full names visible.
                x: catalogFilterButton.width - width
                y: -height - Kirigami.Units.smallSpacing
                // Wide enough for real catalog names, and never wider than the
                // page.
                width: Math.min(Math.max(implicitWidth, Kirigami.Units.gridUnit * 18),
                                pageSearchResults_column.width - Kirigami.Units.largeSpacing * 2)
                padding: Kirigami.Units.smallSpacing
                // Stays open while catalogs are ticked; closed by clicking away,
                // by Escape, or by the button itself.
                closePolicy: Controls.Popup.CloseOnEscape | Controls.Popup.CloseOnPressOutsideParent

                ColumnLayout {
                    spacing: 0

                    // Actions, not catalogs: kept above the list and separated
                    // from it so they cannot be mistaken for a catalog named
                    // "All" (SRF-F11). Both leave the popup open, like the
                    // checkboxes below (SRF-F9). "All" ticks every catalog, the
                    // default; "None" unticks them all, so no row is shown until
                    // one is ticked again.
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing

                        Controls.Button {
                            text: qsTr("All")
                            flat: true
                            onClicked: appManager1.selectAllSearchCatalogFilters()
                        }
                        Controls.Button {
                            text: qsTr("None")
                            flat: true
                            onClicked: appManager1.clearSearchCatalogFilters()
                        }
                        Item { Layout.fillWidth: true }
                    }

                    Kirigami.Separator {
                        Layout.fillWidth: true
                        Layout.topMargin:    Kirigami.Units.smallSpacing
                        Layout.bottomMargin: Kirigami.Units.smallSpacing
                    }

                    Repeater {
                        model: appManager1.searchCatalogsFound
                        delegate: Controls.CheckBox {
                            required property var modelData
                            Layout.fillWidth: true
                            text: modelData.name
                            checked: appManager1.searchCatalogFilters.indexOf(modelData.catalogId) !== -1
                            onToggled: appManager1.toggleSearchCatalogFilter(modelData.catalogId)
                        }
                    }
                }
            }
        }
    }

    Kirigami.Dialog {
        id: batchConfirmDialog
        property string batchAction: ""
        title: {
            if (batchAction === "trash")            return qsTr("Move to Trash")
            if (batchAction === "delete")           return qsTr("Delete Files")
            if (batchAction === "verify-checksums") return qsTr("Verify Checksums")
            if (batchAction === "get-metadata")     return qsTr("Include Metadata")
            return ""
        }
        standardButtons: Kirigami.Dialog.Ok | Kirigami.Dialog.Cancel
        padding: Kirigami.Units.largeSpacing
        preferredWidth: Kirigami.Units.gridUnit * 28

        contentItem: ColumnLayout {
            Controls.Label {
                Layout.fillWidth: true
                text: {
                    let n = pageSearchResults_column.batchCount
                    let ticked = pageSearchResults_column.tickedCount > 0   // SRS-F13
                    if (batchConfirmDialog.batchAction === "trash")
                        return (ticked ? qsTr("Move %1 selected result(s) to trash?")
                                       : qsTr("Move all %1 result(s) to trash?")).arg(n)
                    if (batchConfirmDialog.batchAction === "delete")
                        return (ticked ? qsTr("Permanently delete %1 selected result(s)? This cannot be undone.")
                                       : qsTr("Permanently delete all %1 result(s)? This cannot be undone.")).arg(n)
                    if (batchConfirmDialog.batchAction === "verify-checksums")
                        return (ticked ? qsTr("Calculate and verify checksums for %1 selected result(s)?")
                                       : qsTr("Calculate and verify checksums for all %1 result(s)?")).arg(n)
                    if (batchConfirmDialog.batchAction === "get-metadata")
                        return (ticked ? qsTr("Include metadata for %1 selected result(s)?")
                                       : qsTr("Include metadata for all %1 result(s)?")).arg(n)
                    return ""
                }
                wrapMode: Text.WordWrap
            }
        }

        onAccepted: {
            if (batchAction === "trash") {
                let n = appManager1.batchMoveSearchResultsToTrash()
                showPassiveNotification(qsTr("%1 file(s) moved to trash").arg(n))
            } else if (batchAction === "delete") {
                let n = appManager1.batchDeleteSearchResults()
                showPassiveNotification(qsTr("%1 file(s) deleted").arg(n))
            } else if (batchAction === "verify-checksums") {
                let r = appManager1.batchVerifyChecksums()
                batchResultDialog.batchAction = "verify-checksums"
                batchResultDialog.resultText =
                    qsTr("Matched: %1\nMismatched: %2\nNew checksums calculated: %3\nErrors: %4")
                    .arg(r.matched ?? 0).arg(r.mismatched ?? 0).arg(r.calculated ?? 0).arg(r.errors ?? 0)
                batchResultDialog.open()
            } else if (batchAction === "get-metadata") {
                let r = appManager1.batchGetMetadata()
                batchResultDialog.batchAction = "get-metadata"
                batchResultDialog.resultText =
                    qsTr("Updated: %1\nSkipped: %2\nErrors: %3")
                    .arg(r.updated ?? 0).arg(r.skipped ?? 0).arg(r.errors ?? 0)
                batchResultDialog.open()
            }
        }
    }

    Kirigami.Dialog {
        id: batchResultDialog
        property string batchAction: ""
        property string resultText: ""
        title: batchAction === "verify-checksums" ? qsTr("Verify Checksums") : qsTr("Include Metadata")
        standardButtons: Kirigami.Dialog.Ok
        padding: Kirigami.Units.largeSpacing
        preferredWidth: Kirigami.Units.gridUnit * 24
        contentItem: ColumnLayout {
            Controls.Label {
                Layout.fillWidth: true
                text: batchResultDialog.resultText
                wrapMode: Text.WordWrap
            }
        }
    }

    // ── Open with: all file results in one chosen application (SRS-F21, SRS-F22) ──
    Component {   // a fresh dialog per open (openFreshDialog)
        id: openWithFileDialogComponent
        Dialogs.FileDialog {
            title: qsTr("Select the path")
            fileMode: Dialogs.FileDialog.OpenFile
            onAccepted: openWithCombo.editText = appManager1.pathFromFileUrl(selectedFile.toString())
        }
    }

    Kirigami.Dialog {
        id: openWithDialog
        property int total: -1        // -1 until the files are counted
        property int available: 0
        readonly property string command: openWithCombo.editText.trim()

        title: qsTr("Open with")
        padding: Kirigami.Units.largeSpacing
        preferredWidth: Kirigami.Units.gridUnit * 28

        function loadApplications() {
            openWithCombo.model = appManager1.openWithApplications()
            openWithCombo.currentIndex = openWithCombo.count > 0 ? 0 : -1
            openWithCombo.editText = openWithCombo.count > 0 ? openWithCombo.textAt(0) : ""
        }
        function run() {
            if (!openWithOkButton.enabled)
                return
            const result = appManager1.openSearchResultsWith(command)
            if (result === "") {
                close()
            } else if (result === "no-files") {
                available = 0
            } else {
                openWithMessage.text = result === "too-many"
                    ? qsTr("Too many files to open at once: %1").arg(available)
                    : qsTr("The application could not be started: %1").arg(command)
                openWithMessage.visible = true
            }
        }

        onAboutToShow: {
            total = -1
            available = 0
            openWithMessage.visible = false
            loadApplications()
        }
        // Counted once the dialog is on screen: a slow drive must not delay it.
        onOpened: {
            const counts = appManager1.openWithFileCounts()
            available = counts.available
            total = counts.total
            openWithCombo.forceActiveFocus()
        }

        // Buttons placed by role (SpecValidationRules D1/D2). The box sits in a layout
        // because a dialog closes itself on accept when the box is its direct footer,
        // and a failed start must keep this one open.
        footer: ColumnLayout {
            Controls.DialogButtonBox {
                Layout.fillWidth: true
                background: null   // no grey strip, as in Kirigami's own dialogs
                Controls.Button {
                    id: openWithOkButton
                    text: qsTr("OK")
                    icon.name: "dialog-ok"
                    enabled: openWithDialog.available > 0 && openWithDialog.command !== ""
                    Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.AcceptRole
                }
                Controls.Button {
                    text: qsTr("Cancel")
                    icon.name: "dialog-cancel"
                    Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.RejectRole
                }
                onAccepted: openWithDialog.run()
                onRejected: openWithDialog.close()
            }
        }

        contentItem: ColumnLayout {
            spacing: Kirigami.Units.largeSpacing

            Kirigami.InlineMessage {
                id: openWithMessage
                Layout.fillWidth: true
                type: Kirigami.MessageType.Warning
                showCloseButton: true
                visible: false
            }
            RowLayout {
                Layout.fillWidth: true
                Controls.Label { text: qsTr("Application") }
                ComboBoxFitted {
                    id: openWithCombo
                    editable: true
                    Layout.minimumWidth: Kirigami.Units.gridUnit * 6
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 18   // room for a program path
                    Layout.maximumWidth: Infinity
                    onEditTextChanged: openWithMessage.visible = false
                    onAccepted: openWithDialog.run()
                }
                IconButton {
                    icon.name: "folder-open"
                    text: qsTr("Select the path")
                    visible: appManager1.canPickApplicationFile()
                    onClicked: {
                        // The folder of the program already given, if it is a path (P2)
                        const isPath = /^(\/|[A-Za-z]:[\/\\])/.test(openWithDialog.command)
                                       && appManager1.pathExists(openWithDialog.command)
                        applicationWindow().openFreshDialog(openWithFileDialogComponent,
                            isPath ? openWithDialog.command.replace(/[\/\\][^\/\\]*$/, "") : "")
                    }
                }
                IconButton {
                    icon.name: "edit-delete"
                    text: qsTr("Remove")
                    enabled: openWithCombo.find(openWithDialog.command) >= 0
                    onClicked: {
                        appManager1.removeOpenWithApplication(openWithDialog.command)
                        openWithDialog.loadApplications()
                    }
                }
            }
            Controls.Label {
                Layout.fillWidth: true
                visible: openWithDialog.total >= 0 && openWithDialog.available < openWithDialog.total
                wrapMode: Text.WordWrap
                text: openWithDialog.available === 0
                      ? qsTr("None of these files is available.")
                      : qsTr("%1 file(s) not available will be left out.")
                            .arg(openWithDialog.total - openWithDialog.available)
            }
        }
    }

    // ── Lines removed from the results: keep the scroll position (SRS-F31) ──
    Connections {
        target: appManager1
        property real keptX: 0
        property real keptY: 0
        function onSearchResultsAboutToBeRemoved() {
            keptX = tableView.contentX
            keptY = tableView.contentY
        }
        function onSearchResultsRemoved() {
            tableView.selectedRow = -1
            tableView.forceLayout()
            tableView.contentX = keptX
            tableView.contentY = Math.max(0, Math.min(keptY, tableView.contentHeight - tableView.height))
        }
    }

    // ── Refresh when a new search runs ───────────────────────────────────
    ListModel { id: emptyModel }

    Connections {
        target: root
        function onSearchTriggered() {
            pageSearchResults_column.selectionMode = false   // SRS-F30
            tableView.selectedRow = -1
            tableView.model = emptyModel
            tableView.model = appManager1.searchSortModel
            tableView.forceLayout()
        }
    }
}
