import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: root
    contentWidth: availableWidth
    clip: true

    ColumnLayout {
        width: root.availableWidth < 540 ? root.availableWidth - 24 : Math.min(root.availableWidth - 48, 900)
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 20
        spacing: 18

        // Device Information (GATT 0x180A + 0x180F + 0xFEEA 0x5A)
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: infoCol.implicitHeight + 40
            radius: 14
            color: themeManager.surfaceColor
            border.color: themeManager.borderColor
            border.width: 1

            ColumnLayout {
                id: infoCol
                anchors.fill: parent
                anchors.margins: 20
                spacing: 14

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label {
                            text: qsTr("Device Information")
                            font.pixelSize: 16
                            font.weight: Font.DemiBold
                            color: themeManager.textPrimaryColor
                        }
                        Label {
                            text: qsTr("Live values reported by watch via GATT 0x180A, 0x180F, and 0xFEEA 0x5A")
                            font.pixelSize: 12
                            color: themeManager.textMutedColor
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }

                    FitButton {
                        text: qsTr("Refresh")
                        iconName: "refresh"
                        variant: "secondary"
                        enabled: appController.isConnected
                        Layout.alignment: Qt.AlignTop
                        onClicked: appController.refreshDeviceInfo()
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: root.width < 600 ? 1 : 2
                    columnSpacing: 24
                    rowSpacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: qsTr("Device Name (BLE GAP)"); font.pixelSize: 12; color: themeManager.textMutedColor }
                        Label {
                            text: appController.isConnected && appController.deviceName ? appController.deviceName : "-"
                            font.pixelSize: 14
                            font.family: "monospace"
                            font.weight: Font.Medium
                            color: themeManager.textPrimaryColor
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: qsTr("Manufacturer / Protocol (0x2A29 · 0x5A 00)"); font.pixelSize: 12; color: themeManager.textMutedColor }
                        Label {
                            text: appController.deviceInfo.manufacturer || "-"
                            font.pixelSize: 14
                            font.family: "monospace"
                            font.weight: Font.Medium
                            color: themeManager.textPrimaryColor
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: qsTr("Firmware Version (0x2A26 · 0x5A 01)"); font.pixelSize: 12; color: themeManager.textMutedColor }
                        Label {
                            text: appController.deviceInfo.firmware || "-"
                            font.pixelSize: 14
                            font.family: "monospace"
                            font.weight: Font.Medium
                            color: themeManager.textPrimaryColor
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: qsTr("Detected / Active Protocol"); font.pixelSize: 12; color: themeManager.textMutedColor }
                        Label {
                            text: qsTr("%1 · %2").arg(appController.detectedProtocolLabel).arg(appController.activeProtocolLabel)
                            font.pixelSize: 14
                            font.weight: Font.Medium
                            color: themeManager.textPrimaryColor
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: qsTr("Battery Level (0x2A19)"); font.pixelSize: 12; color: themeManager.textMutedColor }
                        Label {
                            text: appController.batteryLevel >= 0 ? appController.batteryLevel + "%" : "-"
                            font.pixelSize: 14
                            font.family: "monospace"
                            font.weight: Font.Medium
                            color: themeManager.textPrimaryColor
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: qsTr("BLE Address / Device ID"); font.pixelSize: 12; color: themeManager.textMutedColor }
                        Label {
                            text: appController.deviceAddress || "-"
                            font.pixelSize: 14
                            font.family: "monospace"
                            color: themeManager.textSecondaryColor
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    ColumnLayout {
                        visible: Boolean(appController.deviceInfo.software) && appController.deviceInfo.software !== appController.deviceInfo.firmware
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: qsTr("Software Revision (0x2A28)"); font.pixelSize: 12; color: themeManager.textMutedColor }
                        Label {
                            text: appController.deviceInfo.software || "-"
                            font.pixelSize: 14
                            font.family: "monospace"
                            font.weight: Font.Medium
                            color: themeManager.textPrimaryColor
                        }
                    }

                    ColumnLayout {
                        visible: Boolean(appController.deviceInfo.model)
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: qsTr("Model Number (0x2A24)"); font.pixelSize: 12; color: themeManager.textMutedColor }
                        Label {
                            text: appController.deviceInfo.model || "-"
                            font.pixelSize: 14
                            font.family: "monospace"
                            font.weight: Font.Medium
                            color: themeManager.textPrimaryColor
                        }
                    }

                    ColumnLayout {
                        visible: Boolean(appController.deviceInfo.hardware)
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: qsTr("Hardware Revision (0x2A27)"); font.pixelSize: 12; color: themeManager.textMutedColor }
                        Label {
                            text: appController.deviceInfo.hardware || "-"
                            font.pixelSize: 14
                            font.family: "monospace"
                            font.weight: Font.Medium
                            color: themeManager.textPrimaryColor
                        }
                    }

                    ColumnLayout {
                        visible: Boolean(appController.deviceInfo.serial)
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: qsTr("Serial Number (0x2A25)"); font.pixelSize: 12; color: themeManager.textMutedColor }
                        Label {
                            text: appController.deviceInfo.serial || "-"
                            font.pixelSize: 14
                            font.family: "monospace"
                            font.weight: Font.Medium
                            color: themeManager.textPrimaryColor
                        }
                    }
                }
            }
        }

        // FEEA Protocol Settings
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: protoCol.implicitHeight + 40
            radius: 14
            color: themeManager.surfaceColor
            border.color: themeManager.borderColor
            border.width: 1

            ColumnLayout {
                id: protoCol
                anchors.fill: parent
                anchors.margins: 20
                spacing: 14

                Label { text: qsTr("FEEA Protocol & BLE Framing"); font.pixelSize: 16; font.weight: Font.DemiBold; color: themeManager.textPrimaryColor }

                GridLayout {
                    Layout.fillWidth: true
                    columns: root.availableWidth < 540 ? 1 : 2
                    columnSpacing: 16
                    rowSpacing: 8

                    Label {
                        text: qsTr("Protocol Mode")
                        font.pixelSize: 13
                        font.weight: Font.Medium
                        color: themeManager.textPrimaryColor
                        Layout.fillWidth: true
                    }

                    FitComboBox {
                        Layout.fillWidth: root.availableWidth < 540
                        Layout.preferredWidth: root.availableWidth < 540 ? -1 : 240
                        model: [qsTr("Auto-detect (Recommended)"), qsTr("FEEA V2 (0xFEEA)"), qsTr("FEEA V1 (0xFEEA 0x10)")]
                        currentIndex: appController.protocolPreference
                        onActivated: appController.protocolPreference = currentIndex
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 1
                    color: themeManager.borderColor
                }

                // Collapsed Advanced BLE Settings toggle row
                RowLayout {
                    id: advancedHeader
                    property bool expanded: false
                    Layout.fillWidth: true
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 2
                        Label {
                            text: qsTr("Advanced BLE Settings")
                            font.pixelSize: 13
                            font.weight: Font.Medium
                            color: themeManager.textPrimaryColor
                        }
                        Label {
                            text: qsTr("MTU %1 B · Write delay %2 ms").arg(appController.mtuSize).arg(appController.writeDelayMs)
                            font.pixelSize: 12
                            color: themeManager.textMutedColor
                        }
                    }

                    FitButton {
                        text: advancedHeader.expanded ? qsTr("Hide") : qsTr("Configure")
                        variant: "subtle"
                        onClicked: advancedHeader.expanded = !advancedHeader.expanded
                    }
                }

                ColumnLayout {
                    visible: advancedHeader.expanded
                    Layout.fillWidth: true
                    spacing: 14

                    Label {
                        text: qsTr("Safe defaults (20 B, 50 ms) work on all 0xFEEA watches. Increase delay if long notifications drop.")
                        font.pixelSize: 12
                        color: themeManager.textMutedColor
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Label { text: qsTr("MTU Chunk Size: %1 bytes").arg(appController.mtuSize); font.pixelSize: 13; color: themeManager.textSecondaryColor }
                        Slider {
                            Layout.fillWidth: true
                            from: 20
                            to: 244
                            stepSize: 4
                            value: appController.mtuSize
                            onMoved: appController.mtuSize = Math.round(value)
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Label { text: qsTr("Inter-Chunk Write Delay: %1 ms").arg(appController.writeDelayMs); font.pixelSize: 13; color: themeManager.textSecondaryColor }
                        Slider {
                            Layout.fillWidth: true
                            from: 20
                            to: 150
                            stepSize: 10
                            value: appController.writeDelayMs
                            onMoved: appController.writeDelayMs = Math.round(value)
                        }
                    }

                    FitButton {
                        text: qsTr("Reset to Defaults")
                        variant: "subtle"
                        enabled: appController.mtuSize !== 20 || appController.writeDelayMs !== 50
                        onClicked: {
                            appController.mtuSize = 20
                            appController.writeDelayMs = 50
                        }
                    }
                }
            }
        }

        // BLE Command Log
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: Math.max(180, logCol.implicitHeight + 40)
            radius: 14
            color: themeManager.surfaceColor
            border.color: themeManager.borderColor
            border.width: 1

            ColumnLayout {
                id: logCol
                anchors.fill: parent
                anchors.margins: 20
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Label {
                        text: qsTr("BLE Packet Activity Log")
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                        color: themeManager.textPrimaryColor
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    TextEdit {
                        id: clipboardHelper
                        visible: false
                    }

                    Timer {
                        id: copiedResetTimer
                        interval: 1800
                        onTriggered: copyLogBtn.copied = false
                    }

                    AbstractButton {
                        id: copyLogBtn
                        property bool copied: false
                        padding: 0
                        enabled: appController.packetLogCount > 0
                        implicitWidth: 32
                        implicitHeight: 32
                        ToolTip.visible: hovered
                        ToolTip.text: copied ? qsTr("Copied") : qsTr("Copy packet log")
                        onClicked: {
                            clipboardHelper.text = appController.packetLog.toTsv()
                            clipboardHelper.selectAll()
                            clipboardHelper.copy()
                            copied = true
                            copiedResetTimer.restart()
                        }
                        background: Rectangle {
                            radius: 8
                            color: copyLogBtn.pressed ? themeManager.surfaceMutedColor : (copyLogBtn.hovered ? themeManager.surfaceSubtleColor : "transparent")
                            opacity: copyLogBtn.enabled ? 1.0 : 0.4
                        }
                        contentItem: Item {
                            FitIcon {
                                anchors.centerIn: parent
                                name: copyLogBtn.copied ? "check" : "copy"
                                size: 16
                                color: copyLogBtn.copied ? "#16A34A" : themeManager.textMutedColor
                            }
                        }
                    }

                    AbstractButton {
                        id: clearLogBtn
                        padding: 0
                        enabled: appController.packetLogCount > 0
                        implicitWidth: 32
                        implicitHeight: 32
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Clear packet log")
                        onClicked: appController.clearPacketLog()
                        background: Rectangle {
                            radius: 8
                            color: clearLogBtn.pressed ? (themeManager.effectiveDarkMode ? "#3F1D24" : "#FEE2E2") : (clearLogBtn.hovered ? themeManager.surfaceSubtleColor : "transparent")
                            opacity: clearLogBtn.enabled ? 1.0 : 0.4
                        }
                        contentItem: Item {
                            FitIcon {
                                anchors.centerIn: parent
                                name: "trash"
                                size: 16
                                color: clearLogBtn.hovered ? "#DC2626" : themeManager.textMutedColor
                            }
                        }
                    }
                }

                Label {
                    visible: appController.packetLogCount === 0
                    text: qsTr("No BLE packets recorded yet.")
                    font.pixelSize: 13
                    color: themeManager.textMutedColor
                    Layout.fillWidth: true
                }

                ListView {
                    id: packetListView
                    visible: appController.packetLogCount > 0
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.min(380, Math.max(46, contentHeight))
                    clip: true
                    spacing: 8
                    boundsBehavior: Flickable.StopAtBounds
                    interactive: contentHeight > height
                    model: appController.packetLog

                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                    }

                    delegate: Item {
                        required property string timestamp
                        required property string direction
                        required property string actionLabel
                        required property string hexPreview
                        required property int chunkCount

                        width: ListView.view ? ListView.view.width : 0
                        height: rowCol.implicitHeight

                        ColumnLayout {
                            id: rowCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            spacing: 2

                            RowLayout {
                                Layout.fillWidth: true
                                Label { text: timestamp + " · " + direction.toUpperCase(); font.pixelSize: 12; color: themeManager.accentColor }
                                Label { text: actionLabel; font.pixelSize: 13; font.weight: Font.Medium; color: themeManager.textPrimaryColor; elide: Text.ElideRight; Layout.fillWidth: true }
                                Label { text: qsTr("%1 chunk(s)").arg(chunkCount); font.pixelSize: 12; color: themeManager.textMutedColor }
                            }
                            Label {
                                text: hexPreview
                                font.pixelSize: 11
                                font.family: "monospace"
                                color: themeManager.textSecondaryColor
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }
                    }
                }
            }
        }

        Item { Layout.preferredHeight: 24 }
    }
}
