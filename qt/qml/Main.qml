import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    width: 1120
    height: 740
    minimumWidth: Qt.platform.os === "android" ? 0 : 360
    minimumHeight: Qt.platform.os === "android" ? 0 : 480
    visible: true
    title: qsTr("FitLink")
    color: themeManager.canvasColor

    palette.window: themeManager.canvasColor
    palette.windowText: themeManager.textPrimaryColor
    palette.base: themeManager.surfaceColor
    palette.alternateBase: themeManager.surfaceSubtleColor
    palette.text: themeManager.textPrimaryColor
    palette.button: themeManager.surfaceSubtleColor
    palette.buttonText: themeManager.textPrimaryColor
    palette.highlight: themeManager.accentColor
    palette.highlightedText: "#FFFFFF"
    palette.placeholderText: themeManager.textMutedColor

    property int currentTab: 0
    // Android 17 / Material 3 Window Size Classes:
    //   Compact  (< 600 dp):  Phones, narrow split-screen, floating App Bubbles -> Bottom Nav
    //   Medium   (600–839 dp): Unfolded foldables, portrait tablets, medium multi-window -> Compact Nav Rail
    //   Expanded (>= 840 dp): Landscape tablets, Desktop Windowing, Linux desktop -> Full Left Sidebar
    readonly property bool isCompact: width < 600
    readonly property bool isMedium: width >= 600 && width < 840
    readonly property bool isExpanded: width >= 840
    readonly property bool isShortWindow: height < 480
    readonly property var navItems: [
        { label: qsTr("Overview"), shortLabel: qsTr("Overview"), icon: "overview" },
        { label: qsTr("Activity"), shortLabel: qsTr("Activity"), icon: "activity" },
        { label: qsTr("Time Sync"), shortLabel: qsTr("Time"), icon: "time" },
        { label: qsTr("Notifications"), shortLabel: qsTr("Alerts"), icon: "alerts" },
        { label: qsTr("Device & Protocol"), shortLabel: qsTr("Device"), icon: "device" }
    ]

    Timer {
        id: safeAreaRefreshTimer
        interval: 80
        repeat: false
        onTriggered: themeManager.refreshSafeAreaInsets()
    }

    onWidthChanged: safeAreaRefreshTimer.restart()
    onHeightChanged: safeAreaRefreshTimer.restart()
    Component.onCompleted: safeAreaRefreshTimer.restart()

    DeviceScanDialog {
        id: scanDialog
    }

    SettingsDialog {
        id: settingsDialog
        blurSource: appContent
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

    Rectangle {
        id: appContent
        anchors.fill: parent
        color: themeManager.canvasColor

        RowLayout {
            anchors.fill: parent
            spacing: 0

        // Medium Window Compact Navigation Rail (600–839 dp: Foldables, Portrait Tablets, Split-Screen)
        Rectangle {
            visible: window.isMedium
            Layout.fillHeight: true
            Layout.preferredWidth: 82 + themeManager.safeLeftInset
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
                anchors.topMargin: Math.max(12, themeManager.safeTopInset + 10)
                anchors.bottomMargin: Math.max(12, themeManager.safeBottomInset + 10)
                anchors.leftMargin: themeManager.safeLeftInset + 6
                anchors.rightMargin: 6
                spacing: 6

                Label {
                    text: "FL"
                    font.pixelSize: 16
                    font.weight: Font.Bold
                    color: themeManager.accentColor
                    Layout.alignment: Qt.AlignHCenter
                    Layout.bottomMargin: 8
                }

                Repeater {
                    model: window.navItems
                    delegate: AbstractButton {
                        id: railTabBtn
                        required property int index
                        required property var modelData
                        readonly property bool isActive: window.currentTab === index

                        padding: 0
                        hoverEnabled: true
                        Layout.fillWidth: true
                        implicitHeight: 58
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
                                    color: railTabBtn.isActive
                                           ? themeManager.accentTonalColor
                                           : (railTabBtn.pressed || railTabBtn.hovered ? themeManager.surfaceSubtleColor : "transparent")

                                    FitIcon {
                                        anchors.centerIn: parent
                                        name: modelData.icon
                                        size: 19
                                        color: railTabBtn.isActive ? themeManager.accentColor : themeManager.textMutedColor
                                    }
                                }

                                Label {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: modelData.shortLabel
                                    font.pixelSize: 11
                                    font.weight: railTabBtn.isActive ? Font.DemiBold : Font.Medium
                                    color: railTabBtn.isActive ? themeManager.accentColor : themeManager.textMutedColor
                                }
                            }
                        }
                    }
                }

                Item { Layout.fillHeight: true }

                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    width: 10
                    height: 10
                    radius: 5
                    color: appController.isConnected
                           ? "#16A34A"
                           : (appController.bluetoothAvailable ? themeManager.borderStrongColor : "#D97706")
                    ToolTip.visible: railStatusHover.containsMouse
                    ToolTip.text: appController.isConnected
                                  ? appController.deviceName
                                  : (appController.bluetoothAvailable ? qsTr("Disconnected") : qsTr("Bluetooth Unavailable"))

                    MouseArea {
                        id: railStatusHover
                        anchors.fill: parent
                        hoverEnabled: true
                    }
                }
            }
        }

        // Expanded Left Navigation Sidebar (>= 840 dp: Landscape Tablets, Desktop Windowing, Linux Desktop)
        Rectangle {
            visible: window.isExpanded
            Layout.fillHeight: true
            Layout.preferredWidth: 240 + themeManager.safeLeftInset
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
                anchors.topMargin: Math.max(16, themeManager.safeTopInset + 12)
                anchors.bottomMargin: Math.max(16, themeManager.safeBottomInset + 12)
                anchors.leftMargin: themeManager.safeLeftInset + 16
                anchors.rightMargin: 16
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

            // Single-row Top App Bar (extends cleanly behind status bar on Android 15–17 edge-to-edge)
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: (window.isShortWindow ? 48 : 60) + themeManager.safeTopInset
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
                    anchors.topMargin: themeManager.safeTopInset
                    anchors.leftMargin: (window.isCompact ? 16 : 24) + (window.isCompact ? themeManager.safeLeftInset : 0)
                    anchors.rightMargin: (window.isCompact ? 14 : 24) + themeManager.safeRightInset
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
                        implicitWidth: window.isShortWindow ? 34 : 38
                        implicitHeight: window.isShortWindow ? 34 : 38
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
                        implicitWidth: window.isShortWindow ? 34 : 38
                        implicitHeight: window.isShortWindow ? 34 : 38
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
                    anchors.leftMargin: (window.isCompact ? 16 : 24) + (window.isCompact ? themeManager.safeLeftInset : 0)
                    anchors.rightMargin: (window.isCompact ? 16 : 24) + themeManager.safeRightInset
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

            // Active View Stack (clears landscape display cutouts and bottom gesture bar when rail is active)
            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.leftMargin: window.isCompact ? themeManager.safeLeftInset : 0
                Layout.rightMargin: themeManager.safeRightInset
                Layout.bottomMargin: window.isCompact ? 0 : themeManager.safeBottomInset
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

            // Compact Bottom Navigation Bar (extends cleanly behind gesture bar on Android 15–17)
            Rectangle {
                visible: window.isCompact
                Layout.fillWidth: true
                Layout.preferredHeight: (window.isShortWindow ? 56 : 68) + themeManager.safeBottomInset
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
                    anchors.leftMargin: 4 + themeManager.safeLeftInset
                    anchors.rightMargin: 4 + themeManager.safeRightInset
                    anchors.bottomMargin: themeManager.safeBottomInset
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
                                    spacing: window.isShortWindow ? 2 : 4

                                    Rectangle {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        width: 52
                                        height: window.isShortWindow ? 26 : 30
                                        radius: window.isShortWindow ? 13 : 15
                                        color: bottomTabBtn.isActive
                                               ? themeManager.accentTonalColor
                                               : (bottomTabBtn.pressed ? themeManager.surfaceMutedColor : "transparent")

                                        FitIcon {
                                            anchors.centerIn: parent
                                            name: modelData.icon
                                            size: window.isShortWindow ? 18 : 20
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
    }

    // Floating Material Toast Feedback
    Rectangle {
        id: toastBanner
        property string text: ""
        property bool isError: false
        visible: false
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: (window.isCompact ? (window.isShortWindow ? 66 : 80) : 24) + themeManager.safeBottomInset
        width: Math.min(parent.width - 32 - themeManager.safeLeftInset - themeManager.safeRightInset, Math.max(160, toastMetrics.width + 36))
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
