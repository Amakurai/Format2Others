import QtQuick

Item {
    id: root
    required property var theme
    property bool checked: false
    property bool enabled: true
    property color activeColor: theme.accent
    signal toggled(bool newState)

    implicitWidth: 40
    implicitHeight: 22
    opacity: enabled ? 1.0 : 0.45

    Rectangle {
        id: track
        anchors.fill: parent
        radius: height / 2
        color: root.checked ? root.activeColor : theme.trackBg
        border.width: 1
        border.color: root.checked ? root.activeColor : theme.borderStrong

        Behavior on color { ColorAnimation { duration: 150 } }
        Behavior on border.color { ColorAnimation { duration: 150 } }

        Rectangle {
            id: knob
            width: 16
            height: 16
            radius: 8
            y: (parent.height - height) / 2
            x: root.checked ? (parent.width - width - 3) : 3
            color: "#FFFFFF"
            border.width: 1
            border.color: root.checked ? Qt.rgba(0, 0, 0, 0.08) : theme.border

            Behavior on x { NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }
        }
    }

    MouseArea {
        anchors.fill: parent
        enabled: root.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: {
            root.checked = !root.checked
            root.toggled(root.checked)
        }
    }
}
