import QtQuick
import QtQuick.Controls

ComboBox {
    id: control
    implicitHeight: 40
    leftPadding: 12
    rightPadding: 34
    topPadding: 0
    bottomPadding: 0
    font.pixelSize: 13

    background: Rectangle {
        implicitHeight: 40
        radius: 10
        color: control.enabled ? appController.themeSurface : appController.themeSurfaceSubtle
        border.width: 1
        border.color: (control.activeFocus || control.popup.visible) ? appController.themeAccent : appController.themeBorderStrong
    }

    indicator: FitIcon {
        x: control.width - width - 10
        y: (control.height - height) / 2
        name: "chevronDown"
        size: 16
        color: appController.themeTextMuted
    }

    contentItem: Label {
        leftPadding: control.leftPadding
        rightPadding: control.rightPadding
        text: control.displayText
        font.pixelSize: 13
        font.weight: Font.Medium
        color: control.enabled ? appController.themeTextPrimary : appController.themeTextMuted
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    delegate: ItemDelegate {
        id: itemDel
        required property int index

        width: ListView.view ? ListView.view.width : control.width
        height: 36
        padding: 0
        leftPadding: 12
        rightPadding: 12
        highlighted: control.highlightedIndex === index

        contentItem: Label {
            text: control.textAt(itemDel.index)
            font.pixelSize: 13
            font.weight: control.currentIndex === itemDel.index ? Font.DemiBold : Font.Normal
            color: control.currentIndex === itemDel.index ? appController.themeAccent : appController.themeTextPrimary
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }

        background: Rectangle {
            radius: 6
            color: control.currentIndex === itemDel.index
                   ? appController.themeAccentTonal
                   : (itemDel.hovered || itemDel.highlighted ? appController.themeSurfaceMuted : "transparent")
        }
    }

    popup: Popup {
        y: control.height + 4
        width: control.width
        implicitHeight: Math.min(popupList.contentHeight + 8, 280)
        padding: 4

        background: Rectangle {
            radius: 10
            color: appController.themeSurface
            border.color: appController.themeBorderStrong
            border.width: 1
        }

        contentItem: ListView {
            id: popupList
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            ScrollIndicator.vertical: ScrollIndicator {}
        }
    }
}
