import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: root
    contentWidth: availableWidth
    clip: true

    property date currentNow: new Date()

    onVisibleChanged: {
        if (visible) {
            root.currentNow = new Date()
        }
    }

    Timer {
        interval: 1000
        running: root.visible && Qt.application.state === Qt.ApplicationActive
        repeat: true
        onTriggered: root.currentNow = new Date()
    }

    ColumnLayout {
        width: root.availableWidth < 540 ? root.availableWidth - 24 : Math.min(root.availableWidth - 48, 840)
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 20
        spacing: 20

        // Host Clock & Instant Sync Card
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: clockCol.implicitHeight + 40
            radius: 14
            color: themeManager.surfaceColor
            border.color: themeManager.borderColor
            border.width: 1

            ColumnLayout {
                id: clockCol
                anchors.fill: parent
                anchors.margins: 20
                spacing: 16

                Label {
                    text: qsTr("System Clock")
                    font.pixelSize: 13
                    color: themeManager.textMutedColor
                }

                Label {
                    text: Qt.formatTime(root.currentNow, appController.use24Hour ? "HH:mm:ss" : "hh:mm:ss AP")
                    font.pixelSize: 40
                    font.weight: Font.Bold
                    color: themeManager.textPrimaryColor
                }

                Label {
                    text: Qt.formatDate(root.currentNow, "dddd, MMMM d, yyyy") + " · " + qsTr("Last synced: %1").arg(appController.lastSyncedTime)
                    font.pixelSize: 13
                    color: themeManager.textSecondaryColor
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                RowLayout {
                    spacing: 12
                    FitButton {
                        text: qsTr("Sync Time")
                        iconName: "time"
                        variant: "primary"
                        enabled: appController.isConnected
                        onClicked: appController.syncTimeNow()
                    }
                }
            }
        }

        // Clock Preferences Card
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: prefCol.implicitHeight + 40
            radius: 14
            color: themeManager.surfaceColor
            border.color: themeManager.borderColor
            border.width: 1

            ColumnLayout {
                id: prefCol
                anchors.fill: parent
                anchors.margins: 20
                spacing: 14

                Label {
                    text: qsTr("Clock Preferences")
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                    color: themeManager.textPrimaryColor
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 2
                        Label {
                            text: qsTr("24-Hour Time Format")
                            font.pixelSize: 13
                            font.weight: Font.Medium
                            color: themeManager.textPrimaryColor
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                        Label {
                            text: qsTr("Sends FEEA command 0x27 immediately when connected")
                            font.pixelSize: 12
                            color: themeManager.textMutedColor
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }
                    FitSwitch {
                        Layout.alignment: Qt.AlignVCenter
                        checked: appController.use24Hour
                        onToggled: appController.use24Hour = checked
                    }
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: themeManager.borderColor }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 2
                        Label {
                            text: qsTr("Auto-Sync on Connect")
                            font.pixelSize: 13
                            font.weight: Font.Medium
                            color: themeManager.textPrimaryColor
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                        Label {
                            text: qsTr("Automatically pushes local time whenever the watch reconnects")
                            font.pixelSize: 12
                            color: themeManager.textMutedColor
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }
                    FitSwitch {
                        Layout.alignment: Qt.AlignVCenter
                        checked: appController.autoSyncOnConnect
                        onToggled: appController.autoSyncOnConnect = checked
                    }
                }
            }
        }

        // Custom Time & Timezone Override Card
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: customCol.implicitHeight + 40
            radius: 14
            color: themeManager.surfaceColor
            border.color: themeManager.borderColor
            border.width: 1

            ColumnLayout {
                id: customCol
                anchors.fill: parent
                anchors.margins: 20
                spacing: 14

                Label {
                    text: qsTr("Custom Time & Timezone Override")
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                    color: themeManager.textPrimaryColor
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: root.width < 600 ? 1 : 2
                    columnSpacing: 16
                    rowSpacing: 12

                    TextField {
                        id: customIsoField
                        Layout.fillWidth: true
                        implicitHeight: 42
                        font.pixelSize: 13
                        placeholderText: qsTr("YYYY-MM-DDTHH:MM:SS")
                        text: Qt.formatDateTime(new Date(), "yyyy-MM-ddTHH:mm:ss")
                    }

                    SpinBox {
                        id: utcOffsetHours
                        Layout.fillWidth: true
                        implicitHeight: 42
                        font.pixelSize: 13
                        from: -12
                        to: 14
                        value: Math.round(-new Date().getTimezoneOffset() / 60)
                        textFromValue: function(value) {
                            return "UTC" + (value >= 0 ? "+" : "") + value
                        }
                    }
                }

                FitButton {
                    text: qsTr("Push Custom Time")
                    variant: "secondary"
                    enabled: appController.isConnected
                    onClicked: appController.syncCustomTime(customIsoField.text, utcOffsetHours.value * 60)
                }
            }
        }

        Item { Layout.preferredHeight: 24 }
    }
}
