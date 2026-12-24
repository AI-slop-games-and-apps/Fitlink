import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    spacing: 0

    readonly property var appIcons: [
        { id: 128, label: "Generic / All Apps (0x80)" },
        { id: 0,   label: "Incoming Call (0x00)" },
        { id: 1,   label: "SMS (0x01)" },
        { id: 6,   label: "WhatsApp (0x06)" },
        { id: 12,  label: "Telegram (0x0C)" },
        { id: 11,  label: "Gmail (0x0B)" },
        { id: 14,  label: "Calendar (0x0E)" },
        { id: 13,  label: "Slack (0x0D)" },
        { id: 8,   label: "Instagram (0x08)" },
        { id: 15,  label: "Other Icon (0x0F)" }
    ]

    readonly property bool isCompact: root.width < 460

    Rectangle {
        id: subTabs
        property int currentIndex: 0
        Layout.fillWidth: true
        implicitHeight: 46
        color: themeManager.surfaceColor

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: root.isCompact ? 4 : 16
            anchors.rightMargin: root.isCompact ? 4 : 16
            spacing: root.isCompact ? 0 : 4

            Repeater {
                model: [
                    qsTr("Manual Composer"),
                    qsTr("Scheduled Alerts"),
                    qsTr("OS Mirroring")
                ]

                delegate: AbstractButton {
                    id: tabBtn
                    required property int index
                    required property string modelData
                    readonly property bool isSelected: subTabs.currentIndex === index

                    TextMetrics {
                        id: tabMetrics
                        font.pixelSize: root.isCompact ? 12 : 13
                        font.weight: Font.DemiBold
                        text: tabBtn.modelData
                    }

                    padding: 0
                    hoverEnabled: true
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumWidth: 0
                    Layout.preferredWidth: Math.ceil(tabMetrics.width) + (root.isCompact ? 16 : 28)
                    Accessible.role: Accessible.PageTab
                    Accessible.name: modelData
                    onClicked: subTabs.currentIndex = index

                    background: Item {
                        Rectangle {
                            anchors.fill: parent
                            anchors.topMargin: 5
                            anchors.bottomMargin: 5
                            anchors.leftMargin: 2
                            anchors.rightMargin: 2
                            radius: 8
                            color: tabBtn.pressed
                                   ? themeManager.surfaceMutedColor
                                   : (tabBtn.hovered
                                      ? themeManager.surfaceSubtleColor
                                      : (tabBtn.isSelected ? themeManager.accentTonalColor : "transparent"))
                            opacity: tabBtn.isSelected && !tabBtn.hovered && !tabBtn.pressed ? 0.55 : 1.0
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.leftMargin: root.isCompact ? 8 : 12
                            anchors.rightMargin: root.isCompact ? 8 : 12
                            anchors.bottom: parent.bottom
                            height: 3
                            radius: 1.5
                            color: themeManager.accentColor
                            visible: tabBtn.isSelected
                        }
                    }

                    contentItem: Label {
                        text: tabBtn.modelData
                        font.pixelSize: root.isCompact ? 12 : 13
                        font.weight: tabBtn.isSelected ? Font.DemiBold : Font.Medium
                        color: tabBtn.isSelected
                               ? themeManager.accentColor
                               : (tabBtn.hovered ? themeManager.textPrimaryColor : themeManager.textSecondaryColor)
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                        leftPadding: root.isCompact ? 4 : 8
                        rightPadding: root.isCompact ? 4 : 8
                    }
                }
            }
        }
    }

    Rectangle { Layout.fillWidth: true; height: 1; color: themeManager.borderColor }

    StackLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        currentIndex: subTabs.currentIndex

        // TAB 1: Manual Notification Composer & Saved Templates
        ScrollView {
            id: composerScroll
            contentWidth: availableWidth
            clip: true

            ColumnLayout {
                width: composerScroll.availableWidth < 540
                       ? composerScroll.availableWidth - 24
                       : Math.min(composerScroll.availableWidth - 48, 860)
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: 20
                spacing: 18

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: composerCol.implicitHeight + 36
                    radius: 14
                    color: themeManager.surfaceColor
                    border.color: themeManager.borderColor
                    border.width: 1

                    ColumnLayout {
                        id: composerCol
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 14

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Rectangle {
                                width: 34
                                height: 34
                                radius: 9
                                color: themeManager.accentTonalColor
                                FitIcon {
                                    anchors.centerIn: parent
                                    name: "alerts"
                                    size: 18
                                    color: themeManager.accentColor
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1
                                Label {
                                    text: qsTr("Compose Watch Notification")
                                    font.pixelSize: 16
                                    font.weight: Font.Bold
                                    color: themeManager.textPrimaryColor
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }
                                Label {
                                    text: qsTr("%1 · %2B MTU · %3 · ANS %4")
                                          .arg(appController.activeProtocolLabel)
                                          .arg(appController.mtuSize)
                                          .arg(appController.preferWriteNoResponse ? "WNR" : "WWR")
                                          .arg(appController.hasAlertNotificationService ? "0x1811" : "Off")
                                    font.pixelSize: 11
                                    color: themeManager.textMutedColor
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }
                            }
                        }

                        FitComboBox {
                            id: iconSelector
                            Layout.fillWidth: true
                            textRole: "label"
                            model: root.appIcons
                            currentIndex: 0 // Generic / All Apps (0x80) default
                        }

                        TextField {
                            id: titleInput
                            Layout.fillWidth: true
                            implicitHeight: 42
                            font.pixelSize: 13
                            placeholderText: qsTr("Sender or Title")
                        }

                        TextArea {
                            id: bodyInput
                            Layout.fillWidth: true
                            Layout.preferredHeight: 84
                            font.pixelSize: 13
                            placeholderText: qsTr("Message body...")
                            wrapMode: TextArea.Wrap
                        }

                        FitComboBox {
                            id: formatSelector
                            Layout.fillWidth: true
                            model: appController.notificationFormatLabels
                            currentIndex: appController.notificationFormat
                            onActivated: function(index) {
                                appController.notificationFormat = index
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                spacing: 1
                                Label {
                                    text: qsTr("Write Without Response (0xFEE2)")
                                    font.pixelSize: 13
                                    font.weight: Font.Medium
                                    color: themeManager.textPrimaryColor
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                                Label {
                                    text: qsTr("Recommended for 0xFEE2 (0x41 notifications use Write Without Response)")
                                    font.pixelSize: 11
                                    color: themeManager.textMutedColor
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }
                            FitSwitch {
                                Layout.alignment: Qt.AlignVCenter
                                checked: appController.preferWriteNoResponse
                                onToggled: appController.preferWriteNoResponse = checked
                            }
                        }

                        Label {
                            text: qsTr("%1 / %2 UTF-8 bytes · %3 BLE chunk(s) at %4B MTU")
                                  .arg(appController.utf8ByteLength(titleInput.text, bodyInput.text))
                                  .arg(appController.maxNotificationBytes)
                                  .arg(appController.estimatedChunkCount(titleInput.text, bodyInput.text))
                                  .arg(appController.mtuSize)
                            font.pixelSize: 12
                            color: appController.utf8ByteLength(titleInput.text, bodyInput.text) > appController.maxNotificationBytes
                                   ? "#D97706"
                                   : themeManager.textMutedColor
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            visible: appController.isTestingFormats
                            implicitHeight: testBannerLbl.implicitHeight + 18
                            radius: 10
                            color: themeManager.accentTonalColor
                            border.color: themeManager.accentBorderColor
                            border.width: 1
                            Label {
                                id: testBannerLbl
                                anchors.fill: parent
                                anchors.margins: 9
                                text: appController.formatTestStatus
                                font.pixelSize: 12
                                font.weight: Font.Medium
                                color: themeManager.accentColor
                                wrapMode: Text.WordWrap
                            }
                        }

                        Flow {
                            Layout.fillWidth: true
                            spacing: 10

                            AbstractButton {
                                id: sendNotifBtn
                                padding: 0
                                enabled: appController.isConnected
                                implicitHeight: 44
                                implicitWidth: Math.max(144, sendNotifRow.implicitWidth + 28)
                                onClicked: {
                                    var iconId = root.appIcons[iconSelector.currentIndex].id
                                    appController.sendManualNotification(iconId, titleInput.text, bodyInput.text)
                                }
                                background: Rectangle {
                                    radius: 10
                                    color: sendNotifBtn.pressed ? themeManager.accentPressedColor : themeManager.accentColor
                                    opacity: sendNotifBtn.enabled ? 1.0 : 0.45
                                }
                                contentItem: Item {
                                    Row {
                                        id: sendNotifRow
                                        anchors.centerIn: parent
                                        spacing: 7
                                        FitIcon { anchors.verticalCenter: parent.verticalCenter; name: "alerts"; size: 16; color: "#FFFFFF" }
                                        Label {
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: qsTr("Send to Watch")
                                            font.pixelSize: 14
                                            font.weight: Font.DemiBold
                                            color: "#FFFFFF"
                                        }
                                    }
                                }
                            }

                            AbstractButton {
                                id: quickTestBtn
                                padding: 0
                                enabled: appController.isConnected
                                implicitHeight: 44
                                implicitWidth: Math.max(128, quickTestRow.implicitWidth + 26)
                                onClicked: appController.sendManualNotification(128, "FitLink", "Hi")
                                background: Rectangle {
                                    radius: 10
                                    color: quickTestBtn.pressed ? themeManager.surfaceMutedColor : themeManager.accentTonalColor
                                    border.width: 1
                                    border.color: themeManager.accentBorderColor
                                    opacity: quickTestBtn.enabled ? 1.0 : 0.45
                                }
                                contentItem: Item {
                                    Row {
                                        id: quickTestRow
                                        anchors.centerIn: parent
                                        spacing: 7
                                        FitIcon { anchors.verticalCenter: parent.verticalCenter; name: "alerts"; size: 15; color: themeManager.accentColor }
                                        Label {
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: qsTr("Quick Test")
                                            font.pixelSize: 14
                                            font.weight: Font.DemiBold
                                            color: themeManager.accentColor
                                        }
                                    }
                                }
                            }

                            AbstractButton {
                                id: callAlertBtn
                                padding: 0
                                enabled: appController.isConnected
                                implicitHeight: 44
                                implicitWidth: Math.max(142, callAlertRow.implicitWidth + 26)
                                onClicked: appController.sendManualNotification(0, "FitLink", "Test Call")
                                background: Rectangle {
                                    radius: 10
                                    color: callAlertBtn.pressed
                                           ? (themeManager.effectiveDarkMode ? "#143525" : "#DCFCE7")
                                           : (themeManager.effectiveDarkMode ? "#0F291E" : "#F0FDF4")
                                    border.width: 1
                                    border.color: themeManager.effectiveDarkMode ? "#166534" : "#BBF7D0"
                                    opacity: callAlertBtn.enabled ? 1.0 : 0.45
                                }
                                contentItem: Item {
                                    Row {
                                        id: callAlertRow
                                        anchors.centerIn: parent
                                        spacing: 7
                                        FitIcon { anchors.verticalCenter: parent.verticalCenter; name: "find"; size: 15; color: themeManager.effectiveDarkMode ? "#4ADE80" : "#15803D" }
                                        Label {
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: qsTr("Call Alert (0x00)")
                                            font.pixelSize: 13
                                            font.weight: Font.DemiBold
                                            color: themeManager.effectiveDarkMode ? "#4ADE80" : "#15803D"
                                        }
                                    }
                                }
                            }

                            AbstractButton {
                                id: testAllBtn
                                padding: 0
                                enabled: appController.isConnected || appController.isTestingFormats
                                implicitHeight: 44
                                implicitWidth: Math.max(182, testAllRow.implicitWidth + 26)
                                onClicked: {
                                    if (appController.isTestingFormats) {
                                        appController.stopFormatTest()
                                    } else {
                                        var iconId = root.appIcons[iconSelector.currentIndex].id
                                        appController.testAllNotificationFormats(iconId, titleInput.text, bodyInput.text)
                                    }
                                }
                                background: Rectangle {
                                    radius: 10
                                    color: appController.isTestingFormats
                                           ? (testAllBtn.pressed ? "#FECACA" : (themeManager.effectiveDarkMode ? "#3F1D24" : "#FEE2E2"))
                                           : (testAllBtn.pressed ? themeManager.surfaceMutedColor : themeManager.surfaceSubtleColor)
                                    border.width: 1
                                    border.color: appController.isTestingFormats ? "#FCA5A5" : themeManager.borderStrongColor
                                    opacity: testAllBtn.enabled ? 1.0 : 0.45
                                }
                                contentItem: Item {
                                    Row {
                                        id: testAllRow
                                        anchors.centerIn: parent
                                        spacing: 7
                                        FitIcon {
                                            anchors.verticalCenter: parent.verticalCenter
                                            name: "refresh"
                                            size: 15
                                            color: appController.isTestingFormats ? "#DC2626" : themeManager.textPrimaryColor
                                        }
                                        Label {
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: appController.isTestingFormats
                                                  ? qsTr("Stop Formula Test")
                                                  : qsTr("Test All Formulas (1–%1)").arg(appController.notificationFormatLabels.length)
                                            font.pixelSize: 13
                                            font.weight: Font.DemiBold
                                            color: appController.isTestingFormats ? "#DC2626" : themeManager.textPrimaryColor
                                        }
                                    }
                                }
                            }

                            AbstractButton {
                                id: saveTplBtn
                                padding: 0
                                implicitHeight: 44
                                implicitWidth: Math.max(128, saveTplRow.implicitWidth + 24)
                                onClicked: {
                                    var iconId = root.appIcons[iconSelector.currentIndex].id
                                    appController.saveTemplate(iconId, titleInput.text, bodyInput.text)
                                }
                                background: Rectangle {
                                    radius: 10
                                    color: saveTplBtn.pressed ? themeManager.surfaceMutedColor : themeManager.surfaceColor
                                    border.width: 1
                                    border.color: themeManager.borderStrongColor
                                }
                                contentItem: Item {
                                    Row {
                                        id: saveTplRow
                                        anchors.centerIn: parent
                                        spacing: 6
                                        FitIcon { anchors.verticalCenter: parent.verticalCenter; name: "calendar"; size: 15; color: themeManager.textSecondaryColor }
                                        Label {
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: qsTr("Save Template")
                                            font.pixelSize: 13
                                            font.weight: Font.Medium
                                            color: themeManager.textPrimaryColor
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Live TX/RX Packet Feedback right inside Manual Composer
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: recentNotifLogCol.implicitHeight + 32
                    radius: 14
                    color: themeManager.surfaceColor
                    border.color: themeManager.borderColor
                    border.width: 1

                    ColumnLayout {
                        id: recentNotifLogCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 8

                        Label {
                            text: qsTr("Recent BLE Packets")
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            color: themeManager.textPrimaryColor
                        }

                        Label {
                            visible: appController.packetLogCount === 0
                            text: qsTr("Connect watch and send a test to inspect exact TX/RX hex.")
                            font.pixelSize: 12
                            color: themeManager.textMutedColor
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        Repeater {
                            model: (root.visible && subTabs.currentIndex === 0)
                                   ? appController.recentPacketLog.slice(0, 4)
                                   : []
                            delegate: ColumnLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 2

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    Label {
                                        text: modelData.direction.toUpperCase() + " " + modelData.timestamp
                                        font.pixelSize: 11
                                        font.weight: Font.Bold
                                        font.family: "monospace"
                                        color: modelData.direction === "rx"
                                               ? "#16A34A"
                                               : (modelData.status === "error" ? "#DC2626" : themeManager.accentColor)
                                    }
                                    Label {
                                        text: modelData.actionLabel
                                        font.pixelSize: 12
                                        font.weight: Font.Medium
                                        color: themeManager.textPrimaryColor
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                }
                                Label {
                                    text: modelData.hexPreview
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

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: tplCol.implicitHeight + 36
                    radius: 14
                    color: themeManager.surfaceColor
                    border.color: themeManager.borderColor
                    border.width: 1

                    ColumnLayout {
                        id: tplCol
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 10

                        Label {
                            text: qsTr("Saved Templates")
                            font.pixelSize: 15
                            font.weight: Font.DemiBold
                            color: themeManager.textPrimaryColor
                        }

                        Repeater {
                            model: appController.templates
                            delegate: RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 8

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Label { text: modelData.title; font.weight: Font.Medium; color: themeManager.textPrimaryColor; elide: Text.ElideRight; Layout.fillWidth: true }
                                    Label { text: modelData.body; font.pixelSize: 12; color: themeManager.textMutedColor; elide: Text.ElideRight; Layout.fillWidth: true }
                                }
                                AbstractButton {
                                    padding: 0
                                    enabled: appController.isConnected
                                    implicitHeight: 36
                                    implicitWidth: 64
                                    onClicked: appController.sendManualNotification(modelData.iconId, modelData.title, modelData.body)
                                    background: Rectangle {
                                        radius: 8
                                        color: themeManager.accentTonalColor
                                        opacity: parent.enabled ? 1.0 : 0.45
                                    }
                                    contentItem: Label {
                                        text: qsTr("Send")
                                        font.pixelSize: 13
                                        font.weight: Font.DemiBold
                                        color: themeManager.accentColor
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                                AbstractButton {
                                    padding: 0
                                    implicitHeight: 36
                                    implicitWidth: 68
                                    onClicked: appController.deleteTemplate(modelData.id)
                                    background: Rectangle {
                                        radius: 8
                                        color: themeManager.surfaceSubtleColor
                                        border.width: 1
                                        border.color: themeManager.borderColor
                                    }
                                    contentItem: Label {
                                        text: qsTr("Remove")
                                        font.pixelSize: 12
                                        font.weight: Font.Medium
                                        color: themeManager.textMutedColor
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                            }
                        }
                    }
                }

                Item { Layout.preferredHeight: 24 }
            }
        }

        // TAB 2: Scheduled Alerts
        ScrollView {
            id: schedScroll
            contentWidth: availableWidth
            clip: true

            ColumnLayout {
                width: schedScroll.availableWidth < 540
                       ? schedScroll.availableWidth - 24
                       : Math.min(schedScroll.availableWidth - 48, 860)
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: 20
                spacing: 18

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: schedForm.implicitHeight + 36
                    radius: 14
                    color: themeManager.surfaceColor
                    border.color: themeManager.borderColor
                    border.width: 1

                    ColumnLayout {
                        id: schedForm
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 12

                        Label { text: qsTr("Add Scheduled Alert"); font.pixelSize: 16; font.weight: Font.Bold; color: themeManager.textPrimaryColor }

                        TextField { id: schedTitle; Layout.fillWidth: true; implicitHeight: 42; font.pixelSize: 13; placeholderText: qsTr("Reminder title (e.g. Stretch Break)") }
                        TextField { id: schedBody; Layout.fillWidth: true; implicitHeight: 42; font.pixelSize: 13; placeholderText: qsTr("Reminder message") }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            FitComboBox {
                                id: schedMode
                                Layout.preferredWidth: 120
                                model: ["once", "interval"]
                            }
                            TextField {
                                id: schedTime
                                visible: schedMode.currentText === "once"
                                implicitHeight: 40
                                font.pixelSize: 13
                                placeholderText: "HH:mm"
                                text: "09:00"
                                Layout.fillWidth: true
                            }
                            SpinBox {
                                id: schedInterval
                                visible: schedMode.currentText === "interval"
                                implicitHeight: 40
                                font.pixelSize: 13
                                from: 1
                                to: 720
                                value: 45
                                Layout.fillWidth: true
                            }
                        }

                        AbstractButton {
                            id: addSchedBtn
                            padding: 0
                            implicitHeight: 44
                            implicitWidth: Math.max(150, addSchedRow.implicitWidth + 28)
                            onClicked: {
                                appController.addScheduledAlert(1, schedTitle.text, schedBody.text, schedMode.currentText, schedTime.text, schedInterval.value)
                                schedTitle.text = ""
                                schedBody.text = ""
                            }
                            background: Rectangle {
                                radius: 10
                                color: addSchedBtn.pressed ? themeManager.accentPressedColor : themeManager.accentColor
                            }
                            contentItem: Item {
                                Row {
                                    id: addSchedRow
                                    anchors.centerIn: parent
                                    spacing: 7
                                    FitIcon { anchors.verticalCenter: parent.verticalCenter; name: "calendar"; size: 16; color: "#FFFFFF" }
                                    Label {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: qsTr("Add Schedule")
                                        font.pixelSize: 14
                                        font.weight: Font.DemiBold
                                        color: "#FFFFFF"
                                    }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: schedListCol.implicitHeight + 36
                    radius: 14
                    color: themeManager.surfaceColor
                    border.color: themeManager.borderColor
                    border.width: 1

                    ColumnLayout {
                        id: schedListCol
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 10

                        Label { text: qsTr("Active Schedules"); font.pixelSize: 15; font.weight: Font.DemiBold; color: themeManager.textPrimaryColor }

                        Label {
                            visible: appController.scheduledAlerts.length === 0
                            text: qsTr("No scheduled alerts yet. Create a reminder above to push alerts automatically.")
                            font.pixelSize: 13
                            color: themeManager.textMutedColor
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        Repeater {
                            model: appController.scheduledAlerts
                            delegate: RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 8

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Label { text: modelData.title; font.weight: Font.Medium; color: themeManager.textPrimaryColor; elide: Text.ElideRight; Layout.fillWidth: true }
                                    Label {
                                        text: modelData.mode === "interval"
                                              ? qsTr("Every %1 min · %2").arg(modelData.intervalMinutes).arg(modelData.body)
                                              : qsTr("At %1 · %2").arg(modelData.targetTime).arg(modelData.body)
                                        font.pixelSize: 12
                                        color: themeManager.textMutedColor
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                }

                                FitSwitch {
                                    Layout.alignment: Qt.AlignVCenter
                                    checked: modelData.enabled
                                    onToggled: appController.toggleScheduledAlert(modelData.id, checked)
                                }
                                AbstractButton {
                                    padding: 0
                                    enabled: appController.isConnected
                                    implicitHeight: 36
                                    implicitWidth: 68
                                    onClicked: appController.fireScheduledAlertNow(modelData.id)
                                    background: Rectangle {
                                        radius: 8
                                        color: themeManager.accentTonalColor
                                        opacity: parent.enabled ? 1.0 : 0.45
                                    }
                                    contentItem: Label {
                                        text: qsTr("Send")
                                        font.pixelSize: 13
                                        font.weight: Font.DemiBold
                                        color: themeManager.accentColor
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                                AbstractButton {
                                    padding: 0
                                    implicitHeight: 36
                                    implicitWidth: 64
                                    onClicked: appController.deleteScheduledAlert(modelData.id)
                                    background: Rectangle {
                                        radius: 8
                                        color: themeManager.surfaceSubtleColor
                                        border.width: 1
                                        border.color: themeManager.borderColor
                                    }
                                    contentItem: Label {
                                        text: qsTr("Delete")
                                        font.pixelSize: 12
                                        font.weight: Font.Medium
                                        color: themeManager.textMutedColor
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                            }
                        }
                    }
                }

                Item { Layout.preferredHeight: 24 }
            }
        }

        // TAB 3: OS Notification Mirroring (Linux D-Bus / Android NotificationListenerService)
        ScrollView {
            id: mirrorScroll
            contentWidth: availableWidth
            clip: true

            ColumnLayout {
                width: mirrorScroll.availableWidth < 540
                       ? mirrorScroll.availableWidth - 24
                       : Math.min(mirrorScroll.availableWidth - 48, 860)
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: 20
                spacing: 18

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: mirrorCard.implicitHeight + 36
                    radius: 14
                    color: themeManager.surfaceColor
                    border.color: themeManager.borderColor
                    border.width: 1

                    ColumnLayout {
                        id: mirrorCard
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 14

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                spacing: 2
                                Label { text: qsTr("Mirror System Notifications"); font.pixelSize: 15; font.weight: Font.Bold; color: themeManager.textPrimaryColor; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                Label { text: appController.osBridgePlatform; font.pixelSize: 12; color: themeManager.textMutedColor; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                            }
                            FitSwitch {
                                Layout.alignment: Qt.AlignVCenter
                                checked: appController.osMirroringEnabled
                                enabled: appController.osBridgeAvailable
                                onToggled: appController.osMirroringEnabled = checked
                            }
                        }

                        ColumnLayout {
                            visible: appController.osBridgeAvailable && !appController.osBridgeHasPermission
                            Layout.fillWidth: true
                            spacing: 10
                            Label {
                                text: qsTr("Notification access permission is required on Android to mirror system alerts.")
                                color: "#D97706"
                                font.pixelSize: 13
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 10
                                AbstractButton {
                                    padding: 0
                                    implicitHeight: 42
                                    implicitWidth: 148
                                    onClicked: appController.openOsNotificationSettings()
                                    background: Rectangle { radius: 10; color: "#D97706" }
                                    contentItem: Label {
                                        text: qsTr("Open Settings")
                                        font.pixelSize: 13
                                        font.weight: Font.DemiBold
                                        color: "#FFFFFF"
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                                AbstractButton {
                                    padding: 0
                                    implicitHeight: 42
                                    implicitWidth: 112
                                    onClicked: appController.refreshOsNotificationPermission()
                                    background: Rectangle { radius: 10; color: themeManager.surfaceSubtleColor; border.width: 1; border.color: themeManager.borderStrongColor }
                                    contentItem: Label {
                                        text: qsTr("Recheck")
                                        font.pixelSize: 13
                                        font.weight: Font.Medium
                                        color: themeManager.textPrimaryColor
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: filterCol.implicitHeight + 36
                    radius: 14
                    color: themeManager.surfaceColor
                    border.color: themeManager.borderColor
                    border.width: 1

                    ColumnLayout {
                        id: filterCol
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 10

                        Label {
                            text: qsTr("Per-App Mirroring Filters")
                            font.pixelSize: 15
                            font.weight: Font.DemiBold
                            color: themeManager.textPrimaryColor
                        }

                        Repeater {
                            model: appController.appFilters
                            delegate: RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                Label {
                                    text: modelData.displayName
                                    font.pixelSize: 13
                                    color: themeManager.textPrimaryColor
                                    Layout.fillWidth: true
                                }
                                FitSwitch {
                                    Layout.alignment: Qt.AlignVCenter
                                    checked: modelData.enabled
                                    onToggled: appController.toggleAppFilter(modelData.appId, checked)
                                }
                            }
                        }
                    }
                }

                Item { Layout.preferredHeight: 24 }
            }
        }
    }
}
