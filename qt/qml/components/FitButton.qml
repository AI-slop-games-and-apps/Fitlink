import QtQuick
import QtQuick.Controls

AbstractButton {
    id: control

    // "primary" | "secondary" | "subtle"
    property string variant: "secondary"
    property string iconName: ""
    property int iconSize: 15
    property int padX: variant === "subtle" ? 10 : 14

    padding: 0
    hoverEnabled: true
    implicitHeight: variant === "subtle" ? 34 : 40
    implicitWidth: contentRow.implicitWidth + (padX * 2)

    background: Rectangle {
        radius: control.variant === "subtle" ? 8 : 10
        color: {
            if (control.variant === "primary") {
                if (!control.enabled) return appController.themeAccent
                if (control.pressed) return appController.themeAccentPressed
                if (control.hovered) return appController.themeAccentPressed
                return appController.themeAccent
            }
            if (control.variant === "subtle") {
                if (control.pressed) return appController.themeSurfaceMuted
                if (control.hovered) return appController.themeSurfaceSubtle
                return "transparent"
            }
            // secondary
            if (control.pressed) return appController.themeSurfaceMuted
            if (control.hovered) return appController.themeSurfaceSubtle
            return appController.themeSurface
        }
        border.width: control.variant === "secondary" ? 1 : 0
        border.color: appController.themeBorderStrong
        opacity: !control.enabled ? 0.45 : 1.0
    }

    contentItem: Item {
        Row {
            id: contentRow
            anchors.centerIn: parent
            spacing: control.iconName.length > 0 ? 6 : 0
            opacity: !control.enabled ? 0.45 : 1.0

            FitIcon {
                visible: control.iconName.length > 0
                anchors.verticalCenter: parent.verticalCenter
                name: control.iconName.length > 0 ? control.iconName : "overview"
                size: control.iconSize
                color: control.variant === "primary"
                       ? "#FFFFFF"
                       : (control.variant === "subtle" ? appController.themeAccent : appController.themeTextSecondary)
            }

            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: control.text
                font.pixelSize: 13
                font.weight: Font.DemiBold
                color: control.variant === "primary"
                       ? "#FFFFFF"
                       : (control.variant === "subtle" ? appController.themeAccent : appController.themeTextPrimary)
            }
        }
    }
}
