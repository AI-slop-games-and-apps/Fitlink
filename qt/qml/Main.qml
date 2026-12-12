import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    width: 1120
    height: 740
    minimumWidth: 360
    minimumHeight: 600
    visible: true
    title: qsTr("FitLink")
    color: themeManager.usingCutieStyle ? "transparent" : themeManager.canvasColor

    palette.window: themeManager.canvasColor
    palette.windowText: themeManager.textPrimaryColor
    palette.base: themeManager.surfaceColor
    palette.text: themeManager.textPrimaryColor
    palette.button: themeManager.surfaceColor
    palette.buttonText: themeManager.textPrimaryColor
    palette.highlight: themeManager.accentColor

    property var _cutieBridge: null
    Component.onCompleted: {
        if (themeManager.usingCutieStyle) {
            try {
                _cutieBridge = Qt.createQmlObject(
                    'import QtQuick\n' +
                    'import Cutie\n' +
                    'QtObject {\n' +
                    '    function sync() {\n' +
                    '        themeManager.setCutieAtmosphere(\n' +
                    '            Atmosphere.variant,\n' +
                    '            Atmosphere.primaryColor,\n' +
                    '            Atmosphere.primaryAlphaColor,\n' +
                    '            Atmosphere.secondaryColor,\n' +
                    '            Atmosphere.secondaryAlphaColor,\n' +
                    '            Atmosphere.accentColor,\n' +
                    '            Atmosphere.textColor\n' +
                    '        )\n' +
                    '    }\n' +
                    '    property Connections _conn: Connections {\n' +
                    '        target: Atmosphere\n' +
                    '        function onVariantChanged() { sync() }\n' +
                    '        function onPrimaryColorChanged() { sync() }\n' +
                    '        function onPrimaryAlphaColorChanged() { sync() }\n' +
                    '        function onSecondaryColorChanged() { sync() }\n' +
                    '        function onSecondaryAlphaColorChanged() { sync() }\n' +
                    '        function onAccentColorChanged() { sync() }\n' +
                    '        function onTextColorChanged() { sync() }\n' +
                    '    }\n' +
                    '    Component.onCompleted: sync()\n' +
                    '}\n',
                    window,
                    "CutieAtmosphereBridge"
                )
            } catch (e) {
                console.warn("[FitLink] Failed to load Cutie Atmosphere bridge:", e)
            }
        }
    }

    property int currentTab: 0
    readonly property bool isCompact: width < 768
    readonly property var navItems: [
        { label: qsTr("Overview"), shortLabel: qsTr("Overview"), icon: "overview" },
        { label: qsTr("Activity"), shortLabel: qsTr("Activity"), icon: "activity" },
        { label: qsTr("Time Sync"), shortLabel: qsTr("Time"), icon: "time" },
        { label: qsTr("Notifications"), shortLabel: qsTr("Alerts"), icon: "alerts" },
        { label: qsTr("Device & Protocol"), shortLabel: qsTr("Device"), icon: "device" }
    ]

    DeviceScanDialog {
        id: scanDialog
    }

    SettingsDialog {
        id: settingsDialog
    }

    Connections {
        target: appController
        function onToastMessage(message, isError) {
            toastBanner.text = message
            toastBanner.isError = isError
            toastBanner.visible = true
            toastHideTimer.restart()
        }
    }

    Timer {
        id: toastHideTimer
        interval: 3200
        onTriggered: toastBanner.visible = false
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // Desktop / Tablet Left Navigation Rail (Debian amd64 / arm64)
        Rectangle {
            visible: !window.isCompact
            Layout.fillHeight: true
            Layout.preferredWidth: 240
            color: themeManager.surfaceColor

            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 1
                color: themeManager.borderColor
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 8

                Label {
                    text: "FitLink"
                    font.pixelSize: 20
                    font.weight: Font.Bold
                    color: themeManager.textPrimaryColor
                    Layout.bottomMargin: 12
                    Layout.leftMargin: 8
                }

                Repeater {
                    model: window.navItems
                    delegate: ItemDelegate {
                        required property int index
                        required property var modelData
                        Layout.fillWidth: true
                        height: 44
                        text: modelData.label
                        font.weight: window.currentTab === index ? Font.DemiBold : Font.Medium
                        onClicked: window.currentTab = index
                        background: Rectangle {
                            radius: 10
                            color: window.currentTab === index
                                   ? themeManager.accentTonalColor
                                   : (parent.hovered ? themeManager.surfaceSubtleColor : "transparent")
                        }
                        contentItem: RowLayout {
                            spacing: 12
                            Item { Layout.preferredWidth: 4 }
                            FitIcon {
                                name: modelData.icon
                                size: 19
                                color: window.currentTab === index ? themeManager.accentColor : themeManager.textMutedColor
                            }
                            Label {
                                text: modelData.label
                                color: window.currentTab === index ? themeManager.accentColor : themeManager.textSecondaryColor
                                font.pixelSize: 14
                                font.weight: window.currentTab === index ? Font.DemiBold : Font.Medium
                                verticalAlignment: Text.AlignVCenter
                                Layout.fillWidth: true
                            }
                        }
                    }
                }

                Item { Layout.fillHeight: true }

                Rectangle {
                    Layout.fillWidth: true
                    height: 1
                    color: themeManager.borderColor
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    Layout.leftMargin: 8
                    spacing: 4

                    Label {
                        text: appController.isConnected ? appController.deviceName : qsTr("No watch paired")
                        font.weight: Font.DemiBold
                        font.pixelSize: 13
                        color: themeManager.textPrimaryColor
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Label {
                        text: appController.isConnected
                              ? (appController.batteryLevel >= 0
                                 ? qsTr("Connected · %1% · %2").arg(appController.batteryLevel).arg(appController.activeProtocolLabel)
                                 : qsTr("Connected · %1").arg(appController.activeProtocolLabel))
                              : (appController.bluetoothAvailable
                                 ? qsTr("Disconnected · BLE Ready")
                                 : qsTr("Bluetooth Unavailable"))
                        font.pixelSize: 12
                        color: appController.isConnected
                               ? "#16A34A"
                               : (appController.bluetoothAvailable ? themeManager.textMutedColor : "#D97706")
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }
            }
        }

        // Main Workspace Column
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // Single-row Top App Bar
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 60
                color: themeManager.surfaceColor

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 1
                    color: themeManager.borderColor
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: window.isCompact ? 16 : 24
                    anchors.rightMargin: window.isCompact ? 14 : 24
                    spacing: window.isCompact ? 8 : 10

                    Label {
                        text: window.navItems[window.currentTab].label
                        font.pixelSize: window.isCompact ? 17 : 18
                        font.weight: Font.DemiBold
                        color: themeManager.textPrimaryColor
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                    }

                    // Quick Dark / Default Theme Toggle Icon Button
                    AbstractButton {
                        id: themeToggleBtn
                        padding: 0
                        hoverEnabled: true
                        implicitWidth: 38
                        implicitHeight: 38
                        ToolTip.visible: hovered
                        ToolTip.text: themeManager.effectiveDarkMode ? qsTr("Switch to Default Light Theme") : qsTr("Switch to Dark Theme")
                        onClicked: themeManager.toggleDarkMode()
                        background: Rectangle {
                            radius: 10
                            color: themeToggleBtn.pressed
                                   ? themeManager.surfaceMutedColor
                                   : (themeToggleBtn.hovered ? themeManager.surfaceSubtleColor : themeManager.surfaceColor)
                            border.width: 1
                            border.color: themeManager.borderStrongColor
                        }
                        contentItem: Item {
                            FitIcon {
                                anchors.centerIn: parent
                                name: themeManager.effectiveDarkMode ? "sun" : "moon"
                                size: 17
                                color: themeManager.textSecondaryColor
                            }
                        }
                    }

                    // Settings Icon Button (Appearance & About Modal)
                    AbstractButton {
                        id: settingsBtn
                        padding: 0
                        hoverEnabled: true
                        implicitWidth: 38
                        implicitHeight: 38
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("FitLink Settings")
                        onClicked: settingsDialog.open()
                        background: Rectangle {
                            radius: 10
                            color: settingsBtn.pressed
                                   ? themeManager.surfaceMutedColor
                                   : (settingsBtn.hovered ? themeManager.surfaceSubtleColor : themeManager.surfaceColor)
                            border.width: 1
                            border.color: themeManager.borderStrongColor
                        }
                        contentItem: Item {
                            FitIcon {
                                anchors.centerIn: parent
                                name: "settings"
                                size: 17
                                color: themeManager.textSecondaryColor
                            }
                        }
                    }
                }
            }

            // Non-blocking Bluetooth / BlueZ availability notice on launch
            Rectangle {
                visible: !appController.bluetoothAvailable
                Layout.fillWidth: true
                Layout.preferredHeight: btBannerRow.implicitHeight + 16
                color: themeManager.effectiveDarkMode ? "#2B2110" : "#FFFBEB"

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 1
                    color: themeManager.effectiveDarkMode ? "#78350F" : "#FDE68A"
                }

                RowLayout {
                    id: btBannerRow
                    anchors.fill: parent
                    anchors.leftMargin: 24
                    anchors.rightMargin: 24
                    anchors.topMargin: 8
                    anchors.bottomMargin: 8
                    spacing: 12

                    Label {
                        text: appController.bluetoothStatusMessage
                        font.pixelSize: 13
                        color: themeManager.effectiveDarkMode ? "#FCD34D" : "#92400E"
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }

                    FitButton {
                        text: qsTr("Recheck")
                        variant: "subtle"
                        onClicked: appController.recheckBluetoothAvailability()
                    }
                }
            }

            // Active View Stack
            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: window.currentTab

                OverviewView {
                    onOpenActivityRequested: window.currentTab = 1
                    onOpenConnectRequested: {
                        scanDialog.open()
                        if (appController.bluetoothAvailable) {
                            appController.startScan()
                        }
                    }
                }
                ActivityView {}
                TimeSyncView {}
                NotificationsView {}
                DeviceProtocolView {}
            }

            // Compact Bottom Navigation Bar with icons + labels (Android mobile screens)
            Rectangle {
                visible: window.isCompact
                Layout.fillWidth: true
                Layout.preferredHeight: 68
                color: themeManager.surfaceColor

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    height: 1
                    color: themeManager.borderColor
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 4
                    anchors.rightMargin: 4
                    spacing: 0

                    Repeater {
                        model: window.navItems
                        delegate: AbstractButton {
                            id: bottomTabBtn
                            required property int index
                            required property var modelData
                            readonly property bool isActive: window.currentTab === index

                            padding: 0
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            onClicked: window.currentTab = index

                            background: Item {}

                            contentItem: Item {
                                Column {
                                    anchors.centerIn: parent
                                    spacing: 4

                                    Rectangle {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        width: 52
                                        height: 30
                                        radius: 15
                                        color: bottomTabBtn.isActive
                                               ? themeManager.accentTonalColor
                                               : (bottomTabBtn.pressed ? themeManager.surfaceMutedColor : "transparent")

                                        FitIcon {
                                            anchors.centerIn: parent
                                            name: modelData.icon
                                            size: 20
                                            color: bottomTabBtn.isActive ? themeManager.accentColor : themeManager.textMutedColor
                                        }
                                    }

                                    Label {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        text: modelData.shortLabel
                                        font.pixelSize: 11
                                        font.weight: bottomTabBtn.isActive ? Font.DemiBold : Font.Medium
                                        color: bottomTabBtn.isActive ? themeManager.accentColor : themeManager.textMutedColor
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // Floating Material Toast Feedback
    Rectangle {
        id: toastBanner
        property string text: ""
        property bool isError: false
        visible: false
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: window.isCompact ? 80 : 24
        width: Math.min(parent.width - 32, Math.max(160, toastMetrics.width + 36))
        height: Math.max(44, toastLabel.implicitHeight + 20)
        radius: 10
        color: isError ? "#DC2626" : (themeManager.effectiveDarkMode ? "#1E293B" : "#0F172A")
        border.width: themeManager.effectiveDarkMode && !isError ? 1 : 0
        border.color: themeManager.borderStrongColor
        clip: true

        TextMetrics {
            id: toastMetrics
            font: toastLabel.font
            text: toastBanner.text
        }

        Label {
            id: toastLabel
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            text: toastBanner.text
            color: "#FFFFFF"
            font.pixelSize: 13
            font.weight: Font.Medium
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
        }
    }
}
