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
        color: control.enabled ? "#FFFFFF" : "#F8FAFC"
        border.width: 1
        border.color: (control.activeFocus || control.popup.visible) ? "#2563EB" : "#CBD5E1"
    }

    indicator: FitIcon {
        x: control.width - width - 10
        y: (control.height - height) / 2
        name: "chevronDown"
        size: 16
        color: "#64748B"
    }

    contentItem: Label {
        leftPadding: control.leftPadding
        rightPadding: control.rightPadding
        text: control.displayText
        font.pixelSize: 13
        font.weight: Font.Medium
        color: control.enabled ? "#0F172A" : "#94A3B8"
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
            color: control.currentIndex === itemDel.index ? "#2563EB" : "#0F172A"
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }

        background: Rectangle {
            radius: 6
            color: control.currentIndex === itemDel.index
                   ? "#EFF6FF"
                   : (itemDel.hovered || itemDel.highlighted ? "#F1F5F9" : "transparent")
        }
    }

    popup: Popup {
        y: control.height + 4
        width: control.width
        implicitHeight: Math.min(popupList.contentHeight + 8, 280)
        padding: 4

        background: Rectangle {
            radius: 10
            color: "#FFFFFF"
            border.color: "#CBD5E1"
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
