import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import QtQuick.Dialogs

ColumnLayout {
    id: root
    spacing: 0

    property int    deviceId:   0
    property string deviceType: ""
    // Group of the loaded device (0=Physical, 1=Virtual); -1 until loadDevice() runs.
    // Drives the parent picker: a Physical-group catalog must sit under a Storage,
    // but a Virtual-group catalog (e.g. a search-results export) sits under a Virtual.
    property int    _groupId:   -1
    property string originalPath: ""
    property bool   searchResults: false   // catalog made from search results (SRS-C10)
    property bool   _originalIsFullDevice: false
    // Excludes are written to the database the moment one is added or removed,
    // so they never reach checkCatalogOptionChanges like the other options do.
    // Remembering that they changed lets Save offer the same re-scan.
    property bool   _excludesChanged: false
    property var    storagePictureList:    [""]
    // Under this form width the storage picture sits below its combo box instead
    // of at the top right (STI-F16; the one exception to PGL-C11).
    readonly property int pictureBelowWidth: 650
    // Largest share of the form width the picture takes at the top right.
    readonly property real pictureWidthShare: 0.45

    // Signals - dialogs live in Main.qml
    signal saveError(string message)
    signal catalogConfirmNeeded(string message, bool rescanNeeded, bool pathChanged)
    signal catalogUpdateContentNeeded()
    signal storagePathChangeNeeded(string previousPath, string newPath)
    signal saveCompleted()

    function finalizeSave() {
        appManager1.refreshDeviceList()
        saveCompleted()
    }

    // Blocking validation error of a save, at the top of the form
    // (SpecValidationRules; CLAUDE.md message presentation)
    function showSaveError(message) {
        saveErrorMessage.text = message
        saveErrorMessage.visible = true
    }

    function loadDevice() {
        saveErrorMessage.visible = false
        var d = appManager1.getDeviceDetails(deviceId)
        deviceType    = d.type
        _groupId      = d.groupId
        originalPath  = d.path
        searchResults = d.searchResults ?? false

        edit_lineEdit_Name.text = d.name
        edit_lineEdit_Comment.text = d.comment
        // Only offer parents in the same group, and never the device itself —
        // re-parenting can reorganise within a group but never cross groups.
        // _groupId is set above first so storageOnly is correct before selectById().
        edit_storageComboBox.groupFilter     = d.groupId
        edit_storageComboBox.excludeDeviceId = deviceId
        edit_storageComboBox.selectById(d.parentId)

        if (d.type !== "Virtual")
            edit_lineEdit_Path.text = searchResults ? d.searchResultsText : d.path

        if (d.type === "Catalog") {
            _originalIsFullDevice = d.isFullDevice

            for (var i = 0; i < edit_comboBox_FileType.model.length; i++) {
                if (edit_comboBox_FileType.model[i].value === d.fileType) {
                    edit_comboBox_FileType.currentIndex = i; break
                }
            }
            edit_checkBox_IncludeSubDir.checked = d.includeSubDir
            edit_comboBox_IncludeHidden.currentIndex = d.includeHidden ? 1 : 0
            for (var j = 0; j < edit_comboBox_Metadata.model.length; j++) {
                if (edit_comboBox_Metadata.model[j].value === d.includeMetadata) {
                    edit_comboBox_Metadata.currentIndex = j; break
                }
            }
            for (var k = 0; k < edit_comboBox_Checksum.model.length; k++) {
                if (edit_comboBox_Checksum.model[k].value === d.includeChecksum) {
                    edit_comboBox_Checksum.currentIndex = k; break
                }
            }

            excludeFoldersModel.clear()
            root._excludesChanged = false
            var folders = d.excludeFolders
            for (var f = 0; f < folders.length; f++)
                excludeFoldersModel.append({ folderPath: folders[f] })
        }

        if (d.type === "Storage") {
            edit_lineEdit_StorageExtId.text   = String(d.storageExtId)
            storageUserIdWarning.visible      = false
            edit_lineEdit_StorageType.text    = d.storageType
            edit_lineEdit_StorageLabel.text   = d.storageLabel
            edit_lineEdit_StorageFS.text      = d.storageFileSystem
            edit_lineEdit_TotalSpace.text     = String(d.totalSpace)
            edit_lineEdit_FreeSpace.text      = String(d.freeSpace)
            edit_lineEdit_Brand.text          = d.storageBrand
            edit_lineEdit_Model.text          = d.storageModel
            edit_lineEdit_SerialNumber.text   = d.storageSerialNumber
            edit_lineEdit_BuildDate.text      = d.storageBuildDate
            edit_lineEdit_Comment1.text       = d.storageComment1
            edit_lineEdit_Comment2.text       = d.storageComment2
            edit_lineEdit_Comment3.text       = d.storageComment3

            storagePictureList = appManager1.getStoragePictureList()
            var picIdx = storagePictureList.indexOf(d.storagePicturePath)
            edit_comboBox_StoragePicture.currentIndex = picIdx >= 0 ? picIdx : 0
        }
    }

    // Called from Main.qml Save action
    function triggerSave() {
        var name = edit_lineEdit_Name.text.trim()
        if (name === "") {
            saveError(qsTr("Provide a name for this device."))
            return
        }

        // The text shown for a search-results catalog is not a path: keep the stored one
        var path     = searchResults ? originalPath
                     : (deviceType !== "Virtual") ? appManager1.normalizeSourcePath(edit_lineEdit_Path.text) : ""
        var parentId = edit_storageComboBox.selectedDeviceId

        var err = appManager1.saveDeviceBasicFields(deviceId, name, parentId, path,
                                                   edit_lineEdit_Comment.text)
        if (err !== "") { saveError(err); return }

        if (deviceType === "Catalog") {
            var fileType = edit_comboBox_FileType.model[edit_comboBox_FileType.currentIndex].value
            var subdir   = edit_checkBox_IncludeSubDir.checked
            var hidden   = edit_comboBox_IncludeHidden.currentIndex === 1
            var metadata = edit_comboBox_Metadata.model[edit_comboBox_Metadata.currentIndex].value
            var checksum = edit_comboBox_Checksum.model[edit_comboBox_Checksum.currentIndex].value

            var pathChanged = (path !== originalPath && originalPath !== "")
            var check = appManager1.checkCatalogOptionChanges(deviceId, fileType, subdir, hidden, metadata, checksum, _originalIsFullDevice)
            var message = check.message
            if (pathChanged) {
                if (message !== "") message += "\n"
                message += qsTr("Source path: %1 → %2").arg(originalPath).arg(path)
            }
            // Listed without an old → new pair: the others are single values, this
            // is a list, and what matters is that the catalog no longer matches
            // what is on disk.
            if (root._excludesChanged) {
                if (message !== "") message += "\n"
                message += qsTr("Excluded folders or files changed")
            }
            var rescanNeeded = check.rescanNeeded || pathChanged || root._excludesChanged
            if (check.needsConfirmation || pathChanged || root._excludesChanged) {
                catalogConfirmNeeded(message, rescanNeeded, pathChanged)
                return
            }
            finalizeSave()
            return
        }

        if (deviceType === "Storage") {
            var storageFields = {
                "storageExtId":        parseInt(edit_lineEdit_StorageExtId.text) || 0,
                "storageType":         edit_lineEdit_StorageType.text,
                "storageLabel":        edit_lineEdit_StorageLabel.text,
                "storageFileSystem":   edit_lineEdit_StorageFS.text,
                "totalSpace":          parseInt(edit_lineEdit_TotalSpace.text) || 0,
                "freeSpace":           parseInt(edit_lineEdit_FreeSpace.text) || 0,
                "storageBrand":        edit_lineEdit_Brand.text,
                "storageModel":        edit_lineEdit_Model.text,
                "storageSerialNumber": edit_lineEdit_SerialNumber.text,
                "storageBuildDate":    edit_lineEdit_BuildDate.text,
                "storageComment1":     edit_lineEdit_Comment1.text,
                "storageComment2":     edit_lineEdit_Comment2.text,
                "storageComment3":     edit_lineEdit_Comment3.text,
                "storagePicturePath":  edit_comboBox_StoragePicture.currentIndex >= 0
                                       ? edit_comboBox_StoragePicture.model[edit_comboBox_StoragePicture.currentIndex] : ""
            }
            var storageErr = appManager1.saveStorageDetails(deviceId, storageFields)
            if (storageErr !== "") { saveError(storageErr); return }

            if (path !== originalPath && originalPath !== "") {
                storagePathChangeNeeded(originalPath, path)
                return
            }

            // A path set for the first time: no old indexes to repair, so no
            // dialog — just update the device, which is what fills in its space
            // figures. K2 does the same (mainwindow_tab_device_pr.cpp:769-776).
            if (path !== originalPath && originalPath === "" && path !== "") {
                appManager1.updateDevice(deviceId)
            }
        }

        finalizeSave()
    }

    // Called from Main.qml after catalog confirm dialog accepted
    function confirmCatalogSave(rescanNeeded, pathChanged) {
        var fileType = edit_comboBox_FileType.model[edit_comboBox_FileType.currentIndex].value
        var subdir   = edit_checkBox_IncludeSubDir.checked
        var hidden   = edit_comboBox_IncludeHidden.currentIndex === 1
        var metadata = edit_comboBox_Metadata.model[edit_comboBox_Metadata.currentIndex].value
        var checksum = edit_comboBox_Checksum.model[edit_comboBox_Checksum.currentIndex].value
        appManager1.saveCatalogOptions(deviceId, fileType, subdir, hidden, metadata, checksum, _originalIsFullDevice)

        if (pathChanged) {
            storagePathChangeNeeded(originalPath, appManager1.normalizeSourcePath(edit_lineEdit_Path.text))
        } else if (rescanNeeded) {
            catalogUpdateContentNeeded()
        } else {
            finalizeSave()
        }
    }

    Component.onCompleted: loadDevice()

    // ── Folder dialogs ─────────────────────────────────────────────────────────
    Component {   // a fresh dialog per open (openFreshDialog)
        id: editPathDialogComponent
        FolderDialog {
            id: editPathDialog
            onAccepted: edit_lineEdit_Path.text = appManager1.normalizeSourcePath(appManager1.pathFromFileUrl(selectedFolder.toString()))
        }
    }
    Component {   // a fresh dialog per open (openFreshDialog)
        id: editExcludeDialogComponent
        FolderDialog {
            id: editExcludeDialog
            onAccepted: edit_lineEdit_NewExcludeFolder.text = appManager1.normalizeSourcePath(appManager1.pathFromFileUrl(selectedFolder.toString()))
        }
    }

    ListModel { id: excludeFoldersModel }

    // The save already went through; this reports a duplicate number, it does not
    // refuse anything (STI-F5). Inline rather than a dialog or a passive notice:
    // it is a warning attached to a field the user can still correct.
    Kirigami.InlineMessage {
        id: saveErrorMessage
        Layout.fillWidth: true
        Layout.margins: Kirigami.Units.gridUnit
        type: Kirigami.MessageType.Warning
        showCloseButton: true
        visible: false
    }

    Kirigami.InlineMessage {
        id: storageUserIdWarning
        Layout.fillWidth: true
        Layout.margins: Kirigami.Units.gridUnit
        type: Kirigami.MessageType.Warning
        showCloseButton: true
        visible: false
        text: qsTr("Another storage already uses this ID.")
    }

    Connections {
        target: appManager1
        function onStorageUserIdDuplicate() { storageUserIdWarning.visible = true }
    }

    // ═══ Main Form ═════════════════════════════════════════════════════════════
    GridLayout {
        id: mainGrid
        Layout.fillWidth: true
        Layout.margins: Kirigami.Units.gridUnit
        columns: 2
        columnSpacing: Kirigami.Units.largeSpacing
        rowSpacing: Kirigami.Units.smallSpacing

        // ── Section: Identity ─────────────────────────────────────────────────
        RowLayout {
            Layout.columnSpan: 2
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.smallSpacing
            spacing: Kirigami.Units.largeSpacing
            Controls.Label { text: qsTr("Device"); color: applicationWindow().titleColor }
            Kirigami.Separator { Layout.fillWidth: true; Layout.alignment: Qt.AlignVCenter }
        }

        Controls.Label { text: qsTr("Type"); opacity: 0.7 }
        Controls.Label {
            id: deviceTypeLabel
            text: root.deviceType
            font.bold: true
            Layout.fillWidth: true
            Layout.rightMargin: storagePicture.reservedWidth

            // The storage picture (STI-F16). On a wide form it is at the top right,
            // drawn in the right margin that the rows beside it leave free, from
            // this row down to the File system row. On a narrow one it is drawn in
            // the space the Picture row leaves below itself. With no picture to
            // show both spaces are 0. Click opens it full size in the system image
            // viewer, as on the Devices cards.
            Image {
                id: storagePicture
                readonly property bool shown: root.deviceType === "Storage" && status === Image.Ready
                readonly property bool below: root.width < root.pictureBelowWidth
                readonly property real ratio: implicitHeight > 0 ? implicitWidth / implicitHeight : 1
                readonly property real reservedWidth:  shown && !below ? width + Kirigami.Units.largeSpacing : 0
                readonly property real reservedHeight: shown && below ? height + Kirigami.Units.largeSpacing : 0
                visible: shown
                x: below ? (mainGrid.width - width) / 2 - deviceTypeLabel.x
                         : deviceTypeLabel.width + Kirigami.Units.largeSpacing
                y: below ? storagePictureRow.y + storagePictureRow.height + Kirigami.Units.largeSpacing - deviceTypeLabel.y
                         : 0
                // Beside: as high as the rows next to it, up to a share of the form
                // width. Below: a fixed size, the one that share gives where the
                // layout switches, never higher than wide; smaller only when the
                // form itself is narrower.
                // Kept apart from width and height, which would depend on each other.
                readonly property real belowMaximum: Math.min(mainGrid.width, root.pictureBelowWidth * root.pictureWidthShare)
                readonly property real belowWidth:   Math.min(belowMaximum, belowMaximum * ratio)
                readonly property real besideHeight: edit_lineEdit_StorageFS.y + edit_lineEdit_StorageFS.height - deviceTypeLabel.y
                width:  below ? belowWidth : Math.min(besideHeight * ratio, root.width * root.pictureWidthShare)
                height: below ? belowWidth / ratio : besideHeight
                fillMode: Image.PreserveAspectFit
                verticalAlignment: Image.AlignTop
                autoTransform: true   // shown as taken: applies the photo's rotation (DVP-F37)

                HoverHandler { cursorShape: Qt.PointingHandCursor }
                TapHandler {
                    acceptedButtons: Qt.LeftButton
                    onTapped: Qt.openUrlExternally(storagePicture.source)
                }

                source: {
                    if (root.deviceType !== "Storage") return ""
                    var folder = appManager1.getStorageImageFolderPath()
                    if (folder === "") return ""
                    var sel = (edit_comboBox_StoragePicture.currentIndex >= 0 && root.storagePictureList.length > 0)
                              ? root.storagePictureList[edit_comboBox_StoragePicture.currentIndex] : ""
                    if (sel !== "")
                        return appManager1.pathToFileUrl(folder + "/" + sel)
                    // No picture chosen: <user Storage ID>.jpg, as K2 (STI-C8)
                    var storageId = edit_lineEdit_StorageExtId.text.trim()
                    if (storageId === "") return ""
                    return appManager1.pathToFileUrl(folder + "/" + storageId + ".jpg")
                }
            }
        }

        Controls.Label { text: qsTr("Name"); opacity: 0.7 }
        Controls.TextField {
            id: edit_lineEdit_Name
            Layout.fillWidth: true
            Layout.rightMargin: storagePicture.reservedWidth
            onTextEdited: saveErrorMessage.visible = false
        }

        Controls.Label { text: qsTr("Parent device"); opacity: root.deviceId === 1 ? 0.35 : 0.7 }
        DeviceTreeComboBox {
            id: edit_storageComboBox
            // Only a Physical-group catalog must be under a Storage. A Virtual-group
            // catalog is parented to a Virtual device, so storageOnly must stay off
            // there or the Virtual parent gets rejected and cleared to root on save.
            storageOnly: root.deviceType === "Catalog" && root._groupId === 0
            hideCatalogs: true
            hideArchived: true
            hideStorages: root.deviceType === "Storage"
            // The editor's parent must reflect only the loaded device + explicit
            // dropdown picks — never silently follow the Selection page.
            followAppSelection: false
            // Device id 1 is the reserved " Physical Group" root — it is the
            // structural top of the Physical hierarchy and must never be re-parented.
            enabled: root.deviceId !== 1
            Layout.fillWidth: true
            Layout.rightMargin: storagePicture.reservedWidth
        }

        // A free-text note available on every device type. Storage keeps its own
        // Comment 1/2/3 in addition to this one (SpecDeviceComment.md DCM-F5).
        Controls.Label { text: qsTr("Comment"); opacity: 0.7 }
        Controls.TextField {
            id: edit_lineEdit_Comment
            Layout.fillWidth: true
            Layout.rightMargin: storagePicture.reservedWidth
        }

        // Last row of the section, so the choice and the picture are seen
        // together (STI-F16).
        Controls.Label {
            text: qsTr("Picture"); opacity: 0.7; visible: root.deviceType === "Storage"
            Layout.bottomMargin: storagePicture.reservedHeight
        }
        RowLayout {
            id: storagePictureRow
            Layout.fillWidth: true
            Layout.bottomMargin: storagePicture.reservedHeight
            Layout.rightMargin: storagePicture.reservedWidth
            visible: root.deviceType === "Storage"
            ComboBoxFitted {
                id: edit_comboBox_StoragePicture
                Layout.fillWidth: true
                Layout.maximumWidth: Number.POSITIVE_INFINITY  // stretches with the form (CBX-C7)
                model: root.storagePictureList
            }
            IconButton {
                icon.name: "view-refresh"
                Controls.ToolTip.text: qsTr("Reload pictures")
                Controls.ToolTip.visible: hovered
                onClicked: {
                    var prev = edit_comboBox_StoragePicture.currentIndex >= 0
                               ? edit_comboBox_StoragePicture.model[edit_comboBox_StoragePicture.currentIndex] : ""
                    root.storagePictureList = appManager1.getStoragePictureList()
                    var idx = root.storagePictureList.indexOf(prev)
                    edit_comboBox_StoragePicture.currentIndex = idx >= 0 ? idx : 0
                }
            }
        }

        // ── Section: Path (Storage + Catalog) ─────────────────────────────────
        RowLayout {
            Layout.columnSpan: 2
            Layout.fillWidth: true
            Layout.rightMargin: storagePicture.reservedWidth
            Layout.topMargin: Kirigami.Units.largeSpacing + Kirigami.Units.smallSpacing
            visible: root.deviceType !== "Virtual"
            spacing: Kirigami.Units.largeSpacing
            Controls.Label { text: qsTr("Path"); color: applicationWindow().titleColor }
            Kirigami.Separator { Layout.fillWidth: true; Layout.alignment: Qt.AlignVCenter }
        }

        Controls.Label { text: qsTr("Source path"); opacity: 0.7; visible: root.deviceType !== "Virtual" }
        RowLayout {
            Layout.fillWidth: true
            Layout.rightMargin: storagePicture.reservedWidth
            visible: root.deviceType !== "Virtual"
            // A search-results catalog has no folder of its own: never editable (SRS-F23)
            enabled: !root.searchResults
            Controls.TextField {
                id: edit_lineEdit_Path
                Layout.fillWidth: true
                onTextEdited: saveErrorMessage.visible = false
                onEditingFinished: text = appManager1.normalizeSourcePath(text)
            }
            IconButton {
                icon.name: "folder-open"
                text: qsTr("Select the path")
                onClicked: {
                    var p = edit_lineEdit_Path.text.trim()
                    applicationWindow().openFreshDialog(editPathDialogComponent, p)
                }
            }
        }

        // ── Section: Catalog options ───────────────────────────────────────────
        RowLayout {
            Layout.columnSpan: 2
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.largeSpacing + Kirigami.Units.smallSpacing
            visible: root.deviceType === "Catalog"
            spacing: Kirigami.Units.largeSpacing
            Controls.Label { text: qsTr("Content options"); color: applicationWindow().titleColor }
            Kirigami.Separator { Layout.fillWidth: true; Layout.alignment: Qt.AlignVCenter }
        }

        Controls.Label { text: qsTr("File type"); opacity: 0.7; visible: root.deviceType === "Catalog" }
        ComboBoxFitted {
            id: edit_comboBox_FileType
            Layout.fillWidth: true
            Layout.maximumWidth: Number.POSITIVE_INFINITY  // stretches with the form (CBX-C7)
            rowLeadingWidth: Kirigami.Units.iconSizes.small + Kirigami.Units.smallSpacing * 2  // row icon
            visible: root.deviceType === "Catalog"
            textRole: "text"
            valueRole: "value"
            displayText: ""
            model: [
                { text: qsTr("All"),   value: "All",   iconName: "folder"                 },
                { text: qsTr("Audio"), value: "Audio", iconName: "audio-x-mpeg"            },
                { text: qsTr("Image"), value: "Image", iconName: "image-jpeg"              },
                { text: qsTr("Text"),  value: "Text",  iconName: "view-list-text"          },
                { text: qsTr("Video"), value: "Video", iconName: "video-mp4"               },
                { text: qsTr("Other"), value: "Other", iconName: "document-open"           },
                { text: qsTr("None"),  value: "None",  iconName: "application-x-zerosize" }
            ]
            currentIndex: 0
            delegate: Controls.ItemDelegate {
                width: ListView.view ? ListView.view.width : edit_comboBox_FileType.width  // fills the list, which may be wider than the box
                text: modelData.text
                icon.name: modelData.iconName
                highlighted: edit_comboBox_FileType.highlightedIndex === index
            }
            contentItem: RowLayout {
                function positionToRectangle(pos) { return Qt.rect(0, 0, 0, 0) }
                property int selectionStart: 0
                spacing: Kirigami.Units.smallSpacing
                Item { width: Kirigami.Units.smallSpacing }
                Kirigami.Icon {
                    source: edit_comboBox_FileType.currentIndex >= 0
                            ? edit_comboBox_FileType.model[edit_comboBox_FileType.currentIndex].iconName : ""
                    implicitWidth:  Kirigami.Units.iconSizes.small
                    implicitHeight: Kirigami.Units.iconSizes.small
                }
                Controls.Label {
                    text: edit_comboBox_FileType.currentIndex >= 0
                          ? edit_comboBox_FileType.model[edit_comboBox_FileType.currentIndex].text : ""
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }

        Controls.Label { text: qsTr("Include subfolders"); opacity: 0.7; visible: root.deviceType === "Catalog" }
        Controls.CheckBox {
            id: edit_checkBox_IncludeSubDir
            checked: true
            visible: root.deviceType === "Catalog"
        }

        Controls.Label { text: qsTr("Include hidden files"); opacity: 0.7; visible: root.deviceType === "Catalog" }
        ComboBoxFitted {
            id: edit_comboBox_IncludeHidden
            Layout.fillWidth: true
            Layout.maximumWidth: Number.POSITIVE_INFINITY  // stretches with the form (CBX-C7)
            visible: root.deviceType === "Catalog"
            model: [ qsTr("None"), qsTr("All") ]
            currentIndex: 0
        }

        Controls.Label { text: qsTr("Include metadata"); opacity: 0.7; visible: root.deviceType === "Catalog" }
        ComboBoxFitted {
            id: edit_comboBox_Metadata
            Layout.fillWidth: true
            Layout.maximumWidth: Number.POSITIVE_INFINITY  // stretches with the form (CBX-C7)
            visible: root.deviceType === "Catalog"
            textRole: "text"
            valueRole: "value"
            model: [
                { text: qsTr("None"),           value: "None"          },
                { text: qsTr("Media Basic"),     value: "MediaBasic"    },
                { text: qsTr("Media Extended"),  value: "MediaExtended" },
                { text: qsTr("Full Extended"),   value: "FullExtended"  }
            ]
            currentIndex: 0
        }

        Controls.Label { text: qsTr("Include checksum"); opacity: 0.7; visible: root.deviceType === "Catalog" }
        ComboBoxFitted {
            id: edit_comboBox_Checksum
            Layout.fillWidth: true
            Layout.maximumWidth: Number.POSITIVE_INFINITY  // stretches with the form (CBX-C7)
            visible: root.deviceType === "Catalog"
            textRole: "text"
            valueRole: "value"
            model: [
                { text: qsTr("None"),  value: "None"   },
                { text: "SHA-256",     value: "SHA256" }
            ]
            currentIndex: 0
        }

        // ── Exclude folders or files (Catalog) — sub-title within Content options ─
        Controls.Label {
            text: qsTr("Exclude folders or files")
            Layout.columnSpan: 2
            Layout.topMargin: Kirigami.Units.smallSpacing
            visible: root.deviceType === "Catalog"
        }

        Controls.Label { text: qsTr("Path or name to exclude"); opacity: 0.7; visible: root.deviceType === "Catalog" }
        RowLayout {
            Layout.fillWidth: true
            visible: root.deviceType === "Catalog"
            Controls.TextField {
                id: edit_lineEdit_NewExcludeFolder
                Layout.fillWidth: true
                placeholderText: qsTr("Path or name to exclude")
                onEditingFinished: text = appManager1.normalizeSourcePath(text)
            }
            IconButton {
                icon.name: "folder-open"
                text: qsTr("Select the path")
                onClicked: {
                    var p = edit_lineEdit_Path.text.trim()
                    applicationWindow().openFreshDialog(editExcludeDialogComponent, p)
                }
            }
            Controls.Button {
                icon.name: "list-add"
                text: qsTr("Add")
                onClicked: {
                    var p = appManager1.normalizeSourcePath(edit_lineEdit_NewExcludeFolder.text)
                    if (p === "") return
                    if (appManager1.addDeviceExcludeFolder(deviceId, p)) {
                        for (var i = 0; i < excludeFoldersModel.count; i++)
                            if (excludeFoldersModel.get(i).folderPath === p) return
                        excludeFoldersModel.append({ folderPath: p })
                        root._excludesChanged = true
                        edit_lineEdit_NewExcludeFolder.text = ""
                    }
                }
            }
        }

        Item { Layout.preferredWidth: 1; visible: root.deviceType === "Catalog" }
        ColumnLayout {
            Layout.fillWidth: true
            visible: root.deviceType === "Catalog"
            spacing: 2
            Repeater {
                model: excludeFoldersModel
                delegate: RowLayout {
                    Layout.fillWidth: true
                    Controls.Label { text: folderPath; elide: Text.ElideMiddle; Layout.fillWidth: true }
                    IconButton {
                        icon.name: "edit-delete"; flat: true
                        text: qsTr("Remove")
                        onClicked: {
                            // Set before removing: remove() destroys this very
                            // delegate, and anything after it in the handler is
                            // abandoned with it — which is why removing an
                            // exclusion offered no re-scan.
                            root._excludesChanged = true
                            appManager1.removeDeviceExcludeFolder(deviceId, folderPath)
                            excludeFoldersModel.remove(index)
                        }
                    }
                }
            }
        }

        // ── Section: Storage details ───────────────────────────────────────────
        RowLayout {
            Layout.columnSpan: 2
            Layout.fillWidth: true
            Layout.rightMargin: storagePicture.reservedWidth
            Layout.topMargin: Kirigami.Units.largeSpacing + Kirigami.Units.smallSpacing
            visible: root.deviceType === "Storage"
            spacing: Kirigami.Units.largeSpacing
            Controls.Label { text: qsTr("Storage details"); color: applicationWindow().titleColor }
            Kirigami.Separator { Layout.fillWidth: true; Layout.alignment: Qt.AlignVCenter }
        }

        Controls.Label { text: qsTr("Storage ID"); opacity: 0.7; visible: root.deviceType === "Storage" }
        Controls.TextField {
            id: edit_lineEdit_StorageExtId
            Layout.fillWidth: true
            Layout.rightMargin: storagePicture.reservedWidth
            visible: root.deviceType === "Storage"
            // The warning goes away as soon as the number it complained about is edited.
            onTextEdited: storageUserIdWarning.visible = false
        }

        Controls.Label { text: qsTr("Type"); opacity: 0.7; visible: root.deviceType === "Storage" }
        Controls.TextField { id: edit_lineEdit_StorageType; Layout.fillWidth: true; Layout.rightMargin: storagePicture.reservedWidth; visible: root.deviceType === "Storage" }

        Controls.Label { text: qsTr("Label"); opacity: 0.7; visible: root.deviceType === "Storage" }
        Controls.TextField { id: edit_lineEdit_StorageLabel; Layout.fillWidth: true; Layout.rightMargin: storagePicture.reservedWidth; visible: root.deviceType === "Storage" }

        Controls.Label { text: qsTr("File system"); opacity: 0.7; visible: root.deviceType === "Storage" }
        Controls.TextField { id: edit_lineEdit_StorageFS; Layout.fillWidth: true; Layout.rightMargin: storagePicture.reservedWidth; visible: root.deviceType === "Storage" }

        Controls.Label { text: qsTr("Total space (bytes)"); opacity: 0.7; visible: root.deviceType === "Storage" }
        RowLayout {
            Layout.fillWidth: true
            visible: root.deviceType === "Storage"
            Controls.Label {
                text: appManager1.formatDataSize(parseInt(edit_lineEdit_TotalSpace.text) || 0)
                opacity: 0.7
                visible: text.length > 0
                Layout.preferredWidth: 75
                horizontalAlignment: Text.AlignRight

            }
            Controls.TextField {
                id: edit_lineEdit_TotalSpace
                Layout.fillWidth: true
                inputMethodHints: Qt.ImhDigitsOnly
                horizontalAlignment: Text.AlignLeft
            }
        }

        Controls.Label { text: qsTr("Free space (bytes)"); opacity: 0.7; visible: root.deviceType === "Storage" }
        RowLayout {
            Layout.fillWidth: true
            visible: root.deviceType === "Storage"
            Controls.Label {
                text: appManager1.formatDataSize(parseInt(edit_lineEdit_FreeSpace.text) || 0)
                opacity: 0.7
                visible: text.length > 0
                Layout.preferredWidth: 75
                horizontalAlignment: Text.AlignRight
            }
            Controls.TextField {
                id: edit_lineEdit_FreeSpace
                Layout.fillWidth: true
                inputMethodHints: Qt.ImhDigitsOnly
            }
       }

        Item { visible: root.deviceType === "Storage"; Layout.preferredWidth: 1 }
        Controls.Button {
            visible: root.deviceType === "Storage"
            text: qsTr("Refresh from disk")
            icon.name: "view-refresh"
            // Reads the device from the database, so a path only typed into the
            // form is invisible to it. Disabled until the path has been saved,
            // rather than being clickable and appearing to do nothing.
            enabled: root.originalPath !== ""
            onClicked: {
                var updated = appManager1.refreshStorageFromDisk(root.deviceId)
                if (updated.error === "") {
                    edit_lineEdit_TotalSpace.text   = String(updated.totalSpace)
                    edit_lineEdit_FreeSpace.text    = String(updated.freeSpace)
                    edit_lineEdit_StorageType.text  = updated.storageType
                    edit_lineEdit_StorageLabel.text = updated.storageLabel
                    edit_lineEdit_StorageFS.text    = updated.fileSystem
                } else {
                    showPassiveNotification(updated.error)
                }
            }
        }

        Controls.Label { text: qsTr("Brand"); opacity: 0.7; visible: root.deviceType === "Storage" }
        Controls.TextField { id: edit_lineEdit_Brand; Layout.fillWidth: true; visible: root.deviceType === "Storage" }

        Controls.Label { text: qsTr("Model"); opacity: 0.7; visible: root.deviceType === "Storage" }
        Controls.TextField { id: edit_lineEdit_Model; Layout.fillWidth: true; visible: root.deviceType === "Storage" }

        Controls.Label { text: qsTr("Serial number"); opacity: 0.7; visible: root.deviceType === "Storage" }
        Controls.TextField { id: edit_lineEdit_SerialNumber; Layout.fillWidth: true; visible: root.deviceType === "Storage" }

        Controls.Label { text: qsTr("Build date"); opacity: 0.7; visible: root.deviceType === "Storage" }
        Controls.TextField { id: edit_lineEdit_BuildDate; Layout.fillWidth: true; visible: root.deviceType === "Storage" }

        Controls.Label { text: qsTr("Comment 1"); opacity: 0.7; visible: root.deviceType === "Storage" }
        Controls.TextField { id: edit_lineEdit_Comment1; Layout.fillWidth: true; visible: root.deviceType === "Storage" }

        Controls.Label { text: qsTr("Comment 2"); opacity: 0.7; visible: root.deviceType === "Storage" }
        Controls.TextField { id: edit_lineEdit_Comment2; Layout.fillWidth: true; visible: root.deviceType === "Storage" }

        Controls.Label { text: qsTr("Comment 3"); opacity: 0.7; visible: root.deviceType === "Storage" }
        Controls.TextField { id: edit_lineEdit_Comment3; Layout.fillWidth: true; visible: root.deviceType === "Storage" }

        Item { Layout.columnSpan: 2; Layout.preferredHeight: Kirigami.Units.gridUnit }
    }
}
