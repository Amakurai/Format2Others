import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root
    required property var theme
    property var labels: []
    property int currentIndex: 0
    property int pillHeight: 34
    property int fontSize: 12
    signal activated(int idx)

    readonly property int itemCount: Math.max(1, labels.length)
    readonly property real innerWidth: Math.max(0, width - 6)
    readonly property real segmentWidth: innerWidth / itemCount

    implicitHeight: pillHeight
    radius: pillHeight / 2
    color: theme.trackBg
    border.width: 1
    border.color: theme.border

    // Smooth sliding active thumb (macOS segmented style)
    Rectangle {
        id: activeThumb
        y: 3
        x: 3 + root.currentIndex * root.segmentWidth
        width: Math.max(0, root.segmentWidth)
        height: root.height - 6
        radius: height / 2
        color: theme.surface
        border.width: 1
        border.color: theme.shadowLine

        Behavior on x {
            NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
        }
    }

    Row {
        anchors.fill: parent
        anchors.margins: 3

        Repeater {
            model: root.labels

            delegate: Item {
                required property int index
                required property string modelData
                readonly property bool isCurrent: root.currentIndex === index

                width: root.segmentWidth
                height: parent.height

                Text {
                    anchors.centerIn: parent
                    text: modelData
                    color: isCurrent ? theme.textPrimary
                         : (segMouse.containsMouse ? theme.textPrimary : theme.textSecondary)
                    font.pixelSize: root.fontSize
                    font.weight: isCurrent ? Font.DemiBold : Font.Normal
                    Behavior on color { ColorAnimation { duration: 120 } }
                }

                MouseArea {
                    id: segMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (root.currentIndex !== index) {
                            root.currentIndex = index
                            root.activated(index)
                        }
                    }
                }
            }
        }
    }
}
