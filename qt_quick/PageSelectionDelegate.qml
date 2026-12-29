import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import Qt.labs.platform

Kirigami.AbstractCard {
    id: card

    // Guarded: a card being released by its list briefly has no parent.
    anchors.left: parent ? parent.left : undefined
    anchors.leftMargin: model.level * Kirigami.Units.gridUnit
    anchors.right: parent ? parent.right : undefined

    // Tightened to fit more devices on screen. The vertical padding is what
    // stacks up over a long list, so it is trimmed hardest; the horizontal
    // padding is left alone, because narrowing the text against the card edge
    // would look cramped without buying any rows.
    topPadding:    Kirigami.Units.mediumSpacing
    bottomPadding: Kirigami.Units.mediumSpacing
    leftPadding:   Kirigami.Units.largeSpacing
    rightPadding:  Kirigami.Units.largeSpacing

    property bool isSelected: appManager1.selectedDeviceId === model.deviceId

    // The same two-state rule the Devices cards follow, on the same setting
    // shared with K2 (THM-F7 / SEL-F7). One preference drives both pages: a
    // third size here would defeat that and put the two cards out of step
    // (DVP-C20).
    readonly property real deviceIconSize: appManager1.biggerIconSize
                                           ? Kirigami.Units.iconSizes.medium
                                           : Kirigami.Units.iconSizes.smallMedium

    TapHandler {
        onTapped: {
            appManager1.selectDeviceById(model.deviceId)
            // With Explore open, a catalog card opens there too, and so does
            // the only catalog of a storage; the storage stays selected (EXP-F27)
            if (model.type === "Catalog")
                root.followSelectionInExplore(model.deviceId)
            else if (model.singleCatalogId > 0)
                root.followSelectionInExplore(model.singleCatalogId)
        }
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: contextMenu.popup()
    }

    TapHandler {
        onLongPressed: contextMenu.popup()
    }

    Controls.Menu {
        id: contextMenu
        // Read on opening only: it depends on the other devices (DAR-F16, DAR-F32)
        property bool canToggleArchived: false
        onAboutToShow: canToggleArchived = appManager1.canToggleArchived(model.deviceId)

        Controls.MenuItem {
            text: model.name
            enabled: false
            font.bold: true
        }
        Controls.MenuSeparator {}

        // Quick jump to the Search page without opening the drawer. Always
        // shown (SEL-F3): when Search is already open, showPage() just moves to
        // it and keeps Results.
        Controls.MenuItem {
            text:      qsTr("Search")
            icon.name: "edit-find"
            // Select first, so the highlighted card and the action agree
            // (SpecSelection.md SEL-F3). Update, Open folder and Edit below
            // deliberately do NOT select (SEL-F4).
            onTriggered: {
                appManager1.selectDeviceById(model.deviceId)
                appManager1.setLastPage("Search")
                root.showPage(pageSearch)
            }
        }

        Controls.MenuItem {
            text:      qsTr("Update")
            icon.name: "media-playlist-repeat"
            // Match K2 (mainwindow_tab_filters.cpp): Update is available for Storage and
            // Virtual devices unconditionally, and for Catalogs only when active. The C++
            // updateDevice() → updateDeviceHierarchy() path already cascades sub-catalogs.
            visible:   !model.isArchived
                       && (model.type === "Storage" || model.type === "Virtual"
                           || (model.type === "Catalog" && model.isActive))
            height:    visible ? implicitHeight : 0
            // Always enabled: while an operation runs the request is queued
            // rather than dropped (SpecOperationQueue.md).
            onTriggered: appManager1.updateDevice(model.deviceId)
        }

        Controls.MenuItem {
            text: qsTr("Explore")
            icon.name: "view-list-tree"
            visible: model.type === "Catalog"
            height: visible ? implicitHeight : 0
            // Selects first, as Search does (SEL-F3).
            onTriggered: {
                appManager1.selectDeviceById(model.deviceId)
                appManager1.setLastPage("Explore")
                exploreFolders.openByDeviceId(model.deviceId)
                root.showPage(pageExplore)
            }
        }

        Controls.MenuItem {
            text: qsTr("Open folder")
            icon.name: "document-open"
            onTriggered: appManager1.openDeviceFolder(model.deviceId)
        }

        Controls.MenuItem {
            text: qsTr("Edit")
            icon.name: "document-edit"
            visible: !model.isArchived   // read-only (DAR-F18)
            height: visible ? implicitHeight : 0
            onTriggered: {
                pageDeviceEdit.fromDevicesPage = false
                pageDeviceEdit_form.deviceId = model.deviceId
                pageDeviceEdit_form.loadDevice()
                root.showPage(pageDeviceEdit)
            }
        }

        // Archive or Restore (DAR-F24). Not for a Virtual device until DAR-F17.
        Controls.MenuItem {
            text: model.isArchived ? qsTr("Restore") : qsTr("Archive")
            icon.name: model.isArchived ? "archive-extract" : "document-preview-archive"
            visible: model.type === "Catalog" || model.type === "Storage"
            height: visible ? implicitHeight : 0
            enabled: applicationWindow().archiveAllowed && contextMenu.canToggleArchived
            onTriggered: applicationWindow().setArchived(model.deviceId, model.name, model.type, !model.isArchived)
        }
    }

    contentItem: Item {
        implicitWidth: deviceDelegateLayout.implicitWidth
        implicitHeight: deviceDelegateLayout.implicitHeight

        GridLayout {
            id: deviceDelegateLayout
            opacity: model.isArchived ? 0.5 : 1.0   // DAR-F4
            anchors {
                left: parent.left
                top: parent.top
                right: parent.right
            }
            rowSpacing: Kirigami.Units.smallSpacing
            columnSpacing: Kirigami.Units.smallSpacing
            columns: root.wideScreen ? 4 : 3

            ColumnLayout {
                Layout.fillWidth: true

                // Icon and name come from the shared component, so this card and
                // the selected-device reminder above the list cannot drift apart
                // (SpecSelection.md SEL-C1).
                DeviceIdentity {
                    id: deviceIdentity
                    Layout.fillWidth: true
                    deviceType:     model.type
                    deviceName:     model.name
                    deviceIsActive: model.isActive
                    iconSize:       card.deviceIconSize
                    // The selected card is filled with the highlight colour, so
                    // the name needs the colour meant to sit on it.
                    nameColor:      card.isSelected ? Kirigami.Theme.highlightedTextColor
                                                    : Kirigami.Theme.textColor
                }
                Kirigami.Separator {
                    Layout.fillWidth: true
                    visible: appManager1.showDeviceInfo && model.description.length > 0
                }

                Controls.Label {
                    Layout.fillWidth: true
                    // Lined up with the device name above, not with its icon:
                    // the icon's width plus the gap after it.
                    // Follows the themed icon size, not a fixed one: with a
                    // hard-coded size the description stops lining up with the
                    // name as soon as the icons grow (SEL-C8).
                    Layout.leftMargin: card.deviceIconSize
                                       + Kirigami.Units.smallSpacing
                    wrapMode: Text.WordWrap
                    text: model.description
                    visible: appManager1.showDeviceInfo && model.description.length > 0
                    font.pointSize: appManager1.textPointSize * 0.80
                    color: card.isSelected ? Kirigami.Theme.highlightedTextColor
                                           : Kirigami.Theme.textColor
                }
            }

            // The storage picture, as on the Devices cards, when the option of
            // Settings > Behavior is on (#836). Part of the device
            // info, so hidden with it by the panel's "Show device info" box.
            Image {
                id: storagePicture
                readonly property real thumbSize: Kirigami.Units.iconSizes.huge
                // Naming the images folder makes this follow a change of it.
                readonly property string file: appManager1.selectionShowPictures
                                               && appManager1.showDeviceInfo
                                               && model.type === "Storage"
                                               && appManager1.imageFolderPath.length > 0
                                               ? appManager1.storagePictureFile(model.externalId) : ""
                visible: file.length > 0 && status !== Image.Error
                Layout.preferredWidth:  thumbSize
                // Takes the height the text gives the card and never adds to it.
                Layout.preferredHeight: 0
                Layout.fillHeight: true
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                autoTransform: true   // shown as taken: applies the photo's rotation (DVP-F37)
                sourceSize.width:  thumbSize * 2
                sourceSize.height: thumbSize * 2
                source: file.length > 0 ? appManager1.pathToFileUrl(file) : ""

                // A MouseArea, not a TapHandler: it keeps the click to itself,
                // so opening the picture does not also select the card.
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: Qt.openUrlExternally(storagePicture.source)
                    onPressAndHold: contextMenu.popup()
                }
            }

            // One button, always in the layout, rather than two that come and
            // go. A Catalog can never hold children, so its slot was simply
            // absent and its card came out shorter than a Storage or Virtual
            // one; reserving the space — as the Explore folder tree does —
            // makes every card the same height. No tooltip: the hidden button
            // still reports hover, so it showed on Catalogs too.
            Controls.ToolButton {
                Layout.columnSpan: 1
                icon.name: model.isCollapsed ? "go-down" : "go-up"
                icon.width:  Kirigami.Units.iconSizes.small
                icon.height: Kirigami.Units.iconSizes.small
                implicitWidth:  root.selectionButton
                implicitHeight: root.selectionButton
                padding: 0
                opacity: model.hasChildren ? 1.0 : 0.0
                enabled: model.hasChildren
                onClicked: {
                    if (model.isCollapsed)
                        appManager1.expandDevice(model.deviceId)
                    else
                        appManager1.collapseDevice(model.deviceId)
                }
            }
        }
        // The device icon opens the picture. Its option is commented out in
        // PageSettings.qml, so this stays off (#836). The file is looked up only on hover or
        // press, so the list costs nothing more to draw. Without a picture the
        // press is left to the card, which selects the device as usual.
        MouseArea {
            width:  card.deviceIconSize
            height: deviceIdentity.height
            enabled: appManager1.selectionIconOpensPicture && model.type === "Storage"
            hoverEnabled: true
            property string file: ""
            function lookUp() { file = appManager1.storagePictureFile(model.externalId) }
            cursorShape: file.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
            onEntered: lookUp()
            onPressed: (mouse) => {
                lookUp()
                mouse.accepted = file.length > 0
            }
            onClicked: Qt.openUrlExternally(appManager1.pathToFileUrl(file))
            onPressAndHold: contextMenu.popup()
        }
        Rectangle {
            anchors.fill: parent
            // The frame has to reach the card's own edges, and the card is not
            // padded evenly — tight top and bottom, wider left and right. Each
            // side therefore cancels the padding on that side; a single uniform
            // margin left the frame short on the left and right.
            anchors.topMargin:    -card.topPadding
            anchors.bottomMargin: -card.bottomPadding
            anchors.leftMargin:   -card.leftPadding
            anchors.rightMargin:  -card.rightPadding
            // Filled with the border's own blue rather than a 12% wash: at that
            // strength it was indistinguishable from the tinted page behind it.
            color: applicationWindow().selectionHighlightColor
            border.color: applicationWindow().selectionHighlightColor
            border.width: 2
            radius: Kirigami.Units.cornerRadius
            visible: card.isSelected
            // Behind the content, not over it. As an overlay at z: 999 a solid
            // fill would simply hide the card; only the old 12% alpha let the
            // name show through.
            z: -1
        }
    }
}
