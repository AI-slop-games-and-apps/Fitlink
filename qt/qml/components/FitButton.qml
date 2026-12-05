import QtQuick
import QtQuick.Controls

AbstractButton {
    id: control

    // "primary" | "secondary" | "subtle"
    property string variant: "secondary"
    property string iconName: ""
    property int iconSize: 15
    property int horizontalPadding: variant === "subtle" ? 10 : 14

    padding: 0
    hoverEnabled: true
    implicitHeight: variant === "subtle" ? 34 : 40
    implicitWidth: contentRow.implicitWidth + (horizontalPadding * 2)

    background: Rectangle {
        radius: control.variant === "subtle" ? 8 : 10
        color: {
            if (control.variant === "primary") {
                if (!control.enabled) return "#93C5FD"
                if (control.pressed) return "#1D4ED8"
                if (control.hovered) return "#1D4ED8"
                return "#2563EB"
            }
            if (control.variant === "subtle") {
                if (control.pressed) return "#E2E8F0"
                if (control.hovered) return "#F1F5F9"
                return "transparent"
            }
            // secondary
            if (control.pressed) return "#F1F5F9"
            if (control.hovered) return "#F8FAFC"
            return "#FFFFFF"
        }
        border.width: control.variant === "secondary" ? 1 : 0
        border.color: "#CBD5E1"
        opacity: (control.variant !== "primary" && !control.enabled) ? 0.45 : 1.0
    }

    contentItem: Item {
        Row {
            id: contentRow
            anchors.centerIn: parent
            spacing: control.iconName.length > 0 ? 6 : 0
            opacity: (control.variant !== "primary" && !control.enabled) ? 0.45 : 1.0

            FitIcon {
                visible: control.iconName.length > 0
                anchors.verticalCenter: parent.verticalCenter
                name: control.iconName.length > 0 ? control.iconName : "overview"
                size: control.iconSize
                color: control.variant === "primary"
                       ? "#FFFFFF"
                       : (control.variant === "subtle" ? "#2563EB" : "#475569")
            }

            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: control.text
                font.pixelSize: 13
                font.weight: Font.DemiBold
                color: control.variant === "primary"
                       ? "#FFFFFF"
                       : (control.variant === "subtle" ? "#2563EB" : "#0F172A")
            }
        }
    }
}
