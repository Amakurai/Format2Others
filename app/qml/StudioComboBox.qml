import QtQuick
import QtQuick.Controls

ComboBox {
    id: root
    required property var theme

    implicitHeight: 34

    background: Rectangle {
        radius: theme.radiusSm
        color: root.hovered ? theme.surfaceHover : theme.surfaceAlt
        border.width: 1
        border.color: root.popup.visible ? theme.accent : theme.border
        Behavior on border.color { ColorAnimation { duration: 120 } }
    }

    contentItem: Text {
        leftPadding: 10
        rightPadding: 28
        text: root.displayText
        color: root.enabled ? theme.textPrimary : theme.textMuted
        font.pixelSize: 12
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    indicator: StudioIcon {
        x: root.width - width - 9
        y: (root.height - height) / 2
        width: 12
        height: 12
        name: "chevron-down"
        color: theme.textSecondary
    }

    delegate: ItemDelegate {
        width: root.width
        height: 32
        highlighted: root.highlightedIndex === index

        background: Rectangle {
            color: highlighted ? theme.accentSoft : "transparent"
            radius: theme.radiusSm - 2
        }
        contentItem: Text {
            text: root.textRole ? (modelData[root.textRole] !== undefined ? modelData[root.textRole] : modelData) : modelData
            color: highlighted ? theme.accent : theme.textPrimary
            font.pixelSize: 12
            font.weight: highlighted ? Font.Medium : Font.Normal
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }

    popup: Popup {
        y: root.height + 4
        width: root.width
        implicitHeight: Math.min(220, contentItem.implicitHeight + 8)
        padding: 4

        background: Rectangle {
            color: theme.surface
            border.color: theme.borderStrong
            border.width: 1
            radius: theme.radiusMd
        }

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: root.popup.visible ? root.delegateModel : null
            currentIndex: root.highlightedIndex
            ScrollIndicator.vertical: ScrollIndicator {}
        }
    }
}
