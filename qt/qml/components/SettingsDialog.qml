import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: root
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    padding: 0

    readonly property bool isCompact: parent ? parent.width < 600 : true
    readonly property real safeWidth: parent ? Math.max(240, parent.width - themeManager.safeLeftInset - themeManager.safeRightInset) : 340
    readonly property real safeHeight: parent ? Math.max(240, parent.height - themeManager.safeTopInset - themeManager.safeBottomInset) : 520
    width: Math.max(220, Math.min(safeWidth - (isCompact ? 16 : 48), 440))
    height: Math.max(220, Math.min(safeHeight - (isCompact ? 24 : 56), 580))
    x: parent ? Math.round(themeManager.safeLeftInset + (safeWidth - width) / 2) : 0
    readonly property real restY: parent
        ? (isCompact
           ? Math.max(themeManager.safeTopInset + 12, parent.height - themeManager.safeBottomInset - height - 12)
           : Math.max(themeManager.safeTopInset + 12, Math.round(themeManager.safeTopInset + (safeHeight - height) / 2)))
        : 0
    readonly property real offscreenY: parent ? parent.height + 24 : 600
    y: restY

    onRestYChanged: {
        if (opened) {
            y = restY
        }
    }

    onAboutToShow: {
        snapBackAnim.stop()
        y = restY
    }

    NumberAnimation {
        id: snapBackAnim
        target: root
        property: "y"
        to: root.restY
        duration: 200
        easing.type: Easing.OutCubic
    }

    enter: Transition {
        ParallelAnimation {
            NumberAnimation {
                property: "y"
                from: root.offscreenY
                to: root.restY
                duration: 280
                easing.type: Easing.OutCubic
            }
            NumberAnimation {
                property: "opacity"
                from: 0.0
                to: 1.0
                duration: 200
                easing.type: Easing.OutQuad
            }
        }
    }

    exit: Transition {
        ParallelAnimation {
            NumberAnimation {
                property: "y"
                to: root.offscreenY
                duration: 220
                easing.type: Easing.InCubic
            }
            NumberAnimation {
                property: "opacity"
                to: 0.0
                duration: 180
                easing.type: Easing.InQuad
            }
        }
    }

    // 0 = Appearance, 1 = About
    property int activeTab: 0
    // "" | "protocol" | "about" | "license"
    property string aboutDetail: ""

    readonly property var modeOptions: [
        { id: "system", label: qsTr("System") },
        { id: "light",  label: qsTr("Light") },
        { id: "dark",   label: qsTr("Dark") }
    ]

    readonly property var accentOptions: [
        { id: "system", label: qsTr("System Accent"), swatch: "" },
        { id: "cobalt", label: qsTr("Cobalt Blue"),   swatch: "#2563EB" },
        { id: "teal",   label: qsTr("Deep Teal"),     swatch: "#0F766E" },
        { id: "sage",   label: qsTr("Pine Sage"),     swatch: "#15803D" },
        { id: "indigo", label: qsTr("Slate Indigo"),  swatch: "#4F46E5" }
    ]

    readonly property var aboutItems: [
        {
            id: "protocol",
            title: qsTr("Protocol Information"),
            subtitle: qsTr("BLE GATT 0xFEEA framing, V1/V2 command packets, and standard health services.")
        },
        {
            id: "about",
            title: qsTr("About FitLink"),
            subtitle: qsTr("Cross-platform BLE smartwatch companion for Web, Debian/Droidian, and Android.")
        },
        {
            id: "license",
            title: qsTr("License"),
            subtitle: qsTr("GNU General Public License v3.0 (GPLv3)")
        }
    ]

    onClosed: {
        aboutDetail = ""
        bodyFlick.contentY = 0
    }

    Overlay.modal: Rectangle {
        color: "#73000000"
    }

    background: Rectangle {
        radius: 24
        color: themeManager.surfaceColor
        border.color: themeManager.borderColor
        border.width: 1
    }

    contentItem: ColumnLayout {
        spacing: 0

        // Swipe-down drag area covering grab handle + header
        Item {
            Layout.fillWidth: true
            implicitHeight: headerCol.implicitHeight

            MouseArea {
                anchors.fill: parent
                property real startGlobalY: 0
                property bool dragging: false
                onPressed: (mouse) => {
                    if (!root.parent) return
                    snapBackAnim.stop()
                    startGlobalY = mapToItem(root.parent, 0, mouse.y).y
                    dragging = true
                }
                onPositionChanged: (mouse) => {
                    if (!dragging || !root.parent) return
                    var curY = mapToItem(root.parent, 0, mouse.y).y
                    root.y = root.restY + Math.max(0, curY - startGlobalY)
                }
                onReleased: {
                    if (!dragging) return
                    dragging = false
                    if (root.y - root.restY > 85) {
                        root.close()
                    } else {
                        snapBackAnim.restart()
                    }
                }
                onCanceled: {
                    dragging = false
                    snapBackAnim.restart()
                }
            }

            ColumnLayout {
                id: headerCol
                anchors.left: parent.left
                anchors.right: parent.right
                spacing: 0

                // Mobile grab handle
                Item {
                    visible: root.isCompact
                    Layout.fillWidth: true
                    Layout.preferredHeight: 16
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.bottom: parent.bottom
                        width: 40
                        height: 4
                        radius: 2
                        color: themeManager.borderStrongColor
                    }
                }

                // Header
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 22
                    Layout.rightMargin: 18
                    Layout.topMargin: root.isCompact ? 10 : 20
                    Layout.bottomMargin: 14
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 2

                        Label {
                            text: qsTr("FitLink Settings")
                            font.pixelSize: 20
                            font.weight: Font.Bold
                            color: themeManager.textPrimaryColor
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Label {
                            text: qsTr("Customize appearance, protocol overview, and license")
                            font.pixelSize: 12
                            color: themeManager.textMutedColor
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }

                    AbstractButton {
                        id: closeBtn
                        padding: 0
                        hoverEnabled: true
                        implicitWidth: 34
                        implicitHeight: 34
                        Layout.alignment: Qt.AlignTop
                        onClicked: root.close()
                        background: Rectangle {
                            radius: 17
                            color: closeBtn.pressed
                                   ? themeManager.surfaceMutedColor
                                   : (closeBtn.hovered ? themeManager.surfaceSubtleColor : "transparent")
                        }
                        contentItem: Item {
                            FitIcon {
                                anchors.centerIn: parent
                                name: "close"
                                size: 18
                                color: themeManager.textMutedColor
                            }
                        }
                    }
                }
            }
        }

        // 2-Tab Segmented Pill Switcher: Appearance | About
        Item {
            Layout.fillWidth: true
            Layout.leftMargin: 22
            Layout.rightMargin: 22
            Layout.bottomMargin: 16
            implicitHeight: 44

            Rectangle {
                anchors.fill: parent
                radius: 22
                color: themeManager.surfaceSubtleColor
                border.color: themeManager.borderStrongColor
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 4
                    spacing: 4

                    Repeater {
                        model: [qsTr("Appearance"), qsTr("About")]
                        delegate: AbstractButton {
                            id: segTabBtn
                            required property int index
                            required property string modelData
                            readonly property bool isSelected: root.activeTab === index

                            padding: 0
                            hoverEnabled: true
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            onClicked: {
                                root.activeTab = index
                                root.aboutDetail = ""
                                bodyFlick.contentY = 0
                            }

                            background: Rectangle {
                                radius: 18
                                color: segTabBtn.isSelected
                                       ? themeManager.accentTonalColor
                                       : (segTabBtn.hovered ? themeManager.surfaceMutedColor : "transparent")
                                border.width: segTabBtn.isSelected ? 1 : 0
                                border.color: themeManager.accentBorderColor
                            }

                            contentItem: Label {
                                text: segTabBtn.modelData
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                color: segTabBtn.isSelected ? themeManager.accentColor : themeManager.textSecondaryColor
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }
                }
            }
        }

        // Scrollable Body (strict top-down widths and bottom-up heights to prevent Qt 6 polish loops)
        Flickable {
            id: bodyFlick
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            contentWidth: width
            contentHeight: bodyCol.height + 24

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
            }

            Column {
                id: bodyCol
                x: 22
                width: Math.max(0, bodyFlick.width - 44)
                spacing: 16

                // TAB 0: Appearance
                Column {
                    visible: root.activeTab === 0
                    width: parent.width
                    spacing: 18

                    // 1. Independent Theme Mode (System / Light / Dark)
                    Column {
                        width: parent.width
                        spacing: 8

                        Label {
                            width: parent.width
                            text: qsTr("Theme")
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            color: themeManager.textPrimaryColor
                        }

                        Rectangle {
                            width: parent.width
                            height: 44
                            radius: 14
                            color: themeManager.surfaceSubtleColor
                            border.color: themeManager.borderColor
                            border.width: 1

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 4
                                spacing: 4

                                Repeater {
                                    model: root.modeOptions
                                    delegate: AbstractButton {
                                        id: modeBtn
                                        required property var modelData
                                        readonly property bool isSelected: themeManager.themeMode === modelData.id

                                        padding: 0
                                        hoverEnabled: true
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        onClicked: themeManager.themeMode = modelData.id

                                        background: Rectangle {
                                            radius: 10
                                            color: modeBtn.isSelected
                                                   ? themeManager.accentTonalColor
                                                   : (modeBtn.hovered ? themeManager.surfaceMutedColor : "transparent")
                                            border.width: modeBtn.isSelected ? 1 : 0
                                            border.color: themeManager.accentBorderColor
                                        }

                                        contentItem: Label {
                                            text: modeBtn.modelData.label
                                            font.pixelSize: 13
                                            font.weight: modeBtn.isSelected ? Font.DemiBold : Font.Medium
                                            color: modeBtn.isSelected ? themeManager.accentColor : themeManager.textSecondaryColor
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // 2. Independent Accent Color (System + 4 Built-in Palettes)
                    Column {
                        width: parent.width
                        spacing: 10

                        Label {
                            width: parent.width
                            text: qsTr("Accent Color")
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            color: themeManager.textPrimaryColor
                        }

                        // System Accent full-width chip
                        Rectangle {
                            id: sysAccentChip
                            readonly property bool isSelected: themeManager.accentId === "system"
                            width: parent.width
                            height: 46
                            radius: 14
                            color: sysAccentChip.isSelected
                                   ? themeManager.accentTonalColor
                                   : (sysAccentMouse.pressed || sysAccentMouse.containsMouse
                                      ? themeManager.surfaceMutedColor
                                      : themeManager.surfaceSubtleColor)
                            border.color: sysAccentChip.isSelected
                                          ? themeManager.accentBorderColor
                                          : themeManager.borderColor
                            border.width: 1

                            MouseArea {
                                id: sysAccentMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: themeManager.accentId = "system"
                            }

                            RowLayout {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                spacing: 9

                                Rectangle {
                                    width: 16
                                    height: 16
                                    radius: 8
                                    color: themeManager.accentColor
                                    border.width: 1
                                    border.color: themeManager.borderStrongColor
                                }

                                Label {
                                    text: qsTr("System Accent (OS / Material You)")
                                    font.pixelSize: 13
                                    font.weight: sysAccentChip.isSelected ? Font.DemiBold : Font.Medium
                                    color: sysAccentChip.isSelected
                                           ? themeManager.textPrimaryColor
                                           : themeManager.textSecondaryColor
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }
                        }

                        // 2x2 Built-in Palettes Grid
                        Grid {
                            id: paletteGrid
                            width: parent.width
                            columns: 2
                            columnSpacing: 10
                            rowSpacing: 10

                            Repeater {
                                model: root.accentOptions.slice(1)
                                delegate: Rectangle {
                                    id: swatchChip
                                    required property var modelData
                                    readonly property bool isSelected: themeManager.accentId === modelData.id

                                    width: Math.max(0, Math.floor((paletteGrid.width - paletteGrid.columnSpacing) / 2))
                                    height: 46
                                    radius: 14
                                    color: swatchChip.isSelected
                                           ? themeManager.accentTonalColor
                                           : (swatchMouse.pressed || swatchMouse.containsMouse
                                              ? themeManager.surfaceMutedColor
                                              : themeManager.surfaceSubtleColor)
                                    border.color: swatchChip.isSelected
                                                  ? themeManager.accentBorderColor
                                                  : themeManager.borderColor
                                    border.width: 1

                                    MouseArea {
                                        id: swatchMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: themeManager.accentId = swatchChip.modelData.id
                                    }

                                    RowLayout {
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.leftMargin: 12
                                        anchors.rightMargin: 12
                                        spacing: 9

                                        Rectangle {
                                            width: 16
                                            height: 16
                                            radius: 8
                                            color: swatchChip.modelData.swatch
                                        }

                                        Label {
                                            text: swatchChip.modelData.label
                                            font.pixelSize: 13
                                            font.weight: swatchChip.isSelected ? Font.DemiBold : Font.Medium
                                            color: swatchChip.isSelected
                                                   ? themeManager.textPrimaryColor
                                                   : themeManager.textSecondaryColor
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // TAB 1: About List View (Grouped Rows)
                Rectangle {
                    visible: root.activeTab === 1 && root.aboutDetail === ""
                    width: parent.width
                    height: aboutRowsCol.height
                    radius: 16
                    color: themeManager.surfaceSubtleColor
                    border.color: themeManager.borderColor
                    border.width: 1
                    clip: true

                    Column {
                        id: aboutRowsCol
                        width: parent.width
                        spacing: 0

                        Repeater {
                            model: root.aboutItems
                            delegate: Column {
                                required property int index
                                required property var modelData
                                width: aboutRowsCol.width
                                spacing: 0

                                Rectangle {
                                    visible: index > 0
                                    width: parent.width
                                    height: 1
                                    color: themeManager.borderColor
                                }

                                Rectangle {
                                    width: parent.width
                                    height: Math.max(64, aboutRowTextCol.height + 28)
                                    color: aboutRowMouse.pressed || aboutRowMouse.containsMouse
                                           ? themeManager.surfaceMutedColor
                                           : "transparent"

                                    MouseArea {
                                        id: aboutRowMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            root.aboutDetail = modelData.id
                                            bodyFlick.contentY = 0
                                        }
                                    }

                                    Column {
                                        id: aboutRowTextCol
                                        x: 14
                                        y: 14
                                        width: Math.max(0, parent.width - 56)
                                        spacing: 3

                                        Label {
                                            width: parent.width
                                            text: modelData.title
                                            font.pixelSize: 14
                                            font.weight: Font.DemiBold
                                            color: themeManager.textPrimaryColor
                                            elide: Text.ElideRight
                                        }

                                        Label {
                                            width: parent.width
                                            text: modelData.subtitle
                                            font.pixelSize: 12
                                            color: themeManager.textMutedColor
                                            wrapMode: Text.WordWrap
                                        }
                                    }

                                    FitIcon {
                                        anchors.right: parent.right
                                        anchors.rightMargin: 14
                                        anchors.verticalCenter: parent.verticalCenter
                                        name: "chevronRight"
                                        size: 16
                                        color: themeManager.textMutedColor
                                    }
                                }
                            }
                        }
                    }
                }

                // TAB 1: About Detail Sub-View
                Rectangle {
                    visible: root.activeTab === 1 && root.aboutDetail !== ""
                    width: parent.width
                    height: detailCol.height + 32
                    radius: 16
                    color: themeManager.surfaceSubtleColor
                    border.color: themeManager.borderColor
                    border.width: 1

                    Column {
                        id: detailCol
                        x: 16
                        y: 16
                        width: Math.max(0, parent.width - 32)
                        spacing: 10

                        Item {
                            width: backRow.width + 8
                            height: 28

                            MouseArea {
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.aboutDetail = ""
                                    bodyFlick.contentY = 0
                                }
                            }

                            Row {
                                id: backRow
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 4
                                FitIcon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: "chevronLeft"
                                    size: 15
                                    color: themeManager.accentColor
                                }
                                Label {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: qsTr("Back to About")
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: themeManager.accentColor
                                }
                            }
                        }

                        Label {
                            width: parent.width
                            text: root.aboutDetail === "protocol"
                                  ? qsTr("BLE 0xFEEA Protocol Overview")
                                  : (root.aboutDetail === "about"
                                     ? qsTr("FitLink v1.0.0")
                                     : qsTr("GNU General Public License v3.0 (GPLv3)"))
                            font.pixelSize: 14
                            font.weight: Font.Bold
                            color: themeManager.textPrimaryColor
                            wrapMode: Text.WordWrap
                        }

                        Label {
                            width: parent.width
                            text: root.aboutDetail === "protocol"
                                  ? qsTr("FitLink communicates over Bluetooth Low Energy using GATT service 0xFEEA: characteristic 0xFEE1 (activity telemetry), 0xFEE2 (command TX), and 0xFEE3 (response & vitals RX).\n\nCommand frames use the 0xFE 0xEA header with V1 (0x10) or V2 (0x20) length framing, auto-chunked to the negotiated ATT MTU (default 20 bytes) with paced writes.\n\nStandard BLE GATT services are also used when exposed: Device Information (0x180A), Battery (0x180F), Immediate Alert (0x1802), Heart Rate (0x180D), Pulse Oximeter (0x1822), and Alert Notification (0x1811).")
                                  : (root.aboutDetail === "about"
                                     ? qsTr("FitLink is an independent, local-first smartwatch companion for BLE 0xFEEA wearables. It syncs time, forwards notifications, monitors daily steps and distance, and triggers on-demand vitals readings.\n\nBuilt with Web Bluetooth for browsers and native Qt 6 / QML (C++17) for Debian/Droidian Linux (BlueZ) and Android (BluetoothGatt). All data stays locally on your device with zero cloud accounts or telemetry.")
                                     : qsTr("FitLink is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.\n\nThis program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details."))
                            font.pixelSize: 12
                            color: themeManager.textSecondaryColor
                            wrapMode: Text.WordWrap
                            lineHeight: 1.35
                        }
                    }
                }
            }
        }
    }
}
