import QtQuick
import QtQuick.Controls

AbstractButton {
    id: control
    checkable: true
    padding: 0
    hoverEnabled: true

    implicitWidth: switchRow.implicitWidth
    implicitHeight: Math.max(24, switchRow.implicitHeight)

    background: Item {}

    contentItem: Row {
        id: switchRow
        spacing: control.text.length > 0 ? 8 : 0

        Rectangle {
            id: track
            width: 40
            height: 22
            radius: 11
            anchors.verticalCenter: parent.verticalCenter
            color: control.checked ? appController.themeAccent : appController.themeBorderStrong
            opacity: control.enabled ? 1.0 : 0.45

            Behavior on color {
                ColorAnimation { duration: 130 }
            }

            Rectangle {
                id: thumb
                width: 16
                height: 16
                radius: 8
                y: 3
                x: control.checked ? (track.width - width - 3) : 3
                color: "#FFFFFF"

                Behavior on x {
                    NumberAnimation {
                        duration: 130
                        easing.type: Easing.OutCubic
                    }
                }
            }
        }

        Label {
            visible: control.text.length > 0
            anchors.verticalCenter: parent.verticalCenter
            text: control.text
            font.pixelSize: 13
            color: appController.themeTextPrimary
            opacity: control.enabled ? 1.0 : 0.5
        }
    }
}
