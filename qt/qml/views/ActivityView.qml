import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: root
    contentWidth: availableWidth
    clip: true
    readonly property bool isNarrow: root.availableWidth < 560

    readonly property var weeklyDays: appController.weeklyActivity

    property int selectedDayIndex: {
        var list = root.weeklyDays
        for (var i = 0; i < list.length; ++i) {
            if (list[i].isToday) return i
        }
        return 0
    }

    property bool showHistory: false
    property bool monthlyCellsDirty: true
    property int historyYear: appController.currentYear()
    property int historyMonth: appController.currentMonth()
    property string selectedHistoryDateKey: ""
    property var monthlyCells: []

    function refreshMonthlyCells() {
        monthlyCellsDirty = false
        var list = appController.monthlyActivity(historyYear, historyMonth)
        monthlyCells = list
        // Keep selection valid within the displayed month
        var found = false
        for (var i = 0; i < list.length; ++i) {
            if (!list[i].isPadding && list[i].dateKey === selectedHistoryDateKey) {
                found = true
                break
            }
        }
        if (!found) {
            var fallback = ""
            for (var j = 0; j < list.length; ++j) {
                if (!list[j].isPadding && list[j].isToday) {
                    fallback = list[j].dateKey
                    break
                }
            }
            if (fallback === "") {
                for (var k = list.length - 1; k >= 0; --k) {
                    if (!list[k].isPadding && list[k].hasData) {
                        fallback = list[k].dateKey
                        break
                    }
                }
            }
            if (fallback === "") {
                for (var m = 0; m < list.length; ++m) {
                    if (!list[m].isPadding) {
                        fallback = list[m].dateKey
                        break
                    }
                }
            }
            selectedHistoryDateKey = fallback
        }
    }

    function isAtCurrentMonth() {
        return historyYear === appController.currentYear() && historyMonth === appController.currentMonth()
    }

    function isAtOldestMonth() {
        var curTotal = appController.currentYear() * 12 + (appController.currentMonth() - 1)
        var histTotal = historyYear * 12 + (historyMonth - 1)
        return histTotal <= (curTotal - 11)
    }

    function stepHistoryMonth(delta) {
        if (delta > 0 && isAtCurrentMonth()) return
        if (delta < 0 && isAtOldestMonth()) return
        var total = historyYear * 12 + (historyMonth - 1) + delta
        historyYear = Math.floor(total / 12)
        historyMonth = (total % 12) + 1
        selectedHistoryDateKey = ""
        refreshMonthlyCells()
    }

    function openHistoryView() {
        historyYear = appController.currentYear()
        historyMonth = appController.currentMonth()
        var currentSelected = selectedDayData()
        selectedHistoryDateKey = currentSelected && currentSelected.dateKey ? currentSelected.dateKey : ""
        refreshMonthlyCells()
        showHistory = true
    }

    function selectedHistoryCellData() {
        var list = monthlyCells
        for (var i = 0; i < list.length; ++i) {
            if (!list[i].isPadding && list[i].dateKey === selectedHistoryDateKey) {
                return list[i]
            }
        }
        for (var j = 0; j < list.length; ++j) {
            if (!list[j].isPadding) return list[j]
        }
        return { dayFull: "", dateLabel: "", isToday: false, isFuture: false, hasData: false, steps: 0, distanceMeters: 0, goalPercent: 0, metGoal: false }
    }

    function monthlySummaryText() {
        var list = monthlyCells
        var totalSteps = 0
        var activeDays = 0
        for (var i = 0; i < list.length; ++i) {
            if (!list[i].isPadding && list[i].hasData) {
                totalSteps += list[i].steps
                activeDays += 1
            }
        }
        return qsTr("%1 steps · %2d").arg(totalSteps.toLocaleString()).arg(activeDays)
    }

    Connections {
        target: appController
        function onActivityChanged() {
            if (root.showHistory) {
                root.refreshMonthlyCells()
            } else {
                root.monthlyCellsDirty = true
            }
        }
    }

    function maxChartMeters() {
        var list = root.weeklyDays
        var maxVal = Math.max(appController.dailyDistanceGoalMeters * 1.15, 1000)
        for (var i = 0; i < list.length; ++i) {
            if (list[i].distanceMeters > maxVal) {
                maxVal = list[i].distanceMeters * 1.12
            }
        }
        return maxVal
    }

    function weeklyTotalMeters() {
        var list = root.weeklyDays
        var sum = 0
        for (var i = 0; i < list.length; ++i) {
            sum += list[i].distanceMeters
        }
        return sum
    }

    function goalDaysCount() {
        var list = root.weeklyDays
        var count = 0
        for (var i = 0; i < list.length; ++i) {
            if (list[i].distanceMeters >= appController.dailyDistanceGoalMeters && list[i].hasData) {
                count += 1
            }
        }
        return count
    }

    function selectedDayData() {
        var list = root.weeklyDays
        if (!list || list.length === 0) {
            return { dayFull: "Today", dateLabel: "", isToday: true, steps: 0, distanceMeters: 0, hasData: false }
        }
        var idx = Math.max(0, Math.min(selectedDayIndex, list.length - 1))
        return list[idx]
    }

    function hrStatsText() {
        var samples = appController.heartRateSamples
        if (!samples || samples.length === 0) {
            return qsTr("No heart rate samples synced yet")
        }
        var minV = samples[0], maxV = samples[0], sum = 0
        for (var i = 0; i < samples.length; ++i) {
            if (samples[i] < minV) minV = samples[i]
            if (samples[i] > maxV) maxV = samples[i]
            sum += samples[i]
        }
        var avg = Math.round(sum / samples.length)
        return qsTr("Min %1 bpm · Avg %2 bpm · Max %3 bpm").arg(minV).arg(avg).arg(maxV)
    }

    function hrZoneText() {
        var bpm = appController.latestHeartRate
        if (bpm < 0) return qsTr("Awaiting reading")
        if (bpm < 60) return qsTr("Low resting")
        if (bpm <= 100) return qsTr("Normal resting")
        return qsTr("Elevated")
    }

    function spo2StatsText() {
        var samples = appController.spo2Samples
        if (!samples || samples.length === 0) {
            return qsTr("No SpO2 samples synced yet")
        }
        var minV = samples[0], maxV = samples[0], sum = 0
        for (var i = 0; i < samples.length; ++i) {
            if (samples[i] < minV) minV = samples[i]
            if (samples[i] > maxV) maxV = samples[i]
            sum += samples[i]
        }
        var avg = Math.round(sum / samples.length)
        return qsTr("Min %1% · Avg %2% · Max %3%").arg(minV).arg(avg).arg(maxV)
    }

    function spo2StatusText() {
        var val = appController.latestSpo2
        if (val < 0) return qsTr("Awaiting reading")
        if (val >= 95) return qsTr("Normal (95–100%)")
        if (val >= 90) return qsTr("Borderline (90–94%)")
        return qsTr("Low (< 90%)")
    }

    function bpStatsText() {
        var samples = appController.bloodPressureSamples
        if (!samples || samples.length === 0) {
            return qsTr("No blood pressure samples yet")
        }
        var sumSys = 0, sumDia = 0
        for (var i = 0; i < samples.length; ++i) {
            sumSys += Number(samples[i].systolic)
            sumDia += Number(samples[i].diastolic)
        }
        var avgSys = Math.round(sumSys / samples.length)
        var avgDia = Math.round(sumDia / samples.length)
        return qsTr("Avg %1/%2 mmHg · %3 readings").arg(avgSys).arg(avgDia).arg(samples.length)
    }

    function bpStatusText() {
        var sys = appController.latestSystolic
        var dia = appController.latestDiastolic
        if (sys <= 0 || dia <= 0) return qsTr("Awaiting reading")
        if (sys < 120 && dia < 80) return qsTr("Normal")
        if (sys < 130 && dia < 80) return qsTr("Elevated")
        return qsTr("High")
    }

    ColumnLayout {
        width: root.isNarrow ? root.availableWidth - 24 : Math.min(root.availableWidth - 48, 960)
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 20
        spacing: 18

        // 1. Top Activity Summary Card (2x2 Grid + km/mi toggle + Refresh)
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: topCardCol.implicitHeight
            radius: 14
            color: themeManager.surfaceColor
            border.color: themeManager.borderColor
            border.width: 1
            clip: true

            ColumnLayout {
                id: topCardCol
                anchors.left: parent.left
                anchors.right: parent.right
                spacing: 0

                // Responsive header strip (stacks cleanly on phones so Refresh & km/mi stay full-size)
                GridLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 14
                    Layout.bottomMargin: 14
                    columns: root.isNarrow ? 1 : 2
                    columnSpacing: 12
                    rowSpacing: 12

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
                                name: "activity"
                                size: 18
                                color: themeManager.accentColor
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Label {
                                text: qsTr("Daily Activity")
                                font.pixelSize: 16
                                font.weight: Font.Bold
                                color: themeManager.textPrimaryColor
                            }
                            Label {
                                text: appController.lastActivitySyncText
                                font.pixelSize: 12
                                color: themeManager.textMutedColor
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: root.isNarrow
                        Layout.alignment: root.isNarrow ? Qt.AlignLeft : Qt.AlignRight
                        spacing: 10

                        // Touch-friendly segmented km / mi toggle
                        Rectangle {
                            radius: 10
                            color: themeManager.surfaceMutedColor
                            implicitHeight: 42
                            implicitWidth: unitRow.implicitWidth + 8

                            RowLayout {
                                id: unitRow
                                anchors.centerIn: parent
                                spacing: 4

                                AbstractButton {
                                    padding: 0
                                    implicitHeight: 34
                                    implicitWidth: 48
                                    onClicked: appController.distanceUnit = "km"
                                    background: Rectangle {
                                        radius: 8
                                        color: appController.distanceUnit === "km" ? themeManager.surfaceColor : "transparent"
                                    }
                                    contentItem: Label {
                                        text: "km"
                                        font.pixelSize: 13
                                        font.weight: Font.DemiBold
                                        color: appController.distanceUnit === "km" ? themeManager.accentColor : themeManager.textMutedColor
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }

                                AbstractButton {
                                    padding: 0
                                    implicitHeight: 34
                                    implicitWidth: 48
                                    onClicked: appController.distanceUnit = "mi"
                                    background: Rectangle {
                                        radius: 8
                                        color: appController.distanceUnit === "mi" ? themeManager.surfaceColor : "transparent"
                                    }
                                    contentItem: Label {
                                        text: "mi"
                                        font.pixelSize: 13
                                        font.weight: Font.DemiBold
                                        color: appController.distanceUnit === "mi" ? themeManager.accentColor : themeManager.textMutedColor
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                            }
                        }

                        Item {
                            visible: root.isNarrow
                            Layout.fillWidth: true
                        }

                        AbstractButton {
                            id: refreshActivityBtn
                            padding: 0
                            enabled: appController.isConnected && !appController.isSyncingActivity
                            implicitHeight: 42
                            implicitWidth: Math.max(122, refreshActivityRow.implicitWidth + 28)
                            onClicked: appController.refreshActivity()
                            background: Rectangle {
                                radius: 10
                                color: refreshActivityBtn.pressed ? themeManager.accentPressedColor : themeManager.accentColor
                                opacity: refreshActivityBtn.enabled ? 1.0 : 0.45
                            }
                            contentItem: Item {
                                Row {
                                    id: refreshActivityRow
                                    anchors.centerIn: parent
                                    spacing: 7
                                    FitIcon {
                                        anchors.verticalCenter: parent.verticalCenter
                                        name: "refresh"
                                        size: 16
                                        color: "#FFFFFF"
                                    }
                                    Label {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: appController.isSyncingActivity ? qsTr("Syncing...") : qsTr("Refresh")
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
                    height: 1
                    color: themeManager.borderColor
                }

                // Compact 2x2 Metrics Grid
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 0
                    rowSpacing: 0

                    // Row 1, Col 1: Distance Walked
                    Item {
                        Layout.fillWidth: true
                        implicitHeight: distCol.implicitHeight + 24

                        ColumnLayout {
                            id: distCol
                            anchors.fill: parent
                            anchors.margins: 12
                            anchors.leftMargin: 16
                            anchors.rightMargin: 16
                            spacing: 2

                            RowLayout {
                                spacing: 6
                                FitIcon { name: "distance"; size: 15; color: themeManager.accentColor }
                                Label {
                                    text: qsTr("Distance Walked")
                                    font.pixelSize: 12
                                    font.weight: Font.Medium
                                    color: themeManager.textMutedColor
                                }
                            }
                            Label {
                                text: appController.todayDistanceMeters >= 0
                                      ? appController.formatDistanceWithUnit(appController.todayDistanceMeters)
                                      : qsTr("-- %1").arg(appController.distanceUnit)
                                font.pixelSize: 20
                                font.weight: Font.Bold
                                color: themeManager.textPrimaryColor
                            }
                            Label {
                                text: appController.todayDistanceMeters >= 0
                                      ? qsTr("%1% of %2 goal")
                                            .arg(Math.round((appController.todayDistanceMeters / Math.max(1, appController.dailyDistanceGoalMeters)) * 100))
                                            .arg(appController.formatDistanceWithUnit(appController.dailyDistanceGoalMeters))
                                      : qsTr("Goal %1").arg(appController.formatDistanceWithUnit(appController.dailyDistanceGoalMeters))
                                font.pixelSize: 11
                                color: appController.todayDistanceMeters >= appController.dailyDistanceGoalMeters ? "#16A34A" : themeManager.textMutedColor
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        Rectangle { anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 1; color: themeManager.borderColor }
                        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 1; color: themeManager.borderColor }
                    }

                    // Row 1, Col 2: Steps Taken
                    Item {
                        Layout.fillWidth: true
                        implicitHeight: stepsCol.implicitHeight + 24

                        ColumnLayout {
                            id: stepsCol
                            anchors.fill: parent
                            anchors.margins: 12
                            anchors.leftMargin: 16
                            anchors.rightMargin: 16
                            spacing: 2

                            RowLayout {
                                spacing: 6
                                FitIcon { name: "steps"; size: 15; color: themeManager.accentColor }
                                Label {
                                    text: qsTr("Steps Taken")
                                    font.pixelSize: 12
                                    font.weight: Font.Medium
                                    color: themeManager.textMutedColor
                                }
                            }
                            Label {
                                text: appController.todaySteps >= 0 ? appController.todaySteps.toLocaleString() : "--"
                                font.pixelSize: 20
                                font.weight: Font.Bold
                                color: themeManager.textPrimaryColor
                            }
                            Label {
                                text: appController.todaySteps >= 0
                                      ? qsTr("Today via 0xFEEA")
                                      : qsTr("Awaiting sync")
                                font.pixelSize: 11
                                color: themeManager.textMutedColor
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 1; color: themeManager.borderColor }
                    }

                    // Row 2, Col 1: Heart Rate
                    Item {
                        Layout.fillWidth: true
                        implicitHeight: hrSummaryCol.implicitHeight + 24

                        ColumnLayout {
                            id: hrSummaryCol
                            anchors.fill: parent
                            anchors.margins: 12
                            anchors.leftMargin: 16
                            anchors.rightMargin: 16
                            spacing: 2

                            RowLayout {
                                spacing: 6
                                FitIcon { name: "heart"; size: 15; color: "#DC2626" }
                                Label {
                                    text: qsTr("Heart Rate")
                                    font.pixelSize: 12
                                    font.weight: Font.Medium
                                    color: themeManager.textMutedColor
                                }
                            }
                            Label {
                                text: appController.latestHeartRate > 0
                                      ? qsTr("%1 bpm").arg(appController.latestHeartRate)
                                      : qsTr("-- bpm")
                                font.pixelSize: 20
                                font.weight: Font.Bold
                                color: themeManager.textPrimaryColor
                            }
                            Label {
                                text: root.hrZoneText() + " · " + appController.heartRateUpdatedAt
                                font.pixelSize: 11
                                color: appController.latestHeartRate > 100 ? "#D97706" : (appController.latestHeartRate >= 60 ? "#16A34A" : themeManager.textMutedColor)
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        Rectangle { anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 1; color: themeManager.borderColor }
                    }

                    // Row 2, Col 2: SpO2
                    Item {
                        Layout.fillWidth: true
                        implicitHeight: spo2SummaryCol.implicitHeight + 24

                        ColumnLayout {
                            id: spo2SummaryCol
                            anchors.fill: parent
                            anchors.margins: 12
                            anchors.leftMargin: 16
                            anchors.rightMargin: 16
                            spacing: 2

                            RowLayout {
                                spacing: 6
                                FitIcon { name: "droplet"; size: 15; color: "#16A34A" }
                                Label {
                                    text: qsTr("SpO2")
                                    font.pixelSize: 12
                                    font.weight: Font.Medium
                                    color: themeManager.textMutedColor
                                }
                            }
                            Label {
                                text: appController.latestSpo2 > 0
                                      ? qsTr("%1%").arg(appController.latestSpo2)
                                      : qsTr("--%")
                                font.pixelSize: 20
                                font.weight: Font.Bold
                                color: themeManager.textPrimaryColor
                            }
                            Label {
                                text: root.spo2StatusText() + " · " + appController.spo2UpdatedAt
                                font.pixelSize: 11
                                color: appController.latestSpo2 >= 95 ? "#16A34A" : (appController.latestSpo2 >= 90 ? "#D97706" : (appController.latestSpo2 > 0 ? "#DC2626" : themeManager.textMutedColor))
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }
                    }
                }
            }
        }

        // 2. Dual-Page Sliding Card: Mon–Sun Weekly Distance <-> Monthly Step History Calendar
        Rectangle {
            id: stepsDualCard
            Layout.fillWidth: true
            implicitHeight: Math.max(chartCardCol.implicitHeight, historyCardCol.implicitHeight) + 40
            radius: 14
            clip: true
            color: themeManager.surfaceColor
            border.color: themeManager.borderColor
            border.width: 1

            // PAGE 0: Weekly Distance Bar Chart (Mon–Sun)
            Item {
                id: weeklyPage
                width: stepsDualCard.width
                height: stepsDualCard.height
                x: root.showHistory ? -stepsDualCard.width : 0
                opacity: root.showHistory ? 0.0 : 1.0
                enabled: !root.showHistory

                Behavior on x { NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }
                Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

                ColumnLayout {
                    id: chartCardCol
                    anchors.fill: parent
                    anchors.margins: 20
                    spacing: 16

                    // Header row matching Heart Rate & SpO2 cards (icon + title on left, primary button on far top-right)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Rectangle {
                            width: 38
                            height: 38
                            radius: 10
                            color: themeManager.accentTonalColor
                            FitIcon {
                                anchors.centerIn: parent
                                name: "distance"
                                size: 20
                                color: themeManager.accentColor
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Label {
                                text: qsTr("Weekly Distance")
                                font.pixelSize: 16
                                font.weight: Font.Bold
                                color: themeManager.textPrimaryColor
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                            Label {
                                text: qsTr("Total %1 · %2 of 7 goal days")
                                      .arg(appController.formatDistanceWithUnit(root.weeklyTotalMeters()))
                                      .arg(root.goalDaysCount())
                                font.pixelSize: 12
                                color: themeManager.textMutedColor
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                        }

                        // History Button (slides in the Monthly Step Calendar page)
                        AbstractButton {
                            id: openHistoryBtn
                            padding: 0
                            hoverEnabled: true
                            implicitHeight: 42
                            implicitWidth: Math.max(114, historyBtnRow.implicitWidth + 28)
                            onClicked: root.openHistoryView()
                            background: Rectangle {
                                radius: 10
                                color: openHistoryBtn.pressed ? themeManager.accentPressedColor : themeManager.accentColor
                            }
                            contentItem: Item {
                                Row {
                                    id: historyBtnRow
                                    anchors.centerIn: parent
                                    spacing: 7
                                    FitIcon {
                                        anchors.verticalCenter: parent.verticalCenter
                                        name: "calendar"
                                        size: 16
                                        color: "#FFFFFF"
                                    }
                                    Label {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: qsTr("History")
                                        font.pixelSize: 14
                                        font.weight: Font.DemiBold
                                        color: "#FFFFFF"
                                    }
                                }
                            }
                        }
                    }

                    // Touch-friendly Daily goal stepper control
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Item { Layout.fillWidth: true }
                        Label {
                            text: qsTr("Daily goal:")
                            font.pixelSize: 13
                            color: themeManager.textMutedColor
                        }
                        AbstractButton {
                            id: goalMinusBtn
                            padding: 0
                            implicitWidth: 38
                            implicitHeight: 38
                            onClicked: appController.dailyDistanceGoalMeters = Math.max(1000, appController.dailyDistanceGoalMeters - 500)
                            background: Rectangle {
                                radius: 10
                                color: goalMinusBtn.pressed ? themeManager.surfaceMutedColor : themeManager.surfaceSubtleColor
                                border.width: 1
                                border.color: themeManager.borderStrongColor
                            }
                            contentItem: Label {
                                text: "-"
                                font.pixelSize: 18
                                font.weight: Font.Bold
                                color: themeManager.textPrimaryColor
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                        Label {
                            text: appController.formatDistanceWithUnit(appController.dailyDistanceGoalMeters)
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            color: themeManager.textPrimaryColor
                        }
                        AbstractButton {
                            id: goalPlusBtn
                            padding: 0
                            implicitWidth: 38
                            implicitHeight: 38
                            onClicked: appController.dailyDistanceGoalMeters = Math.min(50000, appController.dailyDistanceGoalMeters + 500)
                            background: Rectangle {
                                radius: 10
                                color: goalPlusBtn.pressed ? themeManager.surfaceMutedColor : themeManager.surfaceSubtleColor
                                border.width: 1
                                border.color: themeManager.borderStrongColor
                            }
                            contentItem: Label {
                                text: "+"
                                font.pixelSize: 18
                                font.weight: Font.Bold
                                color: themeManager.textPrimaryColor
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }

                // 7-day bar plot area with goal reference line
                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 200

                    readonly property real plotHeight: 142
                    readonly property real maxMeters: root.maxChartMeters()
                    readonly property real goalRatio: Math.min(1.0, appController.dailyDistanceGoalMeters / Math.max(1, maxMeters))

                    // Goal reference line
                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        y: 22 + (parent.plotHeight * (1.0 - parent.goalRatio))
                        height: 1
                        color: themeManager.borderStrongColor
                    }

                    Label {
                        anchors.right: parent.right
                        y: 6 + (parent.plotHeight * (1.0 - parent.goalRatio))
                        text: qsTr("Goal %1").arg(appController.formatDistanceWithUnit(appController.dailyDistanceGoalMeters))
                        font.pixelSize: 11
                        color: themeManager.textMutedColor
                    }

                    RowLayout {
                        anchors.fill: parent
                        spacing: 8

                        Repeater {
                            model: root.weeklyDays
                            delegate: Item {
                                required property int index
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.fillHeight: true

                                readonly property bool isSelected: index === root.selectedDayIndex
                                readonly property bool metGoal: modelData.hasData && modelData.distanceMeters >= appController.dailyDistanceGoalMeters
                                readonly property real barRatio: Math.min(1.0, modelData.distanceMeters / Math.max(1, root.maxChartMeters()))

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.selectedDayIndex = index
                                }

                                ColumnLayout {
                                    anchors.fill: parent
                                    spacing: 6

                                    // Value label above bar
                                    Label {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: modelData.hasData ? appController.formatDistance(modelData.distanceMeters) : "0"
                                        font.pixelSize: 11
                                        font.weight: isSelected ? Font.Bold : Font.Medium
                                        color: isSelected ? themeManager.accentColor : themeManager.textMutedColor
                                    }

                                    // Bar track
                                    Item {
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true

                                        Rectangle {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            anchors.bottom: parent.bottom
                                            width: Math.min(parent.width - 8, 42)
                                            height: Math.max(6, parent.height * barRatio)
                                            radius: 6
                                            color: isSelected
                                                   ? themeManager.accentColor
                                                   : (metGoal ? themeManager.accentBorderColor : (modelData.hasData ? themeManager.borderStrongColor : themeManager.borderColor))

                                            Behavior on color { ColorAnimation { duration: 150 } }
                                        }
                                    }

                                    // Weekday label
                                    Label {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: modelData.dayShort
                                        font.pixelSize: 12
                                        font.weight: (isSelected || modelData.isToday) ? Font.Bold : Font.Normal
                                        color: isSelected ? themeManager.accentColor : (modelData.isToday ? themeManager.textPrimaryColor : themeManager.textMutedColor)
                                    }
                                }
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

                // Selected Day Detail Footer
                GridLayout {
                    id: selectedDayFooter
                    Layout.fillWidth: true
                    columns: root.isNarrow ? 1 : 2
                    columnSpacing: 16
                    rowSpacing: 4
                    property var day: root.selectedDayData()

                    Label {
                        text: selectedDayFooter.day.isToday
                              ? qsTr("%1 (%2 · Today)").arg(selectedDayFooter.day.dayFull).arg(selectedDayFooter.day.dateLabel)
                              : qsTr("%1 (%2)").arg(selectedDayFooter.day.dayFull).arg(selectedDayFooter.day.dateLabel)
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: themeManager.textPrimaryColor
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        elide: Text.ElideRight
                    }

                    RowLayout {
                        Layout.fillWidth: root.isNarrow
                        Layout.alignment: root.isNarrow ? Qt.AlignLeft : Qt.AlignRight
                        spacing: 12

                        Label {
                            text: selectedDayFooter.day.hasData
                                  ? qsTr("%1 · %2 steps")
                                        .arg(appController.formatDistanceWithUnit(selectedDayFooter.day.distanceMeters))
                                        .arg(selectedDayFooter.day.steps.toLocaleString())
                                  : qsTr("No synced distance")
                            font.pixelSize: 13
                            font.weight: Font.Medium
                            color: themeManager.textPrimaryColor
                        }

                        Item {
                            visible: root.isNarrow
                            Layout.fillWidth: true
                        }

                        Label {
                            readonly property int pct: Math.round((selectedDayFooter.day.distanceMeters / Math.max(1, appController.dailyDistanceGoalMeters)) * 100)
                            text: !selectedDayFooter.day.hasData
                                  ? qsTr("0% of goal")
                                  : (selectedDayFooter.day.distanceMeters >= appController.dailyDistanceGoalMeters
                                     ? qsTr("Goal reached (%1%)").arg(pct)
                                     : qsTr("%1 to goal").arg(appController.formatDistanceWithUnit(appController.dailyDistanceGoalMeters - selectedDayFooter.day.distanceMeters)))
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: (selectedDayFooter.day.hasData && selectedDayFooter.day.distanceMeters >= appController.dailyDistanceGoalMeters) ? "#16A34A" : themeManager.textMutedColor
                        }
                    }
                }
            }
            }

            // PAGE 1: Monthly Step History Calendar (Slides in inside the exact same card footprint)
            Item {
                id: historyPage
                width: stepsDualCard.width
                height: stepsDualCard.height
                x: root.showHistory ? 0 : stepsDualCard.width
                opacity: root.showHistory ? 1.0 : 0.0
                enabled: root.showHistory

                Behavior on x { NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }
                Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

                ColumnLayout {
                    id: historyCardCol
                    anchors.fill: parent
                    anchors.margins: 20
                    spacing: 12

                    // Top Bar: [Back]   [ < ] Month Year [ > ]
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        AbstractButton {
                            id: historyBackBtn
                            padding: 0
                            hoverEnabled: true
                            implicitWidth: 38
                            implicitHeight: 38
                            onClicked: root.showHistory = false
                            background: Rectangle {
                                radius: 10
                                color: historyBackBtn.pressed
                                       ? themeManager.surfaceMutedColor
                                       : (historyBackBtn.hovered ? themeManager.surfaceMutedColor : themeManager.surfaceSubtleColor)
                                border.width: 1
                                border.color: themeManager.borderStrongColor
                            }
                            contentItem: Item {
                                FitIcon {
                                    anchors.centerIn: parent
                                    name: "arrowLeft"
                                    size: 16
                                    color: themeManager.textPrimaryColor
                                }
                            }
                        }

                        Item { Layout.fillWidth: true }

                        AbstractButton {
                            id: prevMonthBtn
                            padding: 0
                            hoverEnabled: true
                            enabled: !root.isAtOldestMonth()
                            opacity: enabled ? 1.0 : 0.35
                            implicitWidth: 36
                            implicitHeight: 36
                            onClicked: root.stepHistoryMonth(-1)
                            background: Rectangle {
                                radius: 10
                                color: prevMonthBtn.pressed
                                       ? themeManager.surfaceMutedColor
                                       : (prevMonthBtn.hovered ? themeManager.surfaceMutedColor : themeManager.surfaceSubtleColor)
                                border.width: 1
                                border.color: themeManager.borderStrongColor
                            }
                            contentItem: Item {
                                FitIcon {
                                    anchors.centerIn: parent
                                    name: "chevronLeft"
                                    size: 16
                                    color: themeManager.textPrimaryColor
                                }
                            }
                        }

                        ColumnLayout {
                            spacing: 1
                            Layout.minimumWidth: root.isNarrow ? 120 : 148
                            Label {
                                Layout.alignment: Qt.AlignHCenter
                                text: appController.monthTitle(root.historyYear, root.historyMonth)
                                font.pixelSize: root.isNarrow ? 14 : 15
                                font.weight: Font.Bold
                                color: themeManager.textPrimaryColor
                            }
                            Label {
                                Layout.alignment: Qt.AlignHCenter
                                text: root.monthlySummaryText()
                                font.pixelSize: 11
                                color: themeManager.textMutedColor
                            }
                        }

                        AbstractButton {
                            id: nextMonthBtn
                            padding: 0
                            hoverEnabled: true
                            enabled: !root.isAtCurrentMonth()
                            opacity: enabled ? 1.0 : 0.35
                            implicitWidth: 36
                            implicitHeight: 36
                            onClicked: root.stepHistoryMonth(1)
                            background: Rectangle {
                                radius: 10
                                color: nextMonthBtn.pressed
                                       ? themeManager.surfaceMutedColor
                                       : (nextMonthBtn.hovered ? themeManager.surfaceMutedColor : themeManager.surfaceSubtleColor)
                                border.width: 1
                                border.color: themeManager.borderStrongColor
                            }
                            contentItem: Item {
                                FitIcon {
                                    anchors.centerIn: parent
                                    name: "chevronRight"
                                    size: 16
                                    color: themeManager.textPrimaryColor
                                }
                            }
                        }

                        Item { Layout.fillWidth: true }

                        // Right spacer matching Back button width so Month + Arrows stay dead-center
                        Item {
                            implicitWidth: 38
                            implicitHeight: 38
                        }
                    }

                    // Weekday Header Row (Mon–Sun)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: root.isNarrow ? 2 : 6

                        Repeater {
                            model: [qsTr("Mon"), qsTr("Tue"), qsTr("Wed"), qsTr("Thu"), qsTr("Fri"), qsTr("Sat"), qsTr("Sun")]
                            delegate: Label {
                                required property string modelData
                                Layout.fillWidth: true
                                text: modelData
                                horizontalAlignment: Text.AlignHCenter
                                font.pixelSize: 11
                                font.weight: Font.Medium
                                color: themeManager.textMutedColor
                            }
                        }
                    }

                    // Monthly Calendar Grid: Every Date with Small Progress Ring & Steps Inside
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 7
                        columnSpacing: root.isNarrow ? 2 : 6
                        rowSpacing: root.isNarrow ? 4 : 6

                        Repeater {
                            model: root.monthlyCells
                            delegate: Item {
                                id: dayCell
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.preferredHeight: root.isNarrow ? 54 : 58

                                readonly property bool isPad: modelData.isPadding === true
                                readonly property bool isSelected: !isPad && modelData.dateKey === root.selectedHistoryDateKey
                                readonly property bool hasData: !isPad && modelData.hasData === true
                                readonly property bool metGoal: !isPad && modelData.metGoal === true
                                readonly property bool isToday: !isPad && modelData.isToday === true
                                readonly property bool isFuture: !isPad && modelData.isFuture === true
                                readonly property real progressVal: isPad ? 0.0 : modelData.goalProgress

                                Rectangle {
                                    anchors.fill: parent
                                    visible: !dayCell.isPad
                                    radius: 10
                                    color: dayCell.isSelected ? themeManager.accentTonalColor : "transparent"
                                    opacity: dayCell.isFuture ? 0.42 : 1.0

                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: root.selectedHistoryDateKey = dayCell.modelData.dateKey
                                    }

                                    Column {
                                        anchors.centerIn: parent
                                        spacing: 3

                                        Item {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            width: root.isNarrow ? 34 : 38
                                            height: root.isNarrow ? 34 : 38

                                            Canvas {
                                                id: ringCanvas
                                                anchors.fill: parent
                                                antialiasing: true
                                                renderStrategy: Canvas.Cooperative

                                                property real progress: dayCell.progressVal
                                                property color trackColor: themeManager.borderStrongColor
                                                property color strokeColor: dayCell.metGoal
                                                                            ? "#16A34A"
                                                                            : (dayCell.hasData ? themeManager.accentColor : "transparent")
                                                property bool active: dayCell.hasData

                                                onProgressChanged: requestPaint()
                                                onTrackColorChanged: requestPaint()
                                                onStrokeColorChanged: requestPaint()
                                                onActiveChanged: requestPaint()
                                                onWidthChanged: requestPaint()
                                                onVisibleChanged: if (visible) requestPaint()

                                                onPaint: {
                                                    var ctx = getContext("2d")
                                                    if (!ctx) return
                                                    ctx.reset()
                                                    ctx.clearRect(0, 0, width, height)

                                                    var cx = width / 2.0
                                                    var cy = height / 2.0
                                                    var lw = 2.8
                                                    var r = Math.min(cx, cy) - lw

                                                    // Track ring
                                                    ctx.beginPath()
                                                    ctx.arc(cx, cy, r, 0, Math.PI * 2)
                                                    ctx.strokeStyle = trackColor
                                                    ctx.globalAlpha = active ? 0.35 : 0.45
                                                    ctx.lineWidth = lw
                                                    ctx.stroke()

                                                    // Progress arc
                                                    if (progress > 0.001) {
                                                        var startAngle = -Math.PI / 2.0
                                                        var endAngle = startAngle + Math.PI * 2.0 * Math.min(1.0, progress)
                                                        ctx.beginPath()
                                                        ctx.arc(cx, cy, r, startAngle, endAngle)
                                                        ctx.strokeStyle = strokeColor
                                                        ctx.globalAlpha = 1.0
                                                        ctx.lineWidth = lw + 0.2
                                                        ctx.lineCap = "round"
                                                        ctx.stroke()
                                                    }
                                                }
                                            }

                                            Label {
                                                anchors.centerIn: parent
                                                text: dayCell.hasData ? dayCell.modelData.compactSteps : "–"
                                                font.pixelSize: root.isNarrow ? 9 : 10
                                                font.weight: dayCell.metGoal ? Font.Bold : (dayCell.hasData ? Font.DemiBold : Font.Normal)
                                                color: dayCell.metGoal
                                                       ? "#16A34A"
                                                       : (dayCell.hasData ? themeManager.textPrimaryColor : themeManager.textMutedColor)
                                            }
                                        }

                                        Label {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            text: dayCell.isPad ? "" : String(dayCell.modelData.dayNumber)
                                            font.pixelSize: 10
                                            font.weight: (dayCell.isSelected || dayCell.isToday) ? Font.Bold : Font.Medium
                                            color: (dayCell.isSelected || dayCell.isToday) ? themeManager.accentColor : themeManager.textMutedColor
                                        }
                                    }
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

                    // Selected History Day Detail Footer
                    GridLayout {
                        id: historyDayFooter
                        Layout.fillWidth: true
                        columns: root.isNarrow ? 1 : 2
                        columnSpacing: 16
                        rowSpacing: 4
                        property var day: root.selectedHistoryCellData()

                        Label {
                            text: historyDayFooter.day.isToday
                                  ? qsTr("%1 (%2 · Today)").arg(historyDayFooter.day.dayFull).arg(historyDayFooter.day.dateLabel)
                                  : qsTr("%1 (%2)").arg(historyDayFooter.day.dayFull).arg(historyDayFooter.day.dateLabel)
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                            color: themeManager.textPrimaryColor
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            elide: Text.ElideRight
                        }

                        RowLayout {
                            Layout.fillWidth: root.isNarrow
                            Layout.alignment: root.isNarrow ? Qt.AlignLeft : Qt.AlignRight
                            spacing: 12

                            Label {
                                text: historyDayFooter.day.hasData
                                      ? qsTr("%1 steps · %2")
                                            .arg(historyDayFooter.day.steps.toLocaleString())
                                            .arg(appController.formatDistanceWithUnit(historyDayFooter.day.distanceMeters))
                                      : qsTr("No synced steps")
                                font.pixelSize: 13
                                font.weight: Font.Medium
                                color: themeManager.textPrimaryColor
                            }

                            Item {
                                visible: root.isNarrow
                                Layout.fillWidth: true
                            }

                            Label {
                                text: !historyDayFooter.day.hasData
                                      ? (historyDayFooter.day.isFuture ? qsTr("Upcoming") : qsTr("0% of goal"))
                                      : (historyDayFooter.day.metGoal
                                         ? qsTr("Goal reached (%1%)").arg(historyDayFooter.day.goalPercent)
                                         : qsTr("%1% of goal").arg(historyDayFooter.day.goalPercent))
                                font.pixelSize: 12
                                font.weight: Font.Medium
                                color: historyDayFooter.day.metGoal ? "#16A34A" : themeManager.textMutedColor
                            }
                        }
                    }
                }
            }
        }

        // 3. Combined Split Card: Heart Rate (left) | SpO2 (right)
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: vitalsGrid.implicitHeight + 40
            radius: 14
            color: themeManager.surfaceColor
            border.color: themeManager.borderColor
            border.width: 1

            GridLayout {
                id: vitalsGrid
                anchors.fill: parent
                anchors.margins: 20
                columns: root.width < 680 ? 1 : 3
                columnSpacing: 20
                rowSpacing: 20

                // Left Half: Heart Rate
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Rectangle {
                            width: 38
                            height: 38
                            radius: 10
                            color: themeManager.effectiveDarkMode ? "#3F1D24" : "#FEE2E2"
                            FitIcon {
                                anchors.centerIn: parent
                                name: "heart"
                                size: 20
                                color: "#DC2626"
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Label {
                                text: qsTr("Heart Rate")
                                font.pixelSize: 16
                                font.weight: Font.Bold
                                color: themeManager.textPrimaryColor
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                            Label {
                                text: appController.heartRateUpdatedAt
                                font.pixelSize: 12
                                color: themeManager.textMutedColor
                            }
                        }

                        AbstractButton {
                            id: measureHrBtn
                            padding: 0
                            enabled: appController.isConnected
                            implicitHeight: 42
                            implicitWidth: Math.max(122, measureHrRow.implicitWidth + 28)
                            onClicked: appController.measureHeartRate()
                            background: Rectangle {
                                radius: 10
                                color: measureHrBtn.pressed ? "#B91C1C" : "#DC2626"
                                opacity: measureHrBtn.enabled ? 1.0 : 0.45
                            }
                            contentItem: Item {
                                Row {
                                    id: measureHrRow
                                    anchors.centerIn: parent
                                    spacing: 7
                                    FitIcon { anchors.verticalCenter: parent.verticalCenter; name: "heart"; size: 16; color: "#FFFFFF" }
                                    Label {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: appController.isContinuousHeartRate
                                              ? qsTr("Reading %1/%2").arg(appController.continuousHeartRateStep).arg(appController.continuousHeartRateTotal)
                                              : (appController.isMeasuringHeartRate ? qsTr("Measuring...") : qsTr("Measure"))
                                        font.pixelSize: 14
                                        font.weight: Font.DemiBold
                                        color: "#FFFFFF"
                                    }
                                }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        visible: appController.isContinuousHeartRate
                        implicitHeight: continuousHrRow.implicitHeight + 16
                        radius: 10
                        color: "#FEF2F2"
                        border.color: "#FECACA"
                        border.width: 1

                        RowLayout {
                            id: continuousHrRow
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 8

                            Rectangle {
                                width: 8
                                height: 8
                                radius: 4
                                color: "#DC2626"
                                Layout.alignment: Qt.AlignVCenter
                            }

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Continuous monitoring active · Reading %1 of %2")
                                      .arg(appController.continuousHeartRateStep)
                                      .arg(appController.continuousHeartRateTotal)
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                                color: "#991B1B"
                                wrapMode: Text.WordWrap
                            }

                            AbstractButton {
                                id: stopContinuousHrBtn
                                padding: 0
                                implicitHeight: 28
                                implicitWidth: stopContinuousHrLbl.implicitWidth + 18
                                onClicked: appController.stopContinuousHeartRate()
                                background: Rectangle {
                                    radius: 6
                                    color: stopContinuousHrBtn.pressed ? (themeManager.effectiveDarkMode ? "#3F1D24" : "#FEE2E2") : themeManager.surfaceColor
                                    border.color: "#FCA5A5"
                                    border.width: 1
                                }
                                contentItem: Item {
                                    Label {
                                        id: stopContinuousHrLbl
                                        anchors.centerIn: parent
                                        text: qsTr("Stop")
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                        color: "#B91C1C"
                                    }
                                }
                            }
                        }
                    }

                    RowLayout {
                        spacing: 8
                        Label {
                            text: appController.latestHeartRate > 0 ? String(appController.latestHeartRate) : "--"
                            font.pixelSize: 32
                            font.weight: Font.Bold
                            color: appController.latestHeartRate > 0 ? "#DC2626" : themeManager.textPrimaryColor
                        }
                        Label {
                            text: "bpm"
                            font.pixelSize: 14
                            font.weight: Font.Medium
                            color: themeManager.textMutedColor
                            Layout.alignment: Qt.AlignBottom
                            Layout.bottomMargin: 4
                        }
                        Item { Layout.fillWidth: true }
                        Label {
                            text: root.hrZoneText()
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: appController.latestHeartRate > 100 ? "#D97706" : (appController.latestHeartRate >= 60 ? "#16A34A" : themeManager.textMutedColor)
                        }
                    }

                    Label {
                        text: root.hrStatsText()
                        font.pixelSize: 12
                        color: themeManager.textMutedColor
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }

                    // Compact recent Heart Rate sample bar strip
                    Item {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 56

                        RowLayout {
                            anchors.fill: parent
                            spacing: 4
                            visible: appController.heartRateSamples.length > 0

                            Repeater {
                                model: appController.heartRateSamples
                                delegate: Item {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    readonly property real norm: Math.max(0.15, Math.min(1.0, (Number(modelData) - 45) / 115.0))

                                    Rectangle {
                                        anchors.bottom: parent.bottom
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        height: parent.height * norm
                                        radius: 3
                                        color: "#FCA5A5"
                                    }
                                }
                            }
                        }

                        Label {
                            anchors.centerIn: parent
                            visible: appController.heartRateSamples.length === 0
                            text: qsTr("Recent BPM trend appears after sync")
                            font.pixelSize: 12
                            color: "#94A3B8"
                        }
                    }
                }

                // Hairline divider (vertical on desktop, horizontal on compact)
                Rectangle {
                    Layout.fillHeight: root.width >= 680
                    Layout.fillWidth: root.width < 680
                    Layout.preferredWidth: root.width >= 680 ? 1 : -1
                    Layout.preferredHeight: root.width < 680 ? 1 : -1
                    color: themeManager.borderColor
                }

                // Right Half: SpO2 (Blood Oxygen — Green)
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Rectangle {
                            width: 38
                            height: 38
                            radius: 10
                            color: themeManager.effectiveDarkMode ? "#143525" : "#DCFCE7"
                            FitIcon {
                                anchors.centerIn: parent
                                name: "droplet"
                                size: 20
                                color: "#16A34A"
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Label {
                                text: qsTr("SpO2")
                                font.pixelSize: 16
                                font.weight: Font.Bold
                                color: themeManager.textPrimaryColor
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                            Label {
                                text: appController.spo2UpdatedAt
                                font.pixelSize: 12
                                color: themeManager.textMutedColor
                            }
                        }

                        AbstractButton {
                            id: measureSpo2Btn
                            padding: 0
                            enabled: appController.isConnected && !appController.isMeasuringSpo2
                            implicitHeight: 42
                            implicitWidth: Math.max(122, measureSpo2Row.implicitWidth + 28)
                            onClicked: appController.measureSpo2()
                            background: Rectangle {
                                radius: 10
                                color: measureSpo2Btn.pressed ? "#15803D" : "#16A34A"
                                opacity: measureSpo2Btn.enabled ? 1.0 : 0.45
                            }
                            contentItem: Item {
                                Row {
                                    id: measureSpo2Row
                                    anchors.centerIn: parent
                                    spacing: 7
                                    FitIcon { anchors.verticalCenter: parent.verticalCenter; name: "droplet"; size: 16; color: "#FFFFFF" }
                                    Label {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: appController.isMeasuringSpo2 ? qsTr("Measuring...") : qsTr("Measure")
                                        font.pixelSize: 14
                                        font.weight: Font.DemiBold
                                        color: "#FFFFFF"
                                    }
                                }
                            }
                        }
                    }

                    RowLayout {
                        spacing: 6
                        Label {
                            text: appController.latestSpo2 > 0 ? String(appController.latestSpo2) : "--"
                            font.pixelSize: 32
                            font.weight: Font.Bold
                            color: appController.latestSpo2 > 0 ? "#16A34A" : themeManager.textPrimaryColor
                        }
                        Label {
                            text: "%"
                            font.pixelSize: 14
                            font.weight: Font.Medium
                            color: themeManager.textMutedColor
                            Layout.alignment: Qt.AlignBottom
                            Layout.bottomMargin: 4
                        }
                        Item { Layout.fillWidth: true }
                        Label {
                            text: root.spo2StatusText()
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: appController.latestSpo2 >= 95 ? "#16A34A" : (appController.latestSpo2 >= 90 ? "#D97706" : (appController.latestSpo2 > 0 ? "#DC2626" : themeManager.textMutedColor))
                        }
                    }

                    Label {
                        text: root.spo2StatsText()
                        font.pixelSize: 12
                        color: themeManager.textMutedColor
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }

                    // Compact recent SpO2 sample bar strip (Green)
                    Item {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 56

                        RowLayout {
                            anchors.fill: parent
                            spacing: 4
                            visible: appController.spo2Samples.length > 0

                            Repeater {
                                model: appController.spo2Samples
                                delegate: Item {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    readonly property real norm: Math.max(0.15, Math.min(1.0, (Number(modelData) - 85) / 15.0))

                                    Rectangle {
                                        anchors.bottom: parent.bottom
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        height: parent.height * norm
                                        radius: 3
                                        color: "#86EFAC"
                                    }
                                }
                            }
                        }

                        Label {
                            anchors.centerIn: parent
                            visible: appController.spo2Samples.length === 0
                            text: qsTr("Recent SpO2 trend appears after reading")
                            font.pixelSize: 12
                            color: "#94A3B8"
                        }
                    }
                }
            }
        }

        // 4. Blood Pressure (BP) Card — Blue (#2563EB)
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: bpCardCol.implicitHeight + 40
            radius: 14
            color: themeManager.surfaceColor
            border.color: themeManager.borderColor
            border.width: 1

            ColumnLayout {
                id: bpCardCol
                anchors.fill: parent
                anchors.margins: 20
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Rectangle {
                        width: 38
                        height: 38
                        radius: 10
                        color: themeManager.accentTonalColor
                        FitIcon {
                            anchors.centerIn: parent
                            name: "gauge"
                            size: 20
                            color: themeManager.accentColor
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Label {
                            text: qsTr("Blood Pressure")
                            font.pixelSize: 16
                            font.weight: Font.Bold
                            color: themeManager.textPrimaryColor
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Label {
                            text: appController.bloodPressureUpdatedAt
                            font.pixelSize: 12
                            color: themeManager.textMutedColor
                        }
                    }

                    AbstractButton {
                        id: measureBpBtn
                        padding: 0
                        enabled: appController.isConnected && !appController.isMeasuringBloodPressure
                        implicitHeight: 42
                        implicitWidth: Math.max(122, measureBpRow.implicitWidth + 28)
                        onClicked: appController.measureBloodPressure()
                        background: Rectangle {
                            radius: 10
                            color: measureBpBtn.pressed ? themeManager.accentPressedColor : themeManager.accentColor
                            opacity: measureBpBtn.enabled ? 1.0 : 0.45
                        }
                        contentItem: Item {
                            Row {
                                id: measureBpRow
                                anchors.centerIn: parent
                                spacing: 7
                                FitIcon { anchors.verticalCenter: parent.verticalCenter; name: "gauge"; size: 16; color: "#FFFFFF" }
                                Label {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: appController.isMeasuringBloodPressure ? qsTr("Measuring...") : qsTr("Measure")
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                    color: "#FFFFFF"
                                }
                            }
                        }
                    }
                }

                RowLayout {
                    spacing: 8
                    Label {
                        text: (appController.latestSystolic > 0 && appController.latestDiastolic > 0)
                              ? qsTr("%1/%2").arg(appController.latestSystolic).arg(appController.latestDiastolic)
                              : "--/--"
                        font.pixelSize: 32
                        font.weight: Font.Bold
                        color: (appController.latestSystolic > 0 && appController.latestDiastolic > 0) ? themeManager.accentColor : themeManager.textPrimaryColor
                    }
                    Label {
                        text: "mmHg"
                        font.pixelSize: 14
                        font.weight: Font.Medium
                        color: themeManager.textMutedColor
                        Layout.alignment: Qt.AlignBottom
                        Layout.bottomMargin: 4
                    }
                    Item { Layout.fillWidth: true }
                    Label {
                        text: root.bpStatusText()
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        color: (appController.latestSystolic <= 0) ? themeManager.textMutedColor
                               : ((appController.latestSystolic < 120 && appController.latestDiastolic < 80) ? "#16A34A"
                               : (appController.latestSystolic < 130 ? "#D97706" : "#DC2626"))
                    }
                }

                Label {
                    text: root.bpStatsText()
                    font.pixelSize: 12
                    color: themeManager.textMutedColor
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                // Compact recent Blood Pressure sample bar strip
                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 56

                    RowLayout {
                        anchors.fill: parent
                        spacing: 4
                        visible: appController.bloodPressureSamples.length > 0

                        Repeater {
                            model: appController.bloodPressureSamples
                            delegate: Item {
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                readonly property real normSys: Math.max(0.2, Math.min(1.0, (Number(modelData.systolic) - 70) / 110.0))

                                Rectangle {
                                    anchors.bottom: parent.bottom
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    height: parent.height * normSys
                                    radius: 3
                                    color: themeManager.accentBorderColor
                                }
                            }
                        }
                    }

                    Label {
                        anchors.centerIn: parent
                        visible: appController.bloodPressureSamples.length === 0
                        text: qsTr("Recent BP trend appears after reading")
                        font.pixelSize: 12
                        color: "#94A3B8"
                    }
                }
            }
        }

        Item { Layout.preferredHeight: 24 }
    }
}
