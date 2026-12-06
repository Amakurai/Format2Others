import QtQuick
import QtQuick.Controls

Slider {
    id: root
    required property var theme

    implicitHeight: 26

    background: Rectangle {
        x: root.leftPadding
        y: root.topPadding + root.availableHeight / 2 - height / 2
        width: root.availableWidth
        height: 5
        radius: 2.5
        color: theme.trackBg

        Rectangle {
            width: root.visualPosition * parent.width
            height: parent.height
            radius: 2.5
            color: theme.accent
        }
    }

    handle: Rectangle {
        x: root.leftPadding + root.visualPosition * (root.availableWidth - width)
        y: root.topPadding + root.availableHeight / 2 - height / 2
        width: 16
        height: 16
        radius: 8
        color: "#FFFFFF"
        border.width: 1.5
        border.color: root.pressed ? theme.accent : theme.borderStrong
    }
}
