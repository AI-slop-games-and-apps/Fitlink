import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    title: qsTr("Connect BLE Watch")
    modal: true
    readonly property real safeWidth: parent ? Math.max(260, parent.width - themeManager.safeLeftInset - themeManager.safeRightInset) : 340
    readonly property real safeHeight: parent ? Math.max(240, parent.height - themeManager.safeTopInset - themeManager.safeBottomInset) : 460
    width: Math.max(240, Math.min(safeWidth - 24, 460))
    height: Math.max(220, Math.min(safeHeight - 32, 520))
    x: parent ? Math.round(themeManager.safeLeftInset + (safeWidth - width) / 2) : 0
    y: parent ? Math.max(themeManager.safeTopInset + 12, Math.round(themeManager.safeTopInset + (safeHeight - height) / 2)) : 0
    standardButtons: Dialog.Close

    onOpened: appController.refreshBleLocationState()
    onClosed: appController.stopScan()

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        // Android 9–11 (API 28–30) BLE scanning requires system Location Services to be enabled
        Rectangle {
            visible: appController.legacyBleLocationRequired
            Layout.fillWidth: true
            implicitHeight: locBannerRow.implicitHeight + 16
            radius: 10
            color: themeManager.effectiveDarkMode ? "#2B2110" : "#FFFBEB"
            border.color: themeManager.effectiveDarkMode ? "#78350F" : "#FDE68A"
            border.width: 1

            RowLayout {
                id: locBannerRow
                anchors.fill: parent
                anchors.margins: 8
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Android 9–11 requires Location Services to be turned on for BLE watch discovery.")
                    font.pixelSize: 12
                    color: themeManager.effectiveDarkMode ? "#FCD34D" : "#92400E"
                    wrapMode: Text.WordWrap
                }

                FitButton {
                    text: qsTr("Location")
                    variant: "subtle"
                    implicitHeight: 32
                    onClicked: appController.openLocationSettings()
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            FitSwitch {
                text: qsTr("Show all BLE devices")
                enabled: appController.bluetoothAvailable
                checked: appController.showAllBleDevices
                onToggled: {
                    appController.showAllBleDevices = checked
                    appController.startScan()
                }
            }
            Item { Layout.fillWidth: true }
            FitButton {
                text: !appController.bluetoothAvailable
                      ? qsTr("Recheck")
                      : (appController.isScanning ? qsTr("Stop") : qsTr("Rescan"))
                variant: "subtle"
                onClicked: {
                    if (!appController.bluetoothAvailable) {
                        appController.recheckBluetoothAvailability()
                        if (appController.bluetoothAvailable) {
                            appController.startScan()
                        }
                    } else if (appController.isScanning) {
                        appController.stopScan()
                    } else {
                        appController.startScan()
                    }
                }
            }
        }

        BusyIndicator {
            Layout.alignment: Qt.AlignHCenter
            running: appController.isScanning
            visible: appController.isScanning
        }

        ListView {
            id: scanListView
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: appController.discoveredDevices

            delegate: Rectangle {
                required property string deviceId
                required property string name
                required property int rssi
                width: ListView.view ? ListView.view.width : 0
                height: 64
                radius: 10
                color: themeManager.surfaceSubtleColor
                border.color: themeManager.borderColor
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label {
                            text: name
                            font.weight: Font.DemiBold
                            color: themeManager.textPrimaryColor
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label {
                            text: qsTr("%1 · %2 dBm").arg(deviceId).arg(rssi)
                            font.pixelSize: 12
                            color: themeManager.textMutedColor
                        }
                    }

                    FitButton {
                        text: qsTr("Pair")
                        variant: "primary"
                        implicitHeight: 36
                        onClicked: {
                            appController.connectToDevice(deviceId)
                            root.close()
                        }
                    }
                }
            }

            Label {
                anchors.centerIn: parent
                width: parent.width - 32
                wrapMode: Text.WordWrap
                visible: scanListView.count === 0 && !appController.isScanning
                text: appController.bluetoothAvailable
                      ? qsTr("No compatible watches found yet.\nWake your watch screen and tap Rescan.")
                      : appController.bluetoothStatusMessage
                horizontalAlignment: Text.AlignHCenter
                color: appController.bluetoothAvailable
                       ? themeManager.textMutedColor
                       : (themeManager.effectiveDarkMode ? "#FCD34D" : "#92400E")
            }
        }
    }
}
