import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: root
    title: qsTr("Connect BLE Watch")
    modal: true
    anchors.centerIn: parent
    width: parent ? Math.min(parent.width - 32, 460) : 340
    height: parent ? Math.min(parent.height - 64, 520) : 460
    standardButtons: Dialog.Close

    onClosed: appController.stopScan()

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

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
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: appController.discoveredDevices

            delegate: Rectangle {
                required property var modelData
                width: ListView.view.width
                height: 64
                radius: 10
                color: appController.themeSurfaceSubtle
                border.color: appController.themeBorder
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label {
                            text: modelData.name
                            font.weight: Font.DemiBold
                            color: appController.themeTextPrimary
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label {
                            text: qsTr("%1 · %2 dBm").arg(modelData.id).arg(modelData.rssi)
                            font.pixelSize: 12
                            color: appController.themeTextMuted
                        }
                    }

                    FitButton {
                        text: qsTr("Pair")
                        variant: "primary"
                        implicitHeight: 36
                        onClicked: {
                            appController.connectToDevice(modelData.id)
                            root.close()
                        }
                    }
                }
            }

            Label {
                anchors.centerIn: parent
                width: parent.width - 32
                wrapMode: Text.WordWrap
                visible: appController.discoveredDevices.length === 0 && !appController.isScanning
                text: appController.bluetoothAvailable
                      ? qsTr("No compatible watches found yet.\nWake your watch screen and tap Rescan.")
                      : appController.bluetoothStatusMessage
                horizontalAlignment: Text.AlignHCenter
                color: appController.bluetoothAvailable
                       ? appController.themeTextMuted
                       : (appController.effectiveDarkTheme ? "#FCD34D" : "#92400E")
            }
        }
    }
}
