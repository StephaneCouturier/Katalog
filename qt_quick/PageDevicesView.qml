import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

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
    onRowHeightChanged: deviceTable.forceLayout()

    anchors.fill: parent

    signal editDeviceRequested(int deviceId)
    signal exploreDeviceRequested(int deviceId)
    signal searchDeviceRequested(int deviceId)

    property real   cardScale: 1.0
    // Restored from the collection's stored choice (DVP-F7). A property
    // initializer, deliberately: it is evaluated before the
    // Component.onCompleted load below, so the one load that already happens at
    // startup uses the right view and costs no extra probe (DVP-C6).
    property string viewFilter: appManager1.deviceDisplayContents
    property bool   filterFromSelection: appManager1.deviceFilterFromSelection
    // As loaded, archived devices included; the page shows `devices`. Filtered
    // here, so that Show archived reloads nothing and probes no drive (SEL-C16).
    property var    loadedDevices: []
    readonly property var currentDevices: loadedDevices.filter(d => !d.archived)
    readonly property var devices: appManager1.showArchived ? loadedDevices : currentDevices

    // Collapsed device IDs for the CARD tree, held here and derived from the
    // flat list the loader returns - the technique PageExploreFolders.qml uses
    // (DVP-C19). Independent of the Selection page, which keeps its own state
    // in its own model (DVP-C18), and of the tree table, which keeps its own.
    // Transient: every fresh load opens the tree fully (DVP-F25).
    property var collapsedCardIds: ({})

    // The cards actually shown: every device, minus those under a collapsed
    // one. Each row is tagged with whether it has children and whether it is
    // collapsed, so the delegate needs no second pass over the list.
    readonly property var visibleCards: {
        var all = root.devices
        if (root.viewFilter !== "All")
            return all
        var out = []
        var skipDeeperThan = -1
        for (var i = 0; i < all.length; i++) {
            var d = all[i]
            if (skipDeeperThan >= 0) {
                if (d.level > skipDeeperThan) continue
                skipDeeperThan = -1
            }
            // A row has children when the next one stands a level deeper: the
            // list is depth-first, so that is the whole test.
            var hasKids = i + 1 < all.length && all[i + 1].level > d.level
            var collapsed = hasKids && root.collapsedCardIds[d.deviceId] === true
            var row = Object.assign({}, d)
            row._hasChildren = hasKids
            row._isCollapsed = collapsed
            out.push(row)
            if (collapsed) skipDeeperThan = d.level
        }
        return out
    }

    function toggleCardCollapsed(deviceId) {
        var next = Object.assign({}, root.collapsedCardIds)
        if (next[deviceId] === true) delete next[deviceId]
        else next[deviceId] = true
        root.collapsedCardIds = next
    }
    property string operationDeviceName: ""
    property bool   operationDeviceActive: false

    // Table display mode (SpecDevicesPage DVP-F1). Offered for the Storage and
    // Catalogs lists only; the Device tree keeps its cards until that view is
    // migrated in its own right.
    // All three views render as cards or as a table, on one shared preference
    // (DVP-F1 as amended, DVP-F15). Kept as a property because the filter bar
    // and the table body both read it.
    readonly property bool tableAvailable: true
    property bool displayAsTable: appManager1.deviceDisplayAsTable
    readonly property bool tableMode: tableAvailable && displayAsTable
    // Gallery: a grid of cards with a large picture (DVP-F36). Table wins if
    // both stored values are true (DVP-C31).
    property bool displayAsGallery: appManager1.deviceDisplayAsGallery
    readonly property bool galleryMode: displayAsGallery && !tableMode
    function setDisplayMode(mode) {
        displayAsTable   = mode === "Table"
        displayAsGallery = mode === "Gallery"
        appManager1.deviceDisplayAsTable   = displayAsTable
        appManager1.deviceDisplayAsGallery = displayAsGallery
    }
    property int  tableSortColumn: -1
    property bool tableSortAscending: true

    // Feeds the table from the rows already loaded for the cards. Deliberately
    // separate from refreshDevices(): switching display mode must not reload the
    // list, because a reload re-probes the active status and only opening the
    // page or switching the type filter may do that (DVP-C2 / DAS-O4).
    function refreshTable() {
        if (!tableAvailable) return
        appManager1.populateDeviceTable(viewFilter, devices)
        if (tableSortColumn >= 0)
            appManager1.sortDeviceTable(tableSortColumn, tableSortAscending ? 0 : 1)
        reloadColumnWidths()
    }

    // Persisted column widths (CDT-F12/C9, DVP-F32): Name and Path, each view
    // with its own pair. Keyed by the column itself, since Path's position
    // differs per view and with Full Table.
    property var savedColumnWidths: ({})
    function persistedColumnKeys() {
        let keys = {}
        const suffix = viewFilter
        const name = appManager1.deviceTableColumnOfKey("name")
        const path = appManager1.deviceTableColumnOfKey("path")
        if (name >= 0) keys[name] = "Devices/ColumnWidthName" + suffix
        if (path >= 0) keys[path] = "Devices/ColumnWidthPath" + suffix
        return keys
    }
    function reloadColumnWidths() {
        // A width the user dragged in the previous column set belongs to
        // whatever column was at that position then, not to this one.
        for (let c = 0; c < deviceTable.columns; c++)
            deviceTable.setColumnWidth(c, -1)
        columnWidthSaveTimer.stop()
        savedColumnWidths = applicationWindow().loadPersistedColumnWidths(deviceTable, persistedColumnKeys())
    }

    onDevicesChanged:    refreshTable()
    onViewFilterChanged: { tableSortColumn = -1; tableSortAscending = true }

    function refreshDevices() {
        var scope = filterFromSelection ? appManager1.selectedDeviceId : 0
        loadedDevices = appManager1.getDeviceList(viewFilter, scope)
        // Fully expanded on every load, matching the tree table (DVP-F25).
        collapsedCardIds = ({})
    }

    // A selection change while this page is hidden only marks the list stale:
    // getDeviceList() re-probes every device's path, and running it on each
    // Selection card tap delayed the card-highlight repaint (DVP-C2, DAS-O4).
    // Refreshed once, on becoming visible.
    property bool needsRefresh: false
    function requestRefresh() {
        if (root.visible) root.refreshDevices()
        else root.needsRefresh = true
    }
    onVisibleChanged: if (visible && needsRefresh) { needsRefresh = false; refreshDevices() }

    // Create a child device and open it for editing, as K2 does
    // (mainwindow_tab_device_pr.cpp addDeviceVirtual/addDeviceStorage, both
    // ending in editDevice()). Lives on the page rather than in the card's
    // handler: creating a device refreshes the list and destroys that card.
    function createChildAndEdit(parentId, kind) {
        var newId = (kind === "Storage") ? appManager1.addDeviceStorage(parentId)
                                         : appManager1.addDeviceVirtual(parentId)
        if (newId > 0)
            root.editDeviceRequested(newId)
        else
            console.warn("createChildAndEdit: no device created, editor not opened")
    }

    Connections {
        target: appManager1
        function onDeviceListChanged() {
            // Opening another collection reaches this page here, through
            // refreshAllUI(). The stored view is picked up before the list is
            // rebuilt, so the restore rides on the load that happens anyway
            // rather than forcing a second one (DVP-C6). Note this must not
            // move into onDatabaseModeChanged: that signal is emitted after
            // refreshAllUI() has already rebuilt the list
            // (appmanager.cpp:977-978).
            root.viewFilter = appManager1.deviceDisplayContents
            root.refreshDevices()
        }
        // Both display choices are stored in the collection's own .ini, so
        // opening another collection must bring that collection's values up
        // rather than leave the previous one's showing (DVP-F4).
        function onDatabaseModeChanged() {
            root.displayAsTable = appManager1.deviceDisplayAsTable
            root.displayAsGallery = appManager1.deviceDisplayAsGallery
        }
        function onSelectedDeviceChanged() {
            if (root.filterFromSelection) root.requestRefresh()
        }
        // SpecMimeVerification MIV-F4
        function onMimeVerificationFinished(mismatchCount, reportPath, errorMessage) {
            if (mismatchCount < 0) {
                operationResultLabel.text = qsTr("MIME verification failed:<br/>%1").arg(errorMessage)
                                                .replace("<br/>", "\n")
                operationResultDialog.open()
            } else if (mismatchCount === 0) {
                applicationWindow().showPassiveNotification(
                    qsTr("MIME verification completed successfully.<br/>"
                         + "No mismatches found between file extensions and actual content.").replace("<br/>", " "))
            } else {
                mimeResultDialog.reportPath = reportPath
                mimeResultLabel.text = qsTr("MIME verification completed.<br/>"
                                            + "%1 mismatch(es) found between file extensions and actual content.<br/><br/>"
                                            + "Report saved to:<br/>"
                                            + "%2").arg(mismatchCount).arg(reportPath)
                mimeResultDialog.open()
            }
        }
        // SpecDeviceDuplicate DDU-F16; the list itself refreshes on deviceListChanged
        function onDuplicateCompleted(error) {
            if (error.length > 0) {
                operationResultLabel.text = error
                operationResultDialog.open()
            }
        }
        function onSplitCompleted(success, error) {
            root.refreshDevices()
            if (!success && error.length > 0) {
                operationResultLabel.text = error
                operationResultDialog.open()
            }
        }
    }

    Component.onCompleted: refreshDevices()

    // ── Dialogs ────────────────────────────────────────────────────────────

    Controls.Dialog {
        id: splitSubDirConfirmDialog
        property int deviceId: 0
        title: qsTr("Split Catalog")
        modal: true
        anchors.centerIn: parent
        width: Math.min(420, root.width - Kirigami.Units.largeSpacing * 4)
        contentItem: ColumnLayout {
            Controls.Label {
                Layout.fillWidth: true
                text: qsTr("Split <b>%1</b> into sub-catalogs by subfolder?<br/><br/>This will create one sub-catalog per immediate subfolder and remove the original catalog. This operation cannot be undone.").arg(root.operationDeviceName)
                textFormat: Text.RichText
                wrapMode: Text.WordWrap
            }
        }
        footer: Controls.DialogButtonBox {
            Controls.Button {
                text: qsTr("Split")
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.AcceptRole
            }
            Controls.Button {
                text: qsTr("Cancel")
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.RejectRole
            }
            onAccepted: {
                var id = splitSubDirConfirmDialog.deviceId
                splitSubDirConfirmDialog.close()
                appManager1.splitCatalogBySubDirectory(id)   // result: onSplitCompleted
            }
            onRejected: splitSubDirConfirmDialog.close()
        }
    }

    Controls.Dialog {
        id: splitFileTypeDialog
        property int  deviceId:    0
        property bool deviceActive: false
        title: qsTr("Split Catalog")
        modal: true
        anchors.centerIn: parent
        width: Math.min(420, root.width - Kirigami.Units.largeSpacing * 4)
        contentItem: ColumnLayout {
            spacing: Kirigami.Units.largeSpacing
            Controls.Label {
                text: qsTr("Split <b>%1</b> into sub-catalogs by file type:").arg(root.operationDeviceName)
                textFormat: Text.RichText
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing
                Controls.Button {
                    text: qsTr("Verify then Split")
                    icon.name: "dialog-ok"
                    Layout.fillWidth: true
                    enabled: splitFileTypeDialog.deviceActive
                    onClicked: {
                        var id = splitFileTypeDialog.deviceId
                        splitFileTypeDialog.close()
                        appManager1.splitCatalogByFileType(id, true)
                    }
                }
                Controls.Button {
                    text: qsTr("Split without verifying")
                    icon.name: "edit-cut"
                    Layout.fillWidth: true
                    onClicked: {
                        var id = splitFileTypeDialog.deviceId
                        splitFileTypeDialog.close()
                        appManager1.splitCatalogByFileType(id, false)
                    }
                }
            }
        }
        footer: Controls.DialogButtonBox {
            Controls.Button {
                text: qsTr("Cancel")
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.RejectRole
            }
            onRejected: splitFileTypeDialog.close()
        }
    }

    Controls.Dialog {
        id: verifyConfirmDialog
        property int deviceId: 0
        title: qsTr("Verify Checksums")
        modal: true
        anchors.centerIn: parent
        width: Math.min(420, root.width - Kirigami.Units.largeSpacing * 4)
        contentItem: ColumnLayout {
            Controls.Label {
                Layout.fillWidth: true
                text: qsTr("Verify checksums for <b>%1</b>?").arg(root.operationDeviceName)
                textFormat: Text.RichText
                wrapMode: Text.WordWrap
            }
        }
        footer: Controls.DialogButtonBox {
            Controls.Button {
                text: qsTr("Verify")
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.AcceptRole
            }
            Controls.Button {
                text: qsTr("Cancel")
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.RejectRole
            }
            onAccepted: {
                var id = verifyConfirmDialog.deviceId
                verifyConfirmDialog.close()
                var result = appManager1.verifyDeviceChecksums(id)
                if (result.noChecksums) {
                    verifyResultLabel.text = qsTr("No checksums are stored for this catalog.")
                } else {
                    verifyResultLabel.text =
                        qsTr("Total: %1").arg(result.total) + "\n" +
                        qsTr("Verified: %1").arg(result.verified) + "\n" +
                        qsTr("Mismatches: %1").arg(result.mismatches) + "\n" +
                        qsTr("Missing: %1").arg(result.missing)
                    if (result.mismatches > 0 && result.mismatchedFiles && result.mismatchedFiles.length > 0)
                        verifyResultLabel.text += "\n\n" + result.mismatchedFiles.join("\n")
                }
                verifyResultDialog.open()
            }
            onRejected: verifyConfirmDialog.close()
        }
    }

    Controls.Dialog {
        id: verifyResultDialog
        title: qsTr("Checksum Verification")
        modal: true
        anchors.centerIn: parent
        width: Math.min(460, root.width - Kirigami.Units.largeSpacing * 4)
        contentItem: ColumnLayout {
            Controls.Label {
                Layout.fillWidth: true
                id: verifyResultLabel
                wrapMode: Text.WordWrap
            }
        }
        footer: Controls.DialogButtonBox {
            Controls.Button {
                text: qsTr("OK")
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.AcceptRole
            }
            onAccepted: verifyResultDialog.close()
        }
    }

    Controls.Dialog {
        id: unassignDialog
        property int deviceId: 0
        property int parentId: 0
        title: qsTr("Unassign Device")
        modal: true
        anchors.centerIn: parent
        width: Math.min(420, root.width - Kirigami.Units.largeSpacing * 4)
        contentItem: ColumnLayout {
            Controls.Label {
                Layout.fillWidth: true
                text: qsTr("Unassign <b>%1</b> from its parent device?").arg(root.operationDeviceName)
                textFormat: Text.RichText
                wrapMode: Text.WordWrap
            }
        }
        footer: Controls.DialogButtonBox {
            Controls.Button {
                text: qsTr("Unassign")
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.AcceptRole
            }
            Controls.Button {
                text: qsTr("Cancel")
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.RejectRole
            }
            onAccepted: {
                unassignDialog.close()
                var err = appManager1.unassignDevice(unassignDialog.deviceId, unassignDialog.parentId)
                if (err.length > 0) {
                    operationResultLabel.text = err
                    operationResultDialog.open()
                }
            }
            onRejected: unassignDialog.close()
        }
    }

    Controls.Dialog {
        id: deleteConfirmDialog
        property int    deviceId:   0
        property string deviceType: ""
        property int    linkCount:  0   // links deleted with the device (BKP-F44)
        title: qsTr("Delete Device")
        modal: true
        anchors.centerIn: parent
        width: Math.min(420, root.width - Kirigami.Units.largeSpacing * 4)
        contentItem: ColumnLayout {
            Controls.Label {
                Layout.fillWidth: true
                text: qsTr("Do you want to <b>delete</b> this %1 device?<br/><br/>Name: <b>%2</b>")
                      .arg(deleteConfirmDialog.deviceType)
                      .arg(root.operationDeviceName)
                textFormat: Text.RichText
                wrapMode: Text.WordWrap
            }
            Controls.Label {
                Layout.fillWidth: true
                visible: deleteConfirmDialog.linkCount > 0
                text: qsTr("%1 Backup link(s) using this device will also be deleted.")
                      .arg(deleteConfirmDialog.linkCount)
                wrapMode: Text.WordWrap
            }
        }
        footer: Controls.DialogButtonBox {
            Controls.Button {
                text: qsTr("Yes")
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.AcceptRole
            }
            Controls.Button {
                text: qsTr("Cancel")
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.RejectRole
            }
            onAccepted: {
                deleteConfirmDialog.close()
                var err = appManager1.deleteDevice(deleteConfirmDialog.deviceId)
                if (err.length > 0) {
                    operationResultLabel.text = err
                    operationResultDialog.open()
                }
            }
            onRejected: deleteConfirmDialog.close()
        }
    }

    // MIME verification with mismatches: report path, and a choice to open it (MIV-F4)
    Controls.Dialog {
        id: mimeResultDialog
        property string reportPath: ""
        title: qsTr("MIME Verification Complete")
        modal: true
        anchors.centerIn: parent
        width: Math.min(480, root.width - Kirigami.Units.largeSpacing * 4)
        contentItem: ColumnLayout {
            Controls.Label {
                Layout.fillWidth: true
                id: mimeResultLabel
                textFormat: Text.RichText
                wrapMode: Text.WrapAnywhere
            }
        }
        footer: Controls.DialogButtonBox {
            Controls.Button {
                text: qsTr("Open Report")
                visible: mimeResultDialog.reportPath.length > 0
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.ActionRole
                onClicked: {
                    mimeResultDialog.close()
                    appManager1.openFile(mimeResultDialog.reportPath)
                }
            }
            Controls.Button {
                text: qsTr("OK")
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.AcceptRole
            }
            onAccepted: mimeResultDialog.close()
        }
    }

    Controls.Dialog {
        id: operationResultDialog
        title: "Katalog"
        modal: true
        anchors.centerIn: parent
        width: Math.min(420, root.width - Kirigami.Units.largeSpacing * 4)
        contentItem: ColumnLayout {
            Controls.Label {
                Layout.fillWidth: true
                id: operationResultLabel
                wrapMode: Text.WordWrap
            }
        }
        footer: Controls.DialogButtonBox {
            Controls.Button {
                text: qsTr("OK")
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.AcceptRole
            }
            onAccepted: operationResultDialog.close()
        }
    }

    // ── Layout ──────────────────────────────────────────────────────────────

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

// Filter bar. An ActionToolBar rather than a plain row: narrowing the
        // window used to clip controls out of sight, and this is the same
        // mechanism the page toolbar uses - what no longer fits moves into the
        // overflow menu instead of disappearing (DVP-F27).
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: filterBar.implicitHeight + Kirigami.Units.smallSpacing * 2
            color: Kirigami.Theme.alternateBackgroundColor

            Kirigami.ActionToolBar {
                id: filterBar
                anchors {
                    left: parent.left; right: parent.right
                    verticalCenter: parent.verticalCenter
                    leftMargin: Kirigami.Units.largeSpacing
                    rightMargin: Kirigami.Units.largeSpacing
                }
                // The bar's own background would sit on top of the band.
                background: null
                alignment: Qt.AlignLeft

                // Order as DVP-F1: the three views, then the display cluster,
                // then Filter from Selection last. The display options carry
                // the lower display hint, so they are the first to fold into
                // the overflow menu; the view choice, which changes what is
                // being looked at rather than how it is drawn, is the last to
                // go (DVP-F27).
                // The three view buttons name the Virtual, Storage and
                // INACTIVE-Catalog icons (DVP-F29). Category icons for a view
                // chooser, not a rendering of any device - the Catalogs button
                // shows the inactive icon whether or not a catalog is active,
                // which is why this is not a third user of the per-type device
                // mapping in DeviceIdentity.qml and DeviceTableModel (DVP-C26).
                actions: [
                    Kirigami.Action {
                        text: qsTr("All devices")
                        icon.name: "drive-multidisk"
                        checkable: true
                        checked: root.viewFilter === "All"
                        displayHint: Kirigami.DisplayHint.KeepVisible
                        onTriggered: {
                            root.viewFilter = "All"
                            appManager1.deviceDisplayContents = "All"
                            root.refreshDevices()
                            checked = Qt.binding(() => root.viewFilter === "All")
                        }
                    },
                    Kirigami.Action {
                        text: qsTr("Storage")
                        icon.name: "drive-harddisk"
                        checkable: true
                        checked: root.viewFilter === "Storage"
                        displayHint: Kirigami.DisplayHint.KeepVisible
                        onTriggered: {
                            root.viewFilter = "Storage"
                            appManager1.deviceDisplayContents = "Storage"
                            root.refreshDevices()
                            checked = Qt.binding(() => root.viewFilter === "Storage")
                        }
                    },
                    Kirigami.Action {
                        text: qsTr("Catalogs")
                        icon.name: "media-optical"
                        checkable: true
                        checked: root.viewFilter === "Catalogs"
                        displayHint: Kirigami.DisplayHint.KeepVisible
                        onTriggered: {
                            root.viewFilter = "Catalogs"
                            appManager1.deviceDisplayContents = "Catalogs"
                            root.refreshDevices()
                            checked = Qt.binding(() => root.viewFilter === "Catalogs")
                        }
                    },
                    Kirigami.Action {
                        separator: true
                        visible: root.tableAvailable
                    },
                    Kirigami.Action {
                        text: qsTr("Table")
                        icon.name: "view-list-details"
                        visible: root.tableAvailable
                        checkable: true
                        checked: root.displayAsTable
                        onTriggered: {
                            root.setDisplayMode("Table")
                            root.refreshTable()
                            checked = Qt.binding(() => root.displayAsTable)
                        }
                    },
                    Kirigami.Action {
                        text: qsTr("Cards")
                        icon.name: "view-list-icons"
                        visible: root.tableAvailable
                        checkable: true
                        checked: !root.tableMode && !root.galleryMode
                        onTriggered: {
                            root.setDisplayMode("Cards")
                            checked = Qt.binding(() => !root.tableMode && !root.galleryMode)
                        }
                    },
                    Kirigami.Action {
                        text: qsTr("Gallery")
                        icon.name: "view-preview"
                        visible: root.tableAvailable
                        checkable: true
                        checked: root.galleryMode
                        onTriggered: {
                            root.setDisplayMode("Gallery")
                            checked = Qt.binding(() => root.galleryMode)
                        }
                    },
                    // K2's own Full Table string (mainwindow.ui:5591), reused
                    // verbatim so no translation slot is spent (DVP-C5). Drawn
                    // as a toggle button rather than a tick box now, which is
                    // how an ActionToolBar renders a checkable action
                    // (DVP-F28); what it does is unchanged.
                    Kirigami.Action {
                        text: qsTr("Full Table")
                        visible: root.tableMode
                        checkable: true
                        checked: appManager1.deviceDisplayFullTable
                        onTriggered: {
                            appManager1.deviceDisplayFullTable = checked
                            // The column count changed; TableView caches column
                            // widths and has to be told to measure them again.
                            root.reloadColumnWidths()
                            checked = Qt.binding(() => appManager1.deviceDisplayFullTable)
                        }
                    },
                    Kirigami.Action {
                        separator: true
                        visible: root.tableAvailable
                    },
                    Kirigami.Action {
                        text: qsTr("Filter from Selection")
                        checkable: true
                        checked: root.filterFromSelection
                        onTriggered: {
                            root.filterFromSelection = checked
                            appManager1.deviceFilterFromSelection = checked
                            root.refreshDevices()
                            checked = Qt.binding(() => root.filterFromSelection)
                        }
                    }
                ]
            }
        }

        
        Kirigami.Separator { Layout.fillWidth: true }

        // Summary bar - shown for Catalogs and Storage list views (matches K2 CatalogStats/StorageStats).
        // Archived devices are never counted (DAR-F27).
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: summaryRow.implicitHeight + Kirigami.Units.smallSpacing * 2
            color: Kirigami.Theme.alternateBackgroundColor
            visible: root.viewFilter !== "All"

            RowLayout {
                id: summaryRow
                anchors {
                    left: parent.left; right: parent.right
                    verticalCenter: parent.verticalCenter
                    leftMargin: Kirigami.Units.largeSpacing
                    rightMargin: Kirigami.Units.largeSpacing
                }
                spacing: Kirigami.Units.largeSpacing

                // Catalogs summary
                Controls.Label {
                    visible: root.viewFilter === "Catalogs"
                    text: qsTr("Catalogs") + ":  <b>" + root.currentDevices.length + "</b>"
                    textFormat: Text.RichText
                }
                Controls.ToolSeparator { visible: root.viewFilter === "Catalogs" }
                Controls.Label {
                    visible: root.viewFilter === "Catalogs"
                    text: qsTr("Total File Size") + ":  <b>" + appManager1.formatDataSize(
                        root.currentDevices.reduce(function(s, d) { return s + (d.totalFileSize || 0) }, 0)) + "</b>"
                    textFormat: Text.RichText
                }
                Controls.ToolSeparator { visible: root.viewFilter === "Catalogs" }
                Controls.Label {
                    visible: root.viewFilter === "Catalogs"
                    text: qsTr("Total Number of Files") + ":  <b>" + Number(root.currentDevices.reduce(
                        function(s, d) { return s + (d.fileCount || 0) }, 0)).toLocaleString(Qt.locale(), "f", 0) + "</b>"
                    textFormat: Text.RichText
                }

                // Storage summary
                Controls.Label {
                    visible: root.viewFilter === "Storage"
                    text: qsTr("Devices") + ":  <b>" + root.currentDevices.length + "</b>"
                    textFormat: Text.RichText
                }
                Controls.ToolSeparator { visible: root.viewFilter === "Storage" }
                Controls.Label {
                    visible: root.viewFilter === "Storage"
                    text: qsTr("Total Space") + ":  <b>" + appManager1.formatDataSize(
                        root.currentDevices.reduce(function(s, d) { return s + (d.totalSpace || 0) }, 0)) + "</b>"
                    textFormat: Text.RichText
                }
                Controls.ToolSeparator { visible: root.viewFilter === "Storage" }
                Controls.Label {
                    id: storageUsedLabel
                    visible: root.viewFilter === "Storage"
                    text: {
                        var used = root.currentDevices.reduce(function(s, d) { return s + ((d.totalSpace || 0) - (d.freeSpace || 0)) }, 0)
                        return qsTr("Used") + ":  <b>" + appManager1.formatDataSize(used) + "</b>"
                    }
                    textFormat: Text.RichText
                }
                Controls.ToolSeparator { visible: root.viewFilter === "Storage" }
                Controls.Label {
                    id: storageFreeLabel
                    visible: root.viewFilter === "Storage"
                    text: {
                        var free  = root.currentDevices.reduce(function(s, d) { return s + (d.freeSpace  || 0) }, 0)
                        var total = root.currentDevices.reduce(function(s, d) { return s + (d.totalSpace || 0) }, 0)
                        var pct   = total > 0 ? Math.round(free / total * 100) : 0
                        return qsTr("Free") + ":  <b>" + appManager1.formatDataSize(free) + "  (" + pct + "%)</b>"
                    }
                    textFormat: Text.RichText
                }

                Item { Layout.fillWidth: true }
            }
        }
        Kirigami.Separator { Layout.fillWidth: true; visible: root.viewFilter !== "All" }

        // Device list
        Kirigami.CardsListView {
            id: deviceList
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !root.tableMode && !root.galleryMode
            clip: true
            model: root.visibleCards
            topMargin: Kirigami.Units.smallSpacing
            // The Selection list's own two values, copied rather than guessed:
            // that list is the one in Main.qml (the CardsListView holding
            // PageSelectionDelegate), not the unused PageSelectionView.qml.
            // Leaving spacing unset is not the same thing - Kirigami's own
            // default is wider than largeSpacing (DVP-F19).
            spacing: Kirigami.Units.largeSpacing

            Kirigami.PlaceholderMessage {
                anchors.centerIn: parent
                visible: deviceList.count === 0 && !appManager1.deviceUpdateIsRunning
                text: qsTr("No devices")
                icon.name: "drive-multidisk"
            }

            delegate: PageDevicesViewDelegate {
                delegateCardScale: root.cardScale
                viewFilter:        root.viewFilter

                onCollapseToggleRequested: (id) => root.toggleCardCollapsed(id)

                onEditRequested:    (id) => root.editDeviceRequested(id)
                onExploreRequested: (id) => root.exploreDeviceRequested(id)
                onSearchRequested:  (id) => root.searchDeviceRequested(id)

                onSplitSubDirRequested: (id, name) => {
                    root.operationDeviceName = name
                    splitSubDirConfirmDialog.deviceId = id
                    splitSubDirConfirmDialog.open()
                }

                onSplitFileTypeRequested: (id, name, active) => {
                    root.operationDeviceName = name
                    root.operationDeviceActive = active
                    splitFileTypeDialog.deviceId = id
                    splitFileTypeDialog.deviceActive = active
                    splitFileTypeDialog.open()
                }

                onVerifyRequested: (id, name) => {
                    root.operationDeviceName = name
                    verifyConfirmDialog.deviceId = id
                    verifyConfirmDialog.open()
                }

                onVerifyMimeRequested: (id) => appManager1.verifyMimeTypes(id)
                onDuplicateRequested: (id, name) => appManager1.duplicateDevice(id, name)

                onUnassignRequested: (id, pid, name) => {
                    root.operationDeviceName = name
                    unassignDialog.deviceId = id
                    unassignDialog.parentId = pid
                    unassignDialog.open()
                }

                onDeleteRequested: (id, name, type) => {
                    var check = appManager1.checkDeviceDeleteAllowed(id)
                    if (!check.allowed) {
                        operationResultLabel.text = check.errorMessage
                        operationResultDialog.open()
                        return
                    }
                    root.operationDeviceName = name
                    deleteConfirmDialog.deviceId   = id
                    deleteConfirmDialog.deviceType = type
                    deleteConfirmDialog.linkCount  = appManager1.countBackupLinksForDevice(id)
                    deleteConfirmDialog.open()
                }

                // The work is done by a function on the page, not here: adding a
                // device refreshes the list and destroys this delegate, and any
                // statement left in a handler running on it is abandoned. The
                // page's own frame survives that.
                onAddVirtualChildRequested: (parentId) => root.createChildAndEdit(parentId, "Virtual")
                onAddStorageChildRequested: (parentId) => root.createChildAndEdit(parentId, "Storage")

                onAssignCatalogRequested: (virtualId) => {
                    var err = appManager1.assignCatalogToDevice(appManager1.selectedDeviceId, virtualId)
                    if (err.length > 0) {
                        operationResultLabel.text = err
                        operationResultDialog.open()
                    }
                }

                onFilelightRequested: (id) => {
                    appManager1.launchFilelight(id)
                }
            }
        }

        // ── Gallery display (DVP-F36 to DVP-F40) ───────────────────────────
        // A list of rows of cards. A CardsGridView gives every cell one fixed
        // height, which would cut wrapped text (CDT-F1); a CardsLayout creates
        // every card at once, which froze the page for seconds on a large
        // collection. Here only the visible rows exist, each as tall as its text.
        ListView {
            id: galleryView
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.galleryMode
            clip: true
            leftMargin:   Kirigami.Units.largeSpacing
            rightMargin:  Kirigami.Units.largeSpacing
            topMargin:    Kirigami.Units.largeSpacing
            bottomMargin: Kirigami.Units.largeSpacing
            spacing: Kirigami.Units.largeSpacing
            Controls.ScrollBar.vertical: Controls.ScrollBar { id: galleryScrollBar }

            readonly property real rowWidth: Math.max(0, width - leftMargin - rightMargin
                                                         - galleryScrollBar.width)
            // Explicit, so that a last row or a short list keeps the same card
            // width instead of stretching.
            readonly property real cardWidth:
                Math.floor((rowWidth - spacing * (galleryColumns.columns - 1)) / galleryColumns.columns)

            // Holds no card: Kirigami decides here how many columns fit, so the
            // page has no width threshold of its own (PGL-C11, DVP-C32).
            Kirigami.CardsLayout {
                id: galleryColumns
                parent: galleryView
                width: galleryView.rowWidth
                maximumColumns: 0   // as many as fit
                maximumColumnWidth: Kirigami.Units.gridUnit * 16
            }

            // Every device in list order, never collapsed (DVP-F40). Empty in
            // the other modes, so they pay nothing for it.
            model: {
                var rows = []
                if (root.galleryMode)
                    for (var i = 0; i < root.devices.length; i += galleryColumns.columns)
                        rows.push(root.devices.slice(i, i + galleryColumns.columns))
                return rows
            }

            delegate: RowLayout {
                id: galleryRow
                required property var modelData
                spacing: galleryView.spacing

                Repeater {
                    model: galleryRow.modelData

                    delegate: Kirigami.AbstractCard {
                        id: galleryCard
                        required property var modelData
                        readonly property string pictureFile: modelData.storagePictureFile ?? ""
                        readonly property bool hasPicture: pictureFile.length > 0
                                                           && galleryPicture.status !== Image.Error

                        Layout.minimumWidth:   galleryView.cardWidth
                        Layout.preferredWidth: galleryView.cardWidth
                        Layout.maximumWidth:   galleryView.cardWidth
                        Layout.fillHeight: true   // same height across a row

                        // The cards' own menu, through the instance the table
                        // already borrows (DVP-F39).
                        function openMenu() {
                            tableRowMenu.modelData = modelData
                            tableRowMenu.popup(null)
                        }
                        TapHandler {
                            acceptedButtons: Qt.RightButton
                            onTapped: galleryCard.openMenu()
                        }
                        TapHandler { onLongPressed: galleryCard.openMenu() }

                        contentItem: Item {
                            implicitHeight: galleryColumn.implicitHeight

                            ColumnLayout {
                                id: galleryColumn
                                opacity: (galleryCard.modelData.archived ?? false) ? 0.5 : 1.0   // DAR-F4
                                anchors { left: parent.left; right: parent.right; top: parent.top }
                                spacing: Kirigami.Units.smallSpacing

                                Item {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: width * 3 / 4

                                    Image {
                                        id: galleryPicture
                                        anchors.fill: parent
                                        visible: galleryCard.hasPicture
                                        fillMode: Image.PreserveAspectFit
                                        asynchronous: true
                                        autoTransform: true   // shown as taken: applies the photo's rotation (DVP-F37)
                                        // Decoded near display size, not at the photo's full size.
                                        sourceSize.width:  galleryColumns.maximumColumnWidth * 2
                                        sourceSize.height: galleryColumns.maximumColumnWidth * 2
                                        source: galleryCard.pictureFile.length > 0
                                                ? appManager1.pathToFileUrl(galleryCard.pictureFile) : ""

                                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                                        TapHandler {
                                            acceptedButtons: Qt.LeftButton
                                            onTapped: Qt.openUrlExternally(galleryPicture.source)
                                        }
                                    }
                                    Kirigami.Icon {
                                        anchors.centerIn: parent
                                        visible: !galleryCard.hasPicture
                                        width:  Kirigami.Units.iconSizes.enormous
                                        height: width
                                        source: galleryIdentity.iconSource
                                    }
                                }

                                Kirigami.Separator { Layout.fillWidth: true }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: Kirigami.Units.smallSpacing
                                    DeviceIdentity {
                                        id: galleryIdentity
                                        Layout.fillWidth: true
                                        // Beside a picture only: without one the
                                        // large icon above already says the type.
                                        showIcon:       galleryCard.hasPicture
                                        iconSize:       root.rowIconSize
                                        nameWraps:      true
                                        deviceType:     galleryCard.modelData.type
                                        deviceName:     galleryCard.modelData.name
                                        deviceIsActive: galleryCard.modelData.active
                                    }
                                    IconButton {
                                        flat: true
                                        Layout.alignment: Qt.AlignTop
                                        icon.name: "application-menu"
                                        onClicked: galleryCard.openMenu()
                                        Controls.ToolTip.text: qsTr("Actions")
                                        Controls.ToolTip.visible: hovered
                                    }
                                }
                                Controls.Label {
                                    Layout.fillWidth: true
                                    visible: text.length > 0
                                    text: galleryCard.modelData.comment ?? ""
                                    wrapMode: Text.Wrap
                                    opacity: 0.7
                                    font.pointSize: appManager1.textPointSize
                                }
                                Controls.Label {
                                    Layout.fillWidth: true
                                    visible: text.length > 0
                                    text: tableRowMenu.detailText(galleryCard.modelData)
                                    wrapMode: Text.Wrap
                                    font.pointSize: appManager1.textPointSize
                                }
                            }
                        }
                    }
                }
            }

            Kirigami.PlaceholderMessage {
                parent: galleryView
                anchors.centerIn: parent
                visible: root.galleryMode && root.devices.length === 0
                         && !appManager1.deviceUpdateIsRunning
                text: qsTr("No devices")
                icon.name: "drive-multidisk"
            }
        }

        // ── Table display (DVP-F1) ─────────────────────────────────────────
        // Header and rows follow the idiom already used on the Explore page.
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.tableMode
            clip: true

            Controls.HorizontalHeaderView {
                id: deviceTableHeader
                anchors { top: parent.top; left: parent.left; right: parent.right }
                syncView: deviceTable
                clip: true
                implicitHeight: 34
                resizableColumns: true

                delegate: Rectangle {
                    required property int    column
                    required property string display
                    color: Kirigami.Theme.backgroundColor
                    implicitHeight: deviceTableHeader.implicitHeight
                    // Full, unelided width (6 + label + 2 + room for the sort
                    // mark + 4), read by the double-click fit (CDT-F4).
                    implicitWidth: 12 + headerLabel.implicitWidth + Kirigami.Units.gridUnit

                    Controls.Label {
                        id: headerLabel
                        anchors {
                            left: parent.left; right: sortMark.left
                            verticalCenter: parent.verticalCenter
                            leftMargin: 6; rightMargin: 2
                        }
                        text: display
                        elide: Text.ElideRight
                        color: Kirigami.Theme.textColor
                    }

                    Controls.Label {
                        id: sortMark
                        anchors { right: parent.right; verticalCenter: parent.verticalCenter; rightMargin: 4 }
                        text: root.tableSortColumn === column ? (root.tableSortAscending ? "▲" : "▼") : ""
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
                            if (applicationWindow().headerTapped(deviceTable, deviceTableHeader, column,
                                                                 parent.width, eventPoint.position.x))
                                return
                            deviceTable.selectedRow = -1
                            if (root.tableSortColumn === column) {
                                root.tableSortAscending = !root.tableSortAscending
                            } else {
                                root.tableSortColumn    = column
                                root.tableSortAscending = true
                            }
                            appManager1.sortDeviceTable(root.tableSortColumn,
                                                        root.tableSortAscending ? 0 : 1)
                        }
                    }
                }
            }

            Kirigami.Separator {
                id: deviceTableHeaderSep
                anchors { top: deviceTableHeader.bottom; left: parent.left; right: parent.right }
            }

            Kirigami.PlaceholderMessage {
                anchors.centerIn: parent
                visible: deviceTable.rows === 0 && !appManager1.deviceUpdateIsRunning
                text: qsTr("No devices")
                icon.name: "drive-multidisk"
            }

            TableView {
                id: deviceTable
                anchors { top: deviceTableHeaderSep.bottom; left: parent.left; right: parent.right; bottom: parent.bottom }
                columnSpacing: 0
                rowSpacing: 0
                clip: true
                model: appManager1.deviceTableModel

                property int selectedRow: -1

                // Qualified: this file imports QtQuick.Controls under the
                // Controls namespace, so the bare type name is not in scope.
                Controls.ScrollBar.vertical:   Controls.ScrollBar { policy: Controls.ScrollBar.AsNeeded }
                Controls.ScrollBar.horizontal: Controls.ScrollBar { policy: Controls.ScrollBar.AsNeeded }

                rowHeightProvider: function(row) { return root.rowHeight }

                // Keyboard navigation (CDT-F5–F11), shared in Main.qml. No row
                // has a left-click action here, so Enter does nothing (CDT-F7).
                // Left/Right walk the tree in the "All" view (CDT-F10) and
                // scroll horizontally in the two flat views (CDT-F11).
                activeFocusOnTab: true
                Keys.onPressed: function(event) {
                    let actions = {
                        openMenu: function(r) {
                            let cell = deviceTable.itemAtCell(deviceTable.leftColumn, r)
                            if (cell) cell.openRowMenu(cell)
                        },
                        nameAt: function(r) {
                            let m = appManager1.deviceTableModel
                            return m.data(m.index(r, 0), Qt.DisplayRole)
                        }
                    }
                    if (root.viewFilter === "All") {
                        actions.treeInfo = function(r) { return appManager1.deviceTableRowInfo(r) }
                        actions.toggle   = function(r) { appManager1.toggleDeviceTableRow(r) }
                    }
                    applicationWindow().tableKeyPressed(deviceTable, event, actions)
                }
                columnWidthProvider: function(column) {
                    let w = deviceTable.explicitColumnWidth(column)
                    if (w >= 0) return w
                    return root.savedColumnWidths[column] ?? appManager1.deviceTableColumnWidth(column)
                }
                // TableView estimates its contentWidth from the columns loaded so
                // far, scaled to the full column count, which cut the scroll range
                // short in the "All" view: the last columns could not be reached.
                // The real sum is set instead, after every layout pass, as on
                // Search results and Explore.
                function columnsTotalWidth() {
                    let total = 0
                    for (let c = 0; c < columns; c++)
                        total += Math.max(0, deviceTable.columnWidthProvider(c))
                    return total
                }
                onColumnsChanged: contentWidth = columnsTotalWidth()
                // Saved once a resize settles, not on every step of a drag (CDT-F12).
                onLayoutChanged: {
                    contentWidth = columnsTotalWidth()
                    columnWidthSaveTimer.restart()
                }
                Timer {
                    id: columnWidthSaveTimer
                    interval: 500
                    onTriggered: root.savedColumnWidths =
                        applicationWindow().savePersistedColumnWidths(deviceTable, root.persistedColumnKeys(),
                                                                      root.savedColumnWidths)
                }

                delegate: Rectangle {
                    required property int    row
                    required property int    column
                    required property var    display
                    required property string alignment
                    required property string iconName
                    required property bool   isBoolean
                    required property bool   tick
                    required property bool   bold
                    required property bool   italic
                    required property bool   dimmed
                    required property int    deviceId
                    required property var    rowData
                    // Tree rows only; zero and false everywhere else, so the
                    // two flat views lay out exactly as they did (DVP-F11).
                    required property int    level
                    required property bool   hasChildren
                    required property bool   expanded

                    readonly property real treeIndent: level * Kirigami.Units.gridUnit

                    implicitHeight: root.rowHeight
                    // Full, unelided content width, read by the double-click fit
                    // (CDT-F4). The label's x already includes the tree indent,
                    // the disclosure control and the icon (CDT-C6, DVP-F11).
                    implicitWidth: isBoolean ? 12 + Kirigami.Units.iconSizes.small
                                             : cellLabel.x + cellLabel.implicitWidth + 6

                    color: deviceTable.selectedRow === row
                           ? applicationWindow().selectionHighlightColor
                           : (row % 2 === 0
                              ? applicationWindow().rowBaseColor
                              : applicationWindow().rowStripeColor)

                    Rectangle { // Column separator
                        visible: column > 0
                        anchors { top: parent.top; bottom: parent.bottom; left: parent.left }
                        width: 1
                        color: Kirigami.Theme.separatorColor ?? Kirigami.Theme.textColor
                        opacity: applicationWindow().columnSeparatorOpacity
                    }

                    // Expand/collapse, on tree rows that have children. Icon
                    // only - K2's tree has no text here either, so nothing to
                    // translate (DVP-C12).
                    // A real button, as the Explore tree has: hover and press
                    // feedback and a full-size target are what tell the user the
                    // chevron is clickable (CDT-F3). It replaces a bare icon
                    // with a 4px click margin, which looked lighter in a table
                    // cell but said nothing about being operable.
                    Controls.ToolButton {
                        id: treeBranchIcon
                        // Kept in the layout when the row has no children, so
                        // every name at the same depth starts at the same x.
                        opacity: hasChildren ? 1.0 : 0.0
                        enabled: hasChildren
                        // Above the row-wide MouseArea below, which is declared
                        // after this button and would otherwise sit on top of it
                        // and swallow every click on the chevron.
                        z: 2
                        anchors {
                            left: parent.left
                            verticalCenter: parent.verticalCenter
                            leftMargin: treeIndent
                        }
                        implicitWidth:  parent.height
                        implicitHeight: parent.height
                        icon.name: expanded ? "go-down-symbolic" : "go-next-symbolic"
                        icon.width:  Kirigami.Units.iconSizes.small
                        icon.height: Kirigami.Units.iconSizes.small
                        display: Controls.AbstractButton.IconOnly
                        // Ahead of the row's own handler, so opening a branch
                        // does not also select the device.
                        onClicked: appManager1.toggleDeviceTableRow(row)
                    }

                    // Device icon, in the Name cell only, as K2 draws it.
                    Kirigami.Icon {
                        id: deviceRowIcon
                        visible: iconName.length > 0
                        anchors {
                            left: parent.left
                            verticalCenter: parent.verticalCenter
                            // Past the chevron, and past the space kept for one
                            // even when this row has no children, so every name
                            // at the same depth starts at the same x.
                            // Past the disclosure button, whose space is kept
                            // even on a childless row so the names line up
                            // (CDT-F3).
                            leftMargin: 6 + treeIndent
                                        + (root.viewFilter === "All" && column === 0
                                           ? treeBranchIcon.width : 0)
                        }
                        source: iconName
                        implicitWidth:  root.rowIconSize
                        implicitHeight: root.rowIconSize
                    }

                    // Boolean columns carry a tick rather than a word (DVP-F5).
                    Kirigami.Icon {
                        visible: isBoolean && tick
                        anchors { left: parent.left; verticalCenter: parent.verticalCenter; leftMargin: 6 }
                        source: "dialog-ok-apply"
                        implicitWidth:  Kirigami.Units.iconSizes.small
                        implicitHeight: Kirigami.Units.iconSizes.small
                    }

                    Controls.Label {
                        id: cellLabel
                        visible: !isBoolean
                        anchors {
                            left: deviceRowIcon.visible ? deviceRowIcon.right : parent.left
                            right: parent.right
                            verticalCenter: parent.verticalCenter
                            leftMargin:  deviceRowIcon.visible ? 4 : 6
                            rightMargin: 6
                        }
                        text: display === undefined || display === null ? "" : String(display)
                        horizontalAlignment: alignment === "right" ? Text.AlignRight : Text.AlignLeft
                        elide: Text.ElideRight
                        clip: true
                        font.bold:   bold
                        font.italic: italic
                        color: deviceTable.selectedRow === row
                               ? Kirigami.Theme.highlightedTextColor
                               : ((dimmed || (rowData?.archived ?? false)) ? Kirigami.Theme.disabledTextColor
                                         : Kirigami.Theme.textColor)
                    }

                    // The row menu is the card's menu, unchanged (DVP-F6):
                    // the same delegate component is reused, driven by this
                    // row's data rather than by a card's. On the cell so the
                    // mouse and the Menu key share it (CDT-F8, CDT-C8);
                    // anchorItem null opens it at the pointer.
                    function openRowMenu(anchorItem) {
                        tableRowMenu.modelData = rowData
                        tableRowMenu.popup(anchorItem)
                    }

                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onClicked: function(mouse) {
                            deviceTable.selectedRow = row
                            deviceTable.forceActiveFocus()   // keyboard follows the click (CDT-F5)
                            if (mouse.button === Qt.RightButton)
                                parent.openRowMenu(null)
                        }
                        onPressAndHold: {
                            deviceTable.selectedRow = row
                            deviceTable.forceActiveFocus()
                            parent.openRowMenu(null)
                        }
                    }
                }
            }
        }

    }

    // Row context menu for the table. PageDevicesViewDelegate owns the one menu
    // definition; the table borrows it through this hidden instance rather than
    // repeating it, so the two can never drift apart (DVP-F6). The menu opens at
    // the cursor, so the host card being invisible does not affect placement.
    PageDevicesViewDelegate {
        id: tableRowMenu
        visible: false
        index: -1
        // Fully shaped, so none of the delegate's typed properties is ever fed
        // an undefined before the first row is picked.
        modelData: ({ deviceId: 0, parentId: 0, name: "", type: "",
                      path: "", parentType: "", level: 0,
                      active: false, groupId: 0 })

        function popup(anchorItem) { openContextMenu(anchorItem) }

        onEditRequested:    (id) => root.editDeviceRequested(id)
        onExploreRequested: (id) => root.exploreDeviceRequested(id)
        onSearchRequested:  (id) => root.searchDeviceRequested(id)

        onSplitSubDirRequested: (id, name) => {
            root.operationDeviceName = name
            splitSubDirConfirmDialog.deviceId = id
            splitSubDirConfirmDialog.open()
        }
        onSplitFileTypeRequested: (id, name, active) => {
            root.operationDeviceName = name
            root.operationDeviceActive = active
            splitFileTypeDialog.deviceId = id
            splitFileTypeDialog.deviceActive = active
            splitFileTypeDialog.open()
        }
        onVerifyRequested: (id, name) => {
            root.operationDeviceName = name
            verifyConfirmDialog.deviceId = id
            verifyConfirmDialog.open()
        }
        onVerifyMimeRequested: (id) => appManager1.verifyMimeTypes(id)
        onDuplicateRequested: (id, name) => appManager1.duplicateDevice(id, name)
        onUnassignRequested: (id, pid, name) => {
            root.operationDeviceName = name
            unassignDialog.deviceId = id
            unassignDialog.parentId = pid
            unassignDialog.open()
        }
        onDeleteRequested: (id, name, type) => {
            var check = appManager1.checkDeviceDeleteAllowed(id)
            if (!check.allowed) {
                operationResultLabel.text = check.errorMessage
                operationResultDialog.open()
                return
            }
            root.operationDeviceName = name
            deleteConfirmDialog.deviceId   = id
            deleteConfirmDialog.deviceType = type
            deleteConfirmDialog.linkCount  = appManager1.countBackupLinksForDevice(id)
            deleteConfirmDialog.open()
        }
        onAddVirtualChildRequested: (parentId) => root.createChildAndEdit(parentId, "Virtual")
        onAddStorageChildRequested: (parentId) => root.createChildAndEdit(parentId, "Storage")
        onAssignCatalogRequested: (virtualId) => {
            var err = appManager1.assignCatalogToDevice(appManager1.selectedDeviceId, virtualId)
            if (err.length > 0) {
                operationResultLabel.text = err
                operationResultDialog.open()
            }
        }
        onFilelightRequested: (id) => appManager1.launchFilelight(id)
    }
}
