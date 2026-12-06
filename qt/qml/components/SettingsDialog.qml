import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Popup {
    id: root
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    padding: 0

    readonly property bool isCompact: parent ? parent.width < 600 : true
    width: parent ? Math.min(parent.width - (isCompact ? 16 : 48), 440) : 340
    height: parent ? Math.min(parent.height - (isCompact ? 48 : 80), 580) : 520
    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: parent ? (isCompact ? Math.max(24, parent.height - height - 16) : Math.round((parent.height - height) / 2)) : 0

    // 0 = Appearance, 1 = About
    property int activeTab: 0
    // "" | "protocol" | "about" | "license"
    property string aboutDetail: ""

    readonly property var paletteOptions: [
        { id: "cobalt", label: qsTr("Cobalt Blue"), swatch: "#2563EB" },
        { id: "teal",   label: qsTr("Deep Teal"),   swatch: "#0F766E" },
        { id: "sage",   label: qsTr("Pine Sage"),   swatch: "#15803D" },
        { id: "indigo", label: qsTr("Slate Indigo"), swatch: "#4F46E5" }
    ]

    onClosed: aboutDetail = ""

    Overlay.modal: Rectangle {
        color: "#73000000"
    }

    background: Rectangle {
        radius: 24
        color: appController.themeSurface
        border.color: appController.themeBorder
        border.width: 1
    }

    contentItem: ColumnLayout {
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
                color: appController.themeBorderStrong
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
                    color: appController.themeTextPrimary
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                Label {
                    text: qsTr("Customize appearance, protocol overview, and license")
                    font.pixelSize: 12
                    color: appController.themeTextMuted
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
                           ? appController.themeSurfaceMuted
                           : (closeBtn.hovered ? appController.themeSurfaceSubtle : "transparent")
                }
                contentItem: Item {
                    FitIcon {
                        anchors.centerIn: parent
                        name: "close"
                        size: 18
                        color: appController.themeTextMuted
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
                color: appController.themeSurfaceSubtle
                border.color: appController.themeBorderStrong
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
                            }

                            background: Rectangle {
                                radius: 18
                                color: segTabBtn.isSelected ? appController.themeAccentTonal : "transparent"
                            }

                            contentItem: Label {
                                text: segTabBtn.modelData
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                color: segTabBtn.isSelected ? appController.themeAccent : appController.themeTextSecondary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }
                }
            }
        }

        // Scrollable Body
        ScrollView {
            id: bodyScroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            clip: true

            ColumnLayout {
                width: bodyScroll.availableWidth - 44
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 16

                // TAB 0: Appearance
                ColumnLayout {
                    visible: root.activeTab === 0
                    Layout.fillWidth: true
                    spacing: 16

                    // Follow System Theme & Accent Card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: sysPaletteRow.implicitHeight + 28
                        radius: 16
                        color: appController.themeSurfaceSubtle
                        border.color: appController.themeBorder
                        border.width: 1

                        RowLayout {
                            id: sysPaletteRow
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 12

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                spacing: 3

                                Label {
                                    text: qsTr("Follow System Theme & Accent")
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                    color: appController.themeTextPrimary
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                                Label {
                                    text: qsTr("Uses Debian (xdg-desktop-portal) or Android (Material You) theme & accent palette")
                                    font.pixelSize: 12
                                    color: appController.themeTextMuted
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }

                            FitSwitch {
                                Layout.alignment: Qt.AlignVCenter
                                checked: appController.useSystemPalette
                                onToggled: appController.useSystemPalette = checked
                            }
                        }
                    }

                    // Custom Color Palettes (2x2 Grid)
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Label {
                            text: qsTr("Color Palette")
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            color: appController.themeTextPrimary
                        }

                        GridLayout {
                            Layout.fillWidth: true
                            columns: 2
                            columnSpacing: 10
                            rowSpacing: 10

                            Repeater {
                                model: root.paletteOptions
                                delegate: AbstractButton {
                                    id: swatchChip
                                    required property var modelData
                                    readonly property bool isSelected: !appController.useSystemPalette
                                                                       && appController.colorPaletteId === modelData.id

                                    padding: 0
                                    hoverEnabled: true
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    implicitHeight: 46
                                    onClicked: appController.colorPaletteId = modelData.id

                                    background: Rectangle {
                                        radius: 14
                                        color: swatchChip.isSelected
                                               ? appController.themeAccentTonal
                                               : (swatchChip.pressed ? appController.themeSurfaceMuted : appController.themeSurfaceSubtle)
                                        border.color: swatchChip.isSelected
                                                      ? appController.themeAccentBorder
                                                      : appController.themeBorder
                                        border.width: 1
                                    }

                                    contentItem: RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 12
                                        anchors.rightMargin: 12
                                        spacing: 9

                                        Rectangle {
                                            width: 16
                                            height: 16
                                            radius: 8
                                            color: modelData.swatch
                                        }

                                        Label {
                                            text: modelData.label
                                            font.pixelSize: 13
                                            font.weight: swatchChip.isSelected ? Font.DemiBold : Font.Medium
                                            color: swatchChip.isSelected
                                                   ? appController.themeTextPrimary
                                                   : appController.themeTextSecondary
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Dedicated Dark Theme Switch Card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: darkThemeRow.implicitHeight + 28
                        radius: 16
                        color: appController.themeSurfaceSubtle
                        border.color: appController.themeBorder
                        border.width: 1

                        RowLayout {
                            id: darkThemeRow
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 12

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                spacing: 3

                                Label {
                                    text: qsTr("Dark Theme")
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                    color: appController.themeTextPrimary
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                                Label {
                                    text: appController.useSystemPalette
                                          ? qsTr("Following system (%1) — toggle to override")
                                                .arg(appController.effectiveDarkTheme ? qsTr("Dark") : qsTr("Light"))
                                          : qsTr("Switch between light and dark surface appearance")
                                    font.pixelSize: 12
                                    color: appController.themeTextMuted
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }

                            FitSwitch {
                                Layout.alignment: Qt.AlignVCenter
                                checked: appController.effectiveDarkTheme
                                onToggled: appController.darkTheme = checked
                            }
                        }
                    }
                }

                // TAB 1: About List View (Grouped Rows matching screenshot)
                Rectangle {
                    visible: root.activeTab === 1 && root.aboutDetail === ""
                    Layout.fillWidth: true
                    implicitHeight: aboutRowsCol.implicitHeight
                    radius: 16
                    color: appController.themeSurfaceSubtle
                    border.color: appController.themeBorder
                    border.width: 1
                    clip: true

                    ColumnLayout {
                        id: aboutRowsCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        spacing: 0

                        // Row 1: Protocol Information
                        AbstractButton {
                            id: rowProtocol
                            padding: 0
                            hoverEnabled: true
                            Layout.fillWidth: true
                            implicitHeight: rowProtocolInner.implicitHeight + 28
                            onClicked: root.aboutDetail = "protocol"
                            background: Rectangle {
                                color: rowProtocol.pressed || rowProtocol.hovered
                                       ? appController.themeSurfaceMuted
                                       : "transparent"
                            }
                            contentItem: RowLayout {
                                id: rowProtocolInner
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 12
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    spacing: 3
                                    Label {
                                        text: qsTr("Protocol Information")
                                        font.pixelSize: 14
                                        font.weight: Font.DemiBold
                                        color: appController.themeTextPrimary
                                        Layout.fillWidth: true
                                    }
                                    Label {
                                        text: qsTr("BLE GATT 0xFEEA framing, V1/V2 command packets, and standard health services.")
                                        font.pixelSize: 12
                                        color: appController.themeTextMuted
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }
                                FitIcon {
                                    name: "chevronRight"
                                    size: 16
                                    color: appController.themeTextMuted
                                    Layout.alignment: Qt.AlignVCenter
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: appController.themeBorder
                        }

                        // Row 2: About FitLink
                        AbstractButton {
                            id: rowAbout
                            padding: 0
                            hoverEnabled: true
                            Layout.fillWidth: true
                            implicitHeight: rowAboutInner.implicitHeight + 28
                            onClicked: root.aboutDetail = "about"
                            background: Rectangle {
                                color: rowAbout.pressed || rowAbout.hovered
                                       ? appController.themeSurfaceMuted
                                       : "transparent"
                            }
                            contentItem: RowLayout {
                                id: rowAboutInner
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 12
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    spacing: 3
                                    Label {
                                        text: qsTr("About FitLink")
                                        font.pixelSize: 14
                                        font.weight: Font.DemiBold
                                        color: appController.themeTextPrimary
                                        Layout.fillWidth: true
                                    }
                                    Label {
                                        text: qsTr("Cross-platform BLE smartwatch companion for Web, Debian/Droidian, and Android.")
                                        font.pixelSize: 12
                                        color: appController.themeTextMuted
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }
                                FitIcon {
                                    name: "chevronRight"
                                    size: 16
                                    color: appController.themeTextMuted
                                    Layout.alignment: Qt.AlignVCenter
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: appController.themeBorder
                        }

                        // Row 3: License
                        AbstractButton {
                            id: rowLicense
                            padding: 0
                            hoverEnabled: true
                            Layout.fillWidth: true
                            implicitHeight: rowLicenseInner.implicitHeight + 28
                            onClicked: root.aboutDetail = "license"
                            background: Rectangle {
                                color: rowLicense.pressed || rowLicense.hovered
                                       ? appController.themeSurfaceMuted
                                       : "transparent"
                            }
                            contentItem: RowLayout {
                                id: rowLicenseInner
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 12
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    spacing: 3
                                    Label {
                                        text: qsTr("License")
                                        font.pixelSize: 14
                                        font.weight: Font.DemiBold
                                        color: appController.themeTextPrimary
                                        Layout.fillWidth: true
                                    }
                                    Label {
                                        text: qsTr("GNU General Public License v3.0 (GPLv3)")
                                        font.pixelSize: 12
                                        color: appController.themeTextMuted
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }
                                FitIcon {
                                    name: "chevronRight"
                                    size: 16
                                    color: appController.themeTextMuted
                                    Layout.alignment: Qt.AlignVCenter
                                }
                            }
                        }
                    }
                }

                // TAB 1: About Detail Sub-View
                Rectangle {
                    visible: root.activeTab === 1 && root.aboutDetail !== ""
                    Layout.fillWidth: true
                    implicitHeight: detailCol.implicitHeight + 32
                    radius: 16
                    color: appController.themeSurfaceSubtle
                    border.color: appController.themeBorder
                    border.width: 1

                    ColumnLayout {
                        id: detailCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 10

                        AbstractButton {
                            id: backAboutBtn
                            padding: 0
                            hoverEnabled: true
                            implicitHeight: 28
                            implicitWidth: backRow.implicitWidth + 8
                            onClicked: root.aboutDetail = ""
                            background: Item {}
                            contentItem: Row {
                                id: backRow
                                spacing: 4
                                FitIcon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: "chevronLeft"
                                    size: 15
                                    color: appController.themeAccent
                                }
                                Label {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: qsTr("Back to About")
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: appController.themeAccent
                                }
                            }
                        }

                        Label {
                            text: root.aboutDetail === "protocol"
                                  ? qsTr("BLE 0xFEEA Protocol Overview")
                                  : (root.aboutDetail === "about"
                                     ? qsTr("FitLink v1.0.0")
                                     : qsTr("GNU General Public License v3.0 (GPLv3)"))
                            font.pixelSize: 14
                            font.weight: Font.Bold
                            color: appController.themeTextPrimary
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        Label {
                            text: root.aboutDetail === "protocol"
                                  ? qsTr("FitLink communicates over Bluetooth Low Energy using GATT service 0xFEEA: characteristic 0xFEE1 (activity telemetry), 0xFEE2 (command TX), and 0xFEE3 (response & vitals RX).\n\nCommand frames use the 0xFE 0xEA header with V1 (0x10) or V2 (0x20) length framing, auto-chunked to the negotiated ATT MTU (default 20 bytes) with paced writes.\n\nStandard BLE GATT services are also used when exposed: Device Information (0x180A), Battery (0x180F), Immediate Alert (0x1802), Heart Rate (0x180D), Pulse Oximeter (0x1822), and Alert Notification (0x1811).")
                                  : (root.aboutDetail === "about"
                                     ? qsTr("FitLink is an independent, local-first smartwatch companion for BLE 0xFEEA wearables. It syncs time, forwards notifications, monitors daily steps and distance, and triggers on-demand vitals readings.\n\nBuilt with Web Bluetooth for browsers and native Qt 6 / QML (C++17) for Debian/Droidian Linux (BlueZ) and Android (BluetoothGatt). All data stays locally on your device with zero cloud accounts or telemetry.")
                                     : qsTr("FitLink is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.\n\nThis program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details."))
                            font.pixelSize: 12
                            color: appController.themeTextSecondary
                            wrapMode: Text.WordWrap
                            lineHeight: 1.35
                            Layout.fillWidth: true
                        }
                    }
                }

                Item { Layout.preferredHeight: 20 }
            }
        }
    }
}
