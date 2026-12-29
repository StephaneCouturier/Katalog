import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

ScrollablePageFitted {
    id: root
    property Kirigami.Action escapeAction: escapeCloseAction  // Esc (KBS-F1)

    // -1 = creating a new link; >= 0 = editing the link with this mapping id.
    property int editMappingId: -1
    // Initial values used to pre-fill the form when editing (set via showLayer props).
    property var mappingData: null
    function isResultsType(t) { return t === "ResultsCopy" || t === "ResultsArchive" }
    // The type chosen in the form is Results Backup or Results Archive
    readonly property bool resultsLink: isResultsType(typeCombo.currentValue)

    // Creating: another kind of type drops a source or target that no longer fits, and
    // sets the default conflict mode of that kind (BKP-F23, BKP-F42)
    onResultsLinkChanged: {
        if (editMappingId >= 0) return
        if (sourceCombo.selectionIsSearchResults() !== resultsLink) sourceCombo.selectById(0)
        if (targetCombo.selectionIsSearchResults())                 targetCombo.selectById(0)
        conflictModeCombo.currentIndex = conflictModeCombo.indexOfValue(resultsLink ? "Skip" : "RenameOldest")
    }

    title: editMappingId < 0 ? qsTr("Add Link") : qsTr("Edit Link")

    Component.onCompleted: {
        if (editMappingId >= 0 && mappingData) {
            nameField.text          = mappingData.mappingName
            var ti = typeCombo.indexOfValue(mappingData.mappingType)
            if (ti >= 0) typeCombo.currentIndex = ti
            sourceCombo.selectById(mappingData.sourceDeviceId)
            targetCombo.selectById(mappingData.targetDeviceId)
            strictCopyCheck.checked = mappingData.strictCopy
            var ci = conflictModeCombo.indexOfValue(mappingData.conflictMode)
            if (ci >= 0) conflictModeCombo.currentIndex = ci
            sourceDriveCheck.checked = mappingData.sourceDrive
            includeEmptyDirsCheck.checked = mappingData.includeEmptyDirs
            structureCombo.currentIndex = mappingData.flat ? 1 : 0
        }
    }

    // Generate a suggested name from source → target names
    function generateName() {
        var srcName = sourceCombo.selectedDeviceName
        var tgtName = targetCombo.selectedDeviceName
        if (srcName && tgtName)
            nameField.text = srcName + " -> " + tgtName
    }

    function save() {
        // Options hidden for a Results link have fixed values (BKP-F42)
        var strict = resultsLink || (typeCombo.currentValue !== "Archive" && strictCopyCheck.checked)
        var sourceDrive = !resultsLink && sourceDriveCheck.checked
        var includeEmpty = !resultsLink && includeEmptyDirsCheck.checked
        var sameFolder = resultsLink && structureCombo.currentIndex === 1
        var err = editMappingId < 0
            ? appManager1.createBackupMapping(
                nameField.text.trim(),
                typeCombo.currentValue,
                sourceCombo.selectedDeviceId,
                targetCombo.selectedDeviceId,
                strict,
                conflictModeCombo.currentValue,
                sourceDrive,
                includeEmpty,
                sameFolder)
            : appManager1.updateBackupMapping(
                editMappingId,
                nameField.text.trim(),
                typeCombo.currentValue,
                sourceCombo.selectedDeviceId,
                targetCombo.selectedDeviceId,
                strict,
                conflictModeCombo.currentValue,
                sourceDrive,
                includeEmpty,
                sameFolder)
        if (err) {
            errorMessage.text    = err
            errorMessage.visible = true
        } else {
            closeLayer()
        }
    }

    function closeLayer() {
        pageStack.layers.pop()
    }

    actions: [
        Kirigami.Action {
            text:        qsTr("Save")
            icon.name:   "document-save"
            displayHint: Kirigami.DisplayHint.KeepVisible
            onTriggered: root.save()
        },
        Kirigami.Action {
            id: escapeCloseAction
            text:        qsTr("Cancel")
            icon.name:   "dialog-cancel"
            displayHint: Kirigami.DisplayHint.KeepVisible
            onTriggered: root.closeLayer()
        }
    ]

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing
        width: parent.width

        Kirigami.InlineMessage {
            id: errorMessage
            Layout.fillWidth: true
            type: Kirigami.MessageType.Error
            visible: false
            showCloseButton: true
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: Kirigami.Units.largeSpacing
            rowSpacing: Kirigami.Units.smallSpacing

            // Definition
            RowLayout {
                Layout.columnSpan: 2
                Layout.fillWidth: true
                Layout.topMargin: Kirigami.Units.smallSpacing
                spacing: Kirigami.Units.largeSpacing
                Controls.Label { text: qsTr("Definition"); color: applicationWindow().titleColor }
                Kirigami.Separator { Layout.fillWidth: true; Layout.alignment: Qt.AlignVCenter }
            }

            // Type
            Controls.Label { text: qsTr("Type"); opacity: 0.7 }
            ComboBoxFitted {
                id: typeCombo
                textRole:  "text"
                valueRole: "value"
                // All types when creating; an edited link stays a Catalog or a Results
                // link (BKP-F23, BKP-F24, BKP-F45)
                model: [
                    { value: "Backup",         text: qsTr("Catalog Backup")  },
                    { value: "Archive",        text: qsTr("Catalog Archive") },
                    { value: "ResultsCopy",    text: qsTr("Results Backup")  },
                    { value: "ResultsArchive", text: qsTr("Results Archive") }
                ].filter(t => root.editMappingId < 0 || !root.mappingData
                              || root.isResultsType(t.value) === root.isResultsType(root.mappingData.mappingType))
                onCurrentValueChanged: {
                    // Archive mode disables strict copy
                    strictCopyCheck.enabled = (currentValue !== "Archive")
                    if (currentValue === "Archive") strictCopyCheck.checked = false
                }
            }

            Controls.Label { text: qsTr("Source catalog"); opacity: 0.7 }
            DeviceTreeComboBox {
                id: sourceCombo
                Layout.preferredWidth: Kirigami.Units.gridUnit * 24
                Layout.maximumWidth: Kirigami.Units.gridUnit * 24  // set width, shrinks only to fit (CBX-C7)
                catalogOnly: true
                hideArchived: true
                // Search Results catalogs for a Results link, all others for a Catalog link
                // (BKP-F23, BKP-F24)
                searchResultsOnly: root.resultsLink
                hideSearchResults: !root.resultsLink
            }

            // Path of the selected catalog, display only (BKP-F30)
            Item { visible: sourcePathLabel.visible }
            Controls.Label {
                id: sourcePathLabel
                readonly property string path: sourceCombo.selectedDeviceId > 0
                    ? (appManager1.getDeviceDetails(sourceCombo.selectedDeviceId).path ?? "") : ""
                text: path
                visible: path !== "" && !root.resultsLink   // no path of its own
                opacity: 0.7
                elide: Text.ElideMiddle
                Layout.preferredWidth: Kirigami.Units.gridUnit * 24
                Layout.maximumWidth: Kirigami.Units.gridUnit * 24
            }

            Controls.Label { text: qsTr("Target catalog"); opacity: 0.7 }
            DeviceTreeComboBox {
                id: targetCombo
                Layout.preferredWidth: Kirigami.Units.gridUnit * 24
                Layout.maximumWidth: Kirigami.Units.gridUnit * 24  // set width, shrinks only to fit (CBX-C7)
                catalogOnly: true
                hideArchived: true
                hideSearchResults: true   // no folder to copy into (BKP-F23, BKP-F24)
            }

            // Path of the selected catalog, display only (BKP-F30)
            Item { visible: targetPathLabel.visible }
            Controls.Label {
                id: targetPathLabel
                readonly property string path: targetCombo.selectedDeviceId > 0
                    ? (appManager1.getDeviceDetails(targetCombo.selectedDeviceId).path ?? "") : ""
                text: path
                visible: path !== ""
                opacity: 0.7
                elide: Text.ElideMiddle
                Layout.preferredWidth: Kirigami.Units.gridUnit * 24
                Layout.maximumWidth: Kirigami.Units.gridUnit * 24
            }

            // Name + auto-generate, from the two catalogs above
            Controls.Label { text: qsTr("Name"); opacity: 0.7 }
            RowLayout {
                // Field + button end level with the combo boxes above (gridUnit*24)
                Layout.preferredWidth: Kirigami.Units.gridUnit * 24
                Layout.maximumWidth: Kirigami.Units.gridUnit * 24
                Controls.TextField {
                    id: nameField
                    placeholderText: qsTr("e.g. Docs -> NAS_Docs")
                    Layout.fillWidth: true
                }
                IconButton {
                    icon.name: "system-run"
                    Controls.ToolTip.text: qsTr("Auto-generate name")
                    Controls.ToolTip.visible: hovered
                    onClicked: root.generateName()
                }
            }

            // Options
            RowLayout {
                Layout.columnSpan: 2
                Layout.fillWidth: true
                Layout.topMargin: Kirigami.Units.largeSpacing + Kirigami.Units.smallSpacing
                spacing: Kirigami.Units.largeSpacing
                Controls.Label { text: qsTr("Options"); color: applicationWindow().titleColor }
                Kirigami.Separator { Layout.fillWidth: true; Layout.alignment: Qt.AlignVCenter }
            }

            Controls.Label { text: qsTr("Folders"); opacity: 0.7 }
            // Results links: where the files go in the target (BKP-F38)
            ComboBoxFitted {
                id: structureCombo
                visible: root.resultsLink
                model: [ qsTr("Mirror folder structure exactly (default)"),
                         qsTr("All files in the same target folder") ]
            }
            // Catalog links only, as Strict copy and Source mode below (BKP-F24)
            Controls.CheckBox {
                id: includeEmptyDirsCheck
                visible: !root.resultsLink
                text: qsTr("Include empty")
                checked: true
            }

            Controls.Label { text: qsTr("Strict copy"); opacity: 0.7; visible: !root.resultsLink }
            Controls.CheckBox {
                id: strictCopyCheck
                visible: !root.resultsLink
                text: qsTr("Keep multiple occurrences of the same file (name & size)")
                checked: true
            }

            Controls.Label { text: qsTr("On conflict"); opacity: 0.7 }
            ComboBoxFitted {
                id: conflictModeCombo
                textRole:  "text"
                valueRole: "value"
                model: [
                    { value: "RenameOldest", text: qsTr("Rename oldest - rename target, copy source") },
                    { value: "Skip",         text: qsTr("Skip - leave target untouched") }
                ]
            }

            Controls.Label { text: qsTr("Source mode"); opacity: 0.7; visible: !root.resultsLink }
            Controls.CheckBox {
                id: sourceDriveCheck
                visible: !root.resultsLink
                text: qsTr("Scan source drive directly (requires connected source)")
            }
        }
    }
}
