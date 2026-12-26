import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: root
    spacing: 0

    // Global card text scale from the drawer slider (1.0 = default). Mirrors the
    // Selection/Devices pages so all card-based views resize together.
    property real cardScale: 1.0

    // Internal state
    property string filterType:        "None"   // "None"|"Source"|"Target"
    property string mappingTypeFilter: "All"    // "All"|"Backup"|"Archive"|"ResultsCopy"|"ResultsArchive"

    // Links that move files out of their source: Catalog Archive and Results
    // Archive share the archive wording, icon and colour (BKP-F46)
    function isArchiveType(t) { return t === "Archive" || t === "ResultsArchive" }
    property var    mappings:          []
    property var    totals:            ({})
    property int    runningMappingId:  -1
    property bool   isPaused:          false
    property int    progressFilesDone: 0
    property int    progressTotalFiles:0
    property real   progressFraction:  0.0
    property string progressFile:      ""
    property string lastReportSummary: ""
    property string lastExportFilePath: ""
    property bool   lastReportIsError: false
    property bool   runningIsArchive:  false   // type of the mapping currently running
    property string progressSpeedStr:  ""      // e.g. "12.3 MB/s"
    property string progressEtaStr:    ""      // e.g. "2:30"
    property double runStartMs:         0       // Date.now() when the run started

    // The listed links that can actually run: same condition the per-card Run button
    // uses. Filtering the page IS the selection (SpecBackup.md BKP-F18).
    function runnableListedIds() {
        var ids = []
        for (var i = 0; i < root.mappings.length; i++) {
            var m = root.mappings[i]
            if (m.sourceActive && m.targetActive)
                ids.push(m.mappingId)
        }
        return ids
    }

    // Figures for the confirmation. Deliberately built from the totals already on the
    // cards, not from a compare: an exact volume is what Preview computes (BKP-F16), and
    // running it for every link would double the work. The archive figure is a sound
    // upper bound; the backup figure is only approximate, and BKP-F19 requires both to
    // be worded that way.
    function listedRunSummary() {
        var r = { total: 0, backupCount: 0, archiveCount: 0,
                  backupBytes: 0, archiveBytes: 0, skipped: 0 }
        for (var i = 0; i < root.mappings.length; i++) {
            var m = root.mappings[i]
            if (!m.sourceActive || !m.targetActive) { r.skipped++; continue }
            r.total++
            if (root.isArchiveType(m.mappingType)) {
                r.archiveCount++
                r.archiveBytes += m.sourceSize
            } else {
                r.backupCount++
                if (m.sizeDiff > 0) r.backupBytes += m.sizeDiff
            }
        }
        return r
    }

    // Signals for sub-page navigation (connected in Main.qml)
    signal requestAddMapping()
    signal requestPreviewMapping(int mappingId)
    signal requestEditMapping(var mappingData)
    signal requestReport()   // BKP-F29

    function refresh() {
        var deviceId = appManager1.selectedDeviceId
        root.mappings = appManager1.getBackupMappings(root.filterType, deviceId, root.mappingTypeFilter)
        root.totals   = appManager1.getBackupTotals(root.filterType, deviceId, root.mappingTypeFilter)
    }

    // Off-screen refreshes are deferred: getBackupMappings() + getBackupTotals() ran
    // synchronously on every Selection card tap (via onSelectedDeviceChanged), delaying
    // the card-highlight repaint. Mark dirty when hidden and refresh once, on becoming
    // visible.
    property bool needsRefresh: false
    function requestRefresh() {
        if (root.visible) root.refresh()
        else root.needsRefresh = true
    }
    onVisibleChanged: if (visible && needsRefresh) { needsRefresh = false; refresh() }

    // Format a duration in seconds as M:SS or H:MM:SS
    function formatDuration(totalSec) {
        totalSec = Math.max(0, Math.round(totalSec))
        var h = Math.floor(totalSec / 3600)
        var m = Math.floor((totalSec % 3600) / 60)
        var s = totalSec % 60
        var ss = (s < 10 ? "0" : "") + s
        if (h > 0) {
            var mm = (m < 10 ? "0" : "") + m
            return h + ":" + mm + ":" + ss
        }
        return m + ":" + ss
    }

    Component.onCompleted: {
        var mt = appManager1.getBackupSetting("MappingTypeFilter")
        if (mt !== "") {
            root.mappingTypeFilter = mt
            var mi = typeFilterCombo.indexOfValue(mt)
            if (mi >= 0) typeFilterCombo.currentIndex = mi
        }
        var ft = appManager1.getBackupSetting("FilterType")
        if (ft !== "") root.filterType = ft
        refresh()
    }

    Connections {
        target: appManager1
        function onSelectedDeviceChanged()   { root.requestRefresh() }
        function onBackupMappingsChanged()   { root.requestRefresh() }
        function onBackupProgress(filesDone, totalFiles, bytesCopied, totalBytes, currentFile) {
            root.progressFilesDone  = filesDone
            root.progressTotalFiles = totalFiles
            root.progressFraction   = (totalBytes > 0) ? bytesCopied / totalBytes : 0
            root.progressFile       = currentFile

            // Average speed + ETA from cumulative bytes over elapsed time
            var elapsedSec = (Date.now() - root.runStartMs) / 1000
            if (elapsedSec > 0.5 && bytesCopied > 0) {
                var bytesPerSec = bytesCopied / elapsedSec
                root.progressSpeedStr = appManager1.formatDataSize(bytesPerSec) + "/s"
                if (totalBytes > bytesCopied && bytesPerSec > 0)
                    root.progressEtaStr = root.formatDuration((totalBytes - bytesCopied) / bytesPerSec)
                else
                    root.progressEtaStr = ""
            }
        }
        function onBackupFinished(copiedCount, movedCount, renamedCount, conflictCount, errorCount, totalBytesCopied, wasCancelled) {
            root.runningMappingId  = -1
            root.isPaused          = false
            root.progressFraction  = 1.0
            root.progressFile      = ""
            root.progressSpeedStr  = ""
            root.progressEtaStr    = ""
            root.lastReportIsError = false
            var status = wasCancelled ? qsTr("Cancelled") : qsTr("Completed")
            var transferred = copiedCount + movedCount
            root.lastReportSummary = status + " - "
                + (root.runningIsArchive ? qsTr("Moved: %1").arg(transferred)
                                         : qsTr("Copied: %1").arg(transferred))
                + (renamedCount > 0 ? " · " + qsTr("Archived & copied: %1").arg(renamedCount) : "")
                + (conflictCount > 0 ? " · " + qsTr("Conflicts: %1").arg(conflictCount) : "")
                + (errorCount    > 0 ? " · " + qsTr("Errors: %1").arg(errorCount)        : "")
            root.refresh()
        }
        // The running link is now decided in AppManager, so a link started by the
        // sequencer highlights its card exactly as a clicked one does (BKP-C10).
        function onRunningBackupMappingIdChanged() {
            var id = appManager1.runningBackupMappingId
            if (id === -1)
                return
            root.runningMappingId   = id
            root.runningIsArchive   = false
            for (var i = 0; i < root.mappings.length; i++)
                if (root.mappings[i].mappingId === id)
                    root.runningIsArchive = root.isArchiveType(root.mappings[i].mappingType)
            root.isPaused           = false
            root.progressFraction   = 0
            root.progressFilesDone  = 0
            root.progressTotalFiles = 0
            root.progressFile       = ""
            root.progressSpeedStr   = ""
            root.progressEtaStr     = ""
            root.runStartMs         = Date.now()
            root.lastReportSummary  = ""
        }
        // A link card's Export to CSV: the path opens the file (BKP-F26)
        function onBackupCsvExported(filePath) {
            root.lastReportIsError  = false
            root.lastExportFilePath = filePath
            root.lastReportSummary  = qsTr("Exported to: %1").arg("<a href=\"file\">"
                + filePath.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;") + "</a>")
        }
        function onBackupNotification(message, isError) {
            root.lastReportIsError = isError
            root.lastReportSummary = message
            if (isError && root.runningMappingId !== -1)
                root.runningMappingId = -1
        }
    }

    // ─── Filter bar ───────────────────────────────────────────────────────────
    // A Flow, not a RowLayout: every control here has a fixed minimum width, so as a
    // RowLayout the bar set a floor for the whole page. The cards fill that width, and
    // the ScrollablePage clipped whatever ran past the window - which read as the right
    // hand side of every card being hidden. Wrapping keeps the page shrinkable, the
    // same reason the card's action buttons already use a Flow. Each cluster is a
    // RowLayout so it wraps as a unit rather than splitting mid-group.
    Flow {
        Layout.fillWidth:   true
        Layout.topMargin:   Kirigami.Units.largeSpacing
        Layout.leftMargin:  Kirigami.Units.largeSpacing
        Layout.rightMargin: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.largeSpacing

        RowLayout {
            width: Math.min(implicitWidth, parent.width)  // lets its combo box shrink (CBX-F2)
            spacing: Kirigami.Units.smallSpacing
            Controls.Label { text: qsTr("Type"); opacity: 0.7 }
            ComboBoxFitted {
                id: typeFilterCombo
                textRole:  "text"
                valueRole: "value"
                model: [
                    { value: "All",     text: qsTr("All")     },
                    { value: "Backup",  text: qsTr("Catalog Backup")  },   // BKP-F45
                    { value: "Archive", text: qsTr("Catalog Archive") },
                    { value: "ResultsCopy", text: qsTr("Results Backup") },   // BKP-F32
                    { value: "ResultsArchive", text: qsTr("Results Archive") }   // BKP-F46
                ]
                onActivated: {
                    root.mappingTypeFilter = currentValue
                    appManager1.setBackupSetting("MappingTypeFilter", currentValue)
                    root.refresh()
                }
            }
        }

        RowLayout {
            spacing: Kirigami.Units.smallSpacing
            Controls.Label { text: qsTr("Filter"); opacity: 0.7 }
            RowLayout {
                spacing: 2
                Repeater {
                    model: [
                        { value: "None",   label: qsTr("All")    },
                        { value: "Source", label: qsTr("Source") },
                        { value: "Target", label: qsTr("Target") }
                    ]
                    delegate: Controls.Button {
                        required property var modelData
                        text:      modelData.label
                        flat:      root.filterType !== modelData.value
                        checked:   root.filterType === modelData.value
                        checkable: true
                        onClicked: {
                            root.filterType = modelData.value
                            appManager1.setBackupSetting("FilterType", modelData.value)
                            root.refresh()
                        }
                    }
                }
            }
        }

        RowLayout {
            spacing: Kirigami.Units.smallSpacing
            Controls.Button {
                text:      qsTr("Run listed links")
                icon.name: "media-playback-start"
                enabled:   root.runningMappingId === -1
                           && !appManager1.catalogUpdateForBackupRunning
                           && !appManager1.backupPreviewRunning
                           && root.runnableListedIds().length > 0
                onClicked: runListedDialog.open()
            }

            Controls.CheckBox {
                text:    qsTr("Update catalogs")
                checked: appManager1.updateBeforeBackup
                onToggled: appManager1.updateBeforeBackup = checked
            }
        }
    }

    Kirigami.PromptDialog {
        id: runListedDialog
        title: qsTr("Run listed links")
        // Roles rather than source order, so Cancel follows the platform instead
        // of a position hard-coded for KDE (SpecValidationRules D1/D2). BKP-F19
        // is unchanged: Cancel still starts nothing, Continue still runs the list.
        footer: Controls.DialogButtonBox {
            background: null   // no grey strip, as in Kirigami's own dialogs
            Controls.Button {
                text: qsTr("Continue")
                icon.name: "media-playback-start"
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.AcceptRole
            }
            Controls.Button {
                text: qsTr("Cancel")
                icon.name: "dialog-cancel"
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.RejectRole
            }
            onAccepted: {
                appManager1.runListedBackups(root.runnableListedIds())
                runListedDialog.close()
            }
            onRejected: runListedDialog.close()
        }

        ColumnLayout {
            spacing: Kirigami.Units.smallSpacing
            property var summary: runListedDialog.visible ? root.listedRunSummary() : ({})

            Controls.Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("%1 link(s) will run, one after another.").arg(parent.summary.total || 0)
            }
            Controls.Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                visible: (parent.summary.archiveCount || 0) > 0
                text: qsTr("%1 archive link(s) - up to %2 moved out of the source.")
                        .arg(parent.summary.archiveCount || 0)
                        .arg(appManager1.formatDataSize(parent.summary.archiveBytes || 0))
            }
            Controls.Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                visible: (parent.summary.backupCount || 0) > 0
                text: qsTr("%1 backup link(s) - roughly %2 to copy.")
                        .arg(parent.summary.backupCount || 0)
                        .arg(appManager1.formatDataSize(parent.summary.backupBytes || 0))
            }
            Controls.Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                visible: (parent.summary.skipped || 0) > 0
                text: qsTr("%1 listed link(s) will be skipped: source or target not available.")
                        .arg(parent.summary.skipped || 0)
            }
        }
    }

    // ─── Coverage summary ─────────────────────────────────────────────────────
    Kirigami.InlineMessage {
        id: summaryBar
        Layout.fillWidth:    true
        Layout.topMargin:    Kirigami.Units.smallSpacing
        Layout.leftMargin:   Kirigami.Units.largeSpacing
        Layout.rightMargin:  Kirigami.Units.largeSpacing
        // Only with something to say: without a device name the text is empty
        visible:             root.totals.totalMappings !== undefined && !!root.totals.deviceName
        type:                Kirigami.MessageType.Information
        showCloseButton:     false
        text: {
            if (!root.totals.deviceName) return ""
            // Coverage % is a Backup concept (how much of the source is mirrored in the
            // target); it has no meaning for Archive (files are moved out of the source).
            var base = root.totals.deviceName
                + " - " + (root.totals.totalMappings || 0) + " " + qsTr("link(s)")
                + " · " + (root.totals.totalSourceSizeStr || "0") + " " + qsTr("source")
            if (root.isArchiveType(root.mappingTypeFilter))
                return base
            return base + " · " + (root.totals.coveragePct || "0") + "% " + qsTr("covered")
        }
    }

    // ─── Report summary (backup finished / profile generated / error) ─────────
    Kirigami.InlineMessage {
        Layout.fillWidth:    true
        Layout.topMargin:    Kirigami.Units.smallSpacing
        Layout.leftMargin:   Kirigami.Units.largeSpacing
        Layout.rightMargin:  Kirigami.Units.largeSpacing
        visible:             root.lastReportSummary !== ""
        type:                root.lastReportIsError ? Kirigami.MessageType.Error
                                                    : Kirigami.MessageType.Positive
        showCloseButton:     true
        text:                root.lastReportSummary
        onVisibleChanged:    if (!visible) { root.lastReportSummary = ""; root.lastReportIsError = false }
        onLinkActivated:     appManager1.openFile(root.lastExportFilePath)
        // Per-file report of the last run (BKP-F29)
        actions: [
            Kirigami.Action {
                text:        qsTr("Report")
                icon.name:   "document-preview"
                visible:     appManager1.backupReportAvailable
                onTriggered: root.requestReport()
            }
        ]
    }

    // ─── No mappings placeholder ──────────────────────────────────────────────
    Kirigami.PlaceholderMessage {
        Layout.fillWidth:  true
        Layout.fillHeight: true
        Layout.margins:    Kirigami.Units.largeSpacing * 2
        visible:           root.mappings.length === 0
        text:              qsTr("No backup links")
        explanation:       qsTr("Create a link to define a source and target for backup or archive operations.")
        icon.name:         "backup"
    }

    // ─── Mapping cards ────────────────────────────────────────────────────────
    //
    // Rectangle + anchored ColumnLayout instead of Kirigami.AbstractCard:
    // AbstractCard is a QQC2 ItemDelegate whose internal layout chain goes stale
    // after any page visibility cycle (layer push/pop, close/reopen).
    // Rectangle.implicitHeight is a direct binding to the inner ColumnLayout's
    // implicitHeight - no QQC2 internals, always correct by construction.
    Repeater {
        id: mappingRepeater
        model: root.mappings
        delegate: Rectangle {
            id: mappingCard
            required property var modelData
            required property int index

            // Current text size, already scaled by the text-size setting (TYP-F7).
            readonly property real cardFontSize: appManager1.textPointSize

            Layout.fillWidth:    true
            Layout.topMargin:    Kirigami.Units.smallSpacing
            Layout.leftMargin:   Kirigami.Units.largeSpacing
            Layout.rightMargin:  Kirigami.Units.largeSpacing
            Layout.bottomMargin: index === root.mappings.length - 1 ? Kirigami.Units.largeSpacing : 0

            // Height is a direct binding - never stale after visibility cycles
            implicitHeight: cardContent.implicitHeight + Kirigami.Units.largeSpacing * 2

            Kirigami.Theme.inherit:   false
            Kirigami.Theme.colorSet:  Kirigami.Theme.View

            color:        Kirigami.Theme.backgroundColor
            border.width: 1
            border.color: Kirigami.ColorUtils.linearInterpolation(
                              Kirigami.Theme.backgroundColor,
                              Kirigami.Theme.textColor,
                              Kirigami.Theme.frameContrast)
            radius:       Kirigami.Units.cornerRadius

            // Drop shadow matching Kirigami DefaultCardBackground
            Rectangle {
                anchors { left: parent.left; right: parent.right; top: parent.top }
                anchors.topMargin: Math.round(Kirigami.Units.smallSpacing / 4)
                radius: parent.radius
                height: parent.height
                color:  Qt.darker(Qt.rgba(Kirigami.Theme.backgroundColor.r,
                                          Kirigami.Theme.backgroundColor.g,
                                          Kirigami.Theme.backgroundColor.b, 0.6), 1.1)
                z: -1
            }

            property bool isRunning: root.runningMappingId === modelData.mappingId

            // Below this the detail rows stack their two halves instead of eliding both
            // to nothing. Scaled by cardScale because the slider grows the text but not
            // the card, so a size that fits at 1.0 does not fit at 1.5.
            readonly property bool narrow: width < Kirigami.Units.gridUnit * 28 * root.cardScale

            ColumnLayout {
                id: cardContent
                anchors {
                    top:   parent.top
                    left:  parent.left
                    right: parent.right
                    margins: Kirigami.Units.largeSpacing
                }
                spacing: Kirigami.Units.smallSpacing

                // ── Header: icon + name + type badge ──────────────────────────
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    Kirigami.Icon {
                        source: root.isArchiveType(modelData.mappingType) ? "archive-extract"
                              : modelData.mappingType === "ResultsCopy" ? "edit-copy" : "backup"
                        implicitWidth:  Kirigami.Units.iconSizes.small
                        implicitHeight: Kirigami.Units.iconSizes.small
                    }
                    Controls.Label {
                        text: modelData.mappingName
                        font.bold: true
                        font.pointSize: mappingCard.cardFontSize
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Controls.Label {
                        text:  modelData.mappingType === "Archive" ? qsTr("Catalog Archive")
                             : modelData.mappingType === "ResultsArchive" ? qsTr("Results Archive")
                             : modelData.mappingType === "ResultsCopy" ? qsTr("Results Backup") : qsTr("Catalog Backup")
                        color: root.isArchiveType(modelData.mappingType)
                               ? Kirigami.Theme.neutralTextColor
                               : Kirigami.Theme.positiveTextColor
                        font.pointSize: mappingCard.cardFontSize
                        padding: 3
                        background: Rectangle {
                            color:   parent.color
                            opacity: 0.15
                            radius:  3
                        }
                    }
                }

                Kirigami.Separator { Layout.fillWidth: true; opacity: 0.5 }

                // ── Source ────────────────────────────────────────────────────
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    Controls.Label {
                        text:    qsTr("Source")
                        opacity: 0.7
                        font.pointSize: mappingCard.cardFontSize
                        // A floor, not a fixed width: gridUnit * 4 is too narrow for a
                        // longer translation, or for any label at a large card scale.
                        Layout.preferredWidth: Kirigami.Units.gridUnit * 4
                        Layout.minimumWidth: implicitWidth
                        // Stays on the catalog-name line, not centred on the name and
                        // path lines below it.
                        Layout.alignment: Qt.AlignTop
                    }
                    Rectangle {
                        implicitWidth:  Kirigami.Units.iconSizes.small * 0.55
                        implicitHeight: implicitWidth
                        radius: width / 2
                        // Centred on the catalog-name line only.
                        Layout.alignment: Qt.AlignTop
                        Layout.topMargin: Math.max(0, (sourceNameLabel.height - height) / 2)
                        color: modelData.sourceActive ? Kirigami.Theme.positiveTextColor
                                                      : Kirigami.Theme.disabledTextColor
                    }
                    // Two halves that stack when the card is narrow. Both are flexible
                    // with a zero minimum: a trailing label that only sets `elide` is
                    // not shrinkable in a RowLayout, so the row used to overflow the
                    // card and the right-hand text was clipped away rather than elided.
                    GridLayout {
                        Layout.fillWidth: true
                        columns:   mappingCard.narrow ? 1 : 2
                        rowSpacing:    0
                        columnSpacing: Kirigami.Units.smallSpacing

                        Controls.Label {
                            id:    sourceNameLabel
                            text:  modelData.sourceName
                            font.pointSize: mappingCard.cardFontSize
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Layout.preferredWidth: implicitWidth
                        }
                        Controls.Label {
                            text:    modelData.sourceSizeStr + " · " + modelData.sourceFileCount + " " + qsTr("files")
                            opacity: 0.7
                            font.pointSize: mappingCard.cardFontSize
                            elide:   Text.ElideRight
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Layout.preferredWidth: implicitWidth
                            horizontalAlignment: mappingCard.narrow ? Text.AlignLeft : Text.AlignRight
                        }
                        // BKP-F31: the device path, under the name column. Data, not
                        // translated text. Preferred width 0 so a long path elides and
                        // never widens the card.
                        Controls.Label {
                            visible: modelData.sourcePath !== ""
                                     // Results links: the source is the placeholder EXPORT.
                                     && modelData.mappingType !== "ResultsCopy"
                                     && modelData.mappingType !== "ResultsArchive"
                            text:    modelData.sourcePath
                            opacity: 0.7
                            font.pointSize: mappingCard.cardFontSize
                            elide:   Text.ElideMiddle
                            Layout.columnSpan: mappingCard.narrow ? 1 : 2
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Layout.preferredWidth: 0
                        }
                    }
                }

                // ── Target ────────────────────────────────────────────────────
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    Controls.Label {
                        text:    qsTr("Target")
                        opacity: 0.7
                        font.pointSize: mappingCard.cardFontSize
                        // A floor, not a fixed width: gridUnit * 4 is too narrow for a
                        // longer translation, or for any label at a large card scale.
                        Layout.preferredWidth: Kirigami.Units.gridUnit * 4
                        Layout.minimumWidth: implicitWidth
                        // Stays on the catalog-name line, not centred on the name and
                        // path lines below it.
                        Layout.alignment: Qt.AlignTop
                    }
                    Rectangle {
                        implicitWidth:  Kirigami.Units.iconSizes.small * 0.55
                        implicitHeight: implicitWidth
                        radius: width / 2
                        // Centred on the catalog-name line only.
                        Layout.alignment: Qt.AlignTop
                        Layout.topMargin: Math.max(0, (targetNameLabel.height - height) / 2)
                        color: modelData.targetActive ? Kirigami.Theme.positiveTextColor
                                                      : Kirigami.Theme.disabledTextColor
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        columns:   mappingCard.narrow ? 1 : 2
                        rowSpacing:    0
                        columnSpacing: Kirigami.Units.smallSpacing

                        Controls.Label {
                            id:    targetNameLabel
                            text:  modelData.targetName
                            font.pointSize: mappingCard.cardFontSize
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Layout.preferredWidth: implicitWidth
                        }
                        Controls.Label {
                            text:    modelData.targetSizeStr + " · " + modelData.targetFileCount + " " + qsTr("files")
                            opacity: 0.7
                            font.pointSize: mappingCard.cardFontSize
                            elide:   Text.ElideRight
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Layout.preferredWidth: implicitWidth
                            horizontalAlignment: mappingCard.narrow ? Text.AlignLeft : Text.AlignRight
                        }
                        // BKP-F31: the device path, under the name column. Data, not
                        // translated text. Preferred width 0 so a long path elides and
                        // never widens the card.
                        Controls.Label {
                            visible: modelData.targetPath !== ""
                            text:    modelData.targetPath
                            opacity: 0.7
                            font.pointSize: mappingCard.cardFontSize
                            elide:   Text.ElideMiddle
                            Layout.columnSpan: mappingCard.narrow ? 1 : 2
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Layout.preferredWidth: 0
                        }
                    }
                }

                // ── Diff (Backup) / To move (Archive) ─────────────────────────
                // Archive moves files out of the source, so a size/coverage "diff"
                // against the target is meaningless — show the quantity to move instead.
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    Controls.Label {
                        text:    root.isArchiveType(modelData.mappingType) ? qsTr("To move") : qsTr("Diff")
                        opacity: 0.7
                        font.pointSize: mappingCard.cardFontSize
                        // A floor, not a fixed width: gridUnit * 4 is too narrow for a
                        // longer translation, or for any label at a large card scale.
                        Layout.preferredWidth: Kirigami.Units.gridUnit * 4
                        Layout.minimumWidth: implicitWidth
                    }
                    // Same two-half treatment as the Source and Target rows: the
                    // trailing label was not shrinkable, so it was clipped off the
                    // card instead of eliding.
                    GridLayout {
                        Layout.fillWidth: true
                        columns:   mappingCard.narrow ? 1 : 2
                        rowSpacing:    0
                        columnSpacing: Kirigami.Units.smallSpacing

                        Controls.Label {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Layout.preferredWidth: implicitWidth
                            elide: Text.ElideRight
                            font.pointSize: mappingCard.cardFontSize
                            text: {
                                if (root.isArchiveType(modelData.mappingType)) {
                                    if (modelData.sourceFileCount === 0)
                                        return qsTr("Nothing to move")
                                    return modelData.sourceFileCount + " " + qsTr("files")
                                }
                                var sizeSign  = modelData.sizeDiff       > 0 ? "+" : (modelData.sizeDiff       < 0 ? "−" : "")
                                var filesSign = modelData.fileCountDiff   > 0 ? "+" : (modelData.fileCountDiff   < 0 ? "−" : "")
                                if (modelData.sizeDiff === 0 && modelData.fileCountDiff === 0)
                                    return qsTr("Up to date")
                                return sizeSign + modelData.sizeDiffStr
                                    + " · " + filesSign + Math.abs(modelData.fileCountDiff) + " " + qsTr("files")
                                    + (modelData.sourceDateUpdated ? " · " + modelData.sourceDateUpdated : "")
                            }
                            // Archive: highlight when there are files to move (source not empty).
                            // Backup: highlight when the source is larger than the target.
                            color: (root.isArchiveType(modelData.mappingType)
                                        ? modelData.sourceFileCount > 0
                                        : modelData.sizeDiff > 0)
                                   ? Kirigami.Theme.neutralTextColor
                                   : Kirigami.Theme.textColor
                        }
                        // Last run info, right-aligned under the file counts (saves a line).
                        // "Last archive" for Archive links, "Last backup" otherwise.
                        Controls.Label {
                            elide:   Text.ElideRight
                            opacity: 0.7
                            font.pointSize: mappingCard.cardFontSize
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Layout.preferredWidth: implicitWidth
                            horizontalAlignment: mappingCard.narrow ? Text.AlignLeft : Text.AlignRight
                            text: (root.isArchiveType(modelData.mappingType) ? qsTr("Last archive")
                                                                       : qsTr("Last backup"))
                                  + ": "
                                  + (modelData.lastBackupDate
                                     ? modelData.lastBackupDate + " · " + modelData.lastBackupSizeStr
                                     : qsTr("never"))
                        }
                    }
                }

                // ── Progress (only while running) ─────────────────────────────
                Loader {
                    id: progressLoader
                    Layout.fillWidth: true
                    active:  mappingCard.isRunning
                    visible: mappingCard.isRunning

                    sourceComponent: ColumnLayout {
                        width: progressLoader.width
                        spacing: Kirigami.Units.smallSpacing

                        Controls.ProgressBar {
                            Layout.fillWidth: true
                            from: 0; to: 1
                            value: root.progressFraction
                        }
                        Controls.Label {
                            Layout.fillWidth: true
                            text: Math.round(root.progressFraction * 100) + "% · "
                                + root.progressFilesDone + "/" + root.progressTotalFiles
                                + (root.progressSpeedStr ? " · " + root.progressSpeedStr : "")
                                + (root.progressEtaStr   ? " · " + qsTr("ETA %1").arg(root.progressEtaStr) : "")
                                + (root.progressFile ? " · " + root.progressFile : "")
                            elide: Text.ElideRight
                            font.pointSize: mappingCard.cardFontSize
                            opacity: 0.8
                        }
                    }
                }

                // ── Action buttons - Flow wraps on narrow windows ──────────────
                Flow {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    Controls.Button {
                        visible:   !mappingCard.isRunning
                        text:      root.isArchiveType(modelData.mappingType) ? qsTr("Run Archive") : qsTr("Run Backup")
                        icon.name: "media-playback-start"
                        enabled:   modelData.sourceActive && modelData.targetActive
                                   && root.runningMappingId === -1
                                   && !appManager1.catalogUpdateForBackupRunning
                                   && !appManager1.backupPreviewRunning
                        onClicked: {
                            // State is set by onRunningBackupMappingIdChanged, which
                            // covers both this click and the sequencer (BKP-C10).
                            appManager1.runBackup(modelData.mappingId)
                        }
                    }
                    Controls.Button {
                        visible:   mappingCard.isRunning && !root.isPaused
                        text:      qsTr("Pause")
                        icon.name: "media-playback-pause"
                        onClicked: { root.isPaused = true; appManager1.pauseBackup() }
                    }
                    Controls.Button {
                        visible:   mappingCard.isRunning && root.isPaused
                        text:      qsTr("Resume")
                        icon.name: "media-playback-start"
                        onClicked: { root.isPaused = false; appManager1.resumeBackup() }
                    }
                    Controls.Button {
                        visible:   mappingCard.isRunning
                        text:      qsTr("Cancel")
                        icon.name: "process-stop"
                        onClicked: appManager1.stopBackup()
                    }
                    Controls.Button {
                        visible:   !mappingCard.isRunning
                        text:      root.isArchiveType(modelData.mappingType) ? qsTr("Preview Archive") : qsTr("Preview Backup")
                        icon.name: "view-preview"
                        enabled:   root.runningMappingId === -1
                                   && !appManager1.catalogUpdateForBackupRunning
                                   && !appManager1.backupPreviewRunning
                        onClicked: root.requestPreviewMapping(modelData.mappingId)
                    }
                    Controls.Button {
                        visible:   !mappingCard.isRunning
                        icon.name: "overflow-menu"
                        display:   Controls.AbstractButton.IconOnly
                        Controls.ToolTip.text:    qsTr("More actions")
                        Controls.ToolTip.visible: hovered
                        onClicked: moreMenu.open()

                        Controls.Menu {
                            id: moreMenu
                            // A Results Copy only offers Delete for now (BKP-F32, BKP-F41)
                            readonly property bool resultsCopy: modelData.mappingType === "ResultsCopy"
                                                         || modelData.mappingType === "ResultsArchive"
                            Controls.MenuItem {
                                text: qsTr("Edit")
                                enabled: !moreMenu.resultsCopy
                                icon.name: "document-edit"
                                onTriggered: root.requestEditMapping(modelData)
                            }
                            Controls.MenuItem {
                                text: qsTr("Duplicate")
                                enabled: !moreMenu.resultsCopy
                                icon.name: "edit-copy"
                                onTriggered: {
                                    // SpecBackup.md BKP-F22: creates the copy and
                                    // nothing else — no run, no preview, no change
                                    // to the original.
                                    var err = appManager1.duplicateBackupMapping(modelData.mappingId)
                                    if (err)
                                        root.lastReportSummary = err
                                    else
                                        root.refresh()
                                }
                            }
                            Controls.MenuItem {
                                text: qsTr("Replicate folders")
                                enabled: !moreMenu.resultsCopy
                                icon.name: "folder-sync"
                                onTriggered: {
                                    var r = appManager1.replicateDirectories(modelData.mappingId)
                                    root.lastReportSummary = r.error || (qsTr("Replicate") + " - "
                                        + qsTr("Created: %1").arg(r.created || 0)
                                        + " · " + qsTr("Already existing: %1").arg(r.skipped || 0)
                                        + (r.errors > 0 ? " · " + qsTr("Errors: %1").arg(r.errors) : ""))
                                }
                            }
                            Controls.MenuItem {
                                text: qsTr("Invert (swap source and target)")
                                enabled: !moreMenu.resultsCopy
                                icon.name: "object-flip-horizontal"
                                onTriggered: {
                                    if (appManager1.invertBackupMapping(modelData.mappingId))
                                        root.refresh()
                                }
                            }
                            Controls.MenuItem {
                                text: qsTr("Export to CSV")
                                enabled: !moreMenu.resultsCopy
                                icon.name: "document-export"
                                // This link's preview, computed then exported (BKP-F26)
                                onTriggered: appManager1.exportBackupLinkToCsv(modelData.mappingId)
                            }
                            Controls.MenuSeparator {}
                            Controls.MenuItem {
                                text: qsTr("Delete")
                                icon.name: "edit-delete"
                                onTriggered: deleteDialog.open()
                            }
                        }

                        Kirigami.PromptDialog {
                            id: deleteDialog
                            title: qsTr("Delete link")
                            subtitle: qsTr("Delete link \"%1\"? This cannot be undone.").arg(modelData.mappingName)
                            standardButtons: Kirigami.Dialog.Yes | Kirigami.Dialog.No
                            onAccepted: {
                                if (appManager1.deleteBackupMapping(modelData.mappingId))
                                    root.refresh()
                            }
                        }
                    }
                }
            }
        }
    }

    // Bottom spacer
    Item { implicitHeight: Kirigami.Units.largeSpacing }
}
