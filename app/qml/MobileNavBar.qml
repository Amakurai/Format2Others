import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    required property var theme
    property int currentTab: 0
    signal tabSelected(int idx)

    implicitHeight: 58
    color: theme.surface
    border.width: 0

    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 1
        color: theme.border
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 6
        spacing: 6

        Repeater {
            model: [
                { label: "任务队列", badge: "队列" },
                { label: "格式与参数", badge: "转码" },
                { label: "标签与封面", badge: "元数据" }
            ]

            delegate: Rectangle {
                required property int index
                required property var modelData
                readonly property bool active: root.currentTab === index

                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: theme.radiusMd
                color: active ? theme.accentSoft : "transparent"

                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 2

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: modelData.label
                        color: active ? theme.accent : theme.textSecondary
                        font.pixelSize: 13
                        font.weight: active ? Font.DemiBold : Font.Normal
                    }
                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        width: active ? 22 : 0
                        height: 3
                        radius: 2
                        color: theme.accent
                        Behavior on width { NumberAnimation { duration: 150 } }
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.tabSelected(index)
                }
            }
        }
    }
}
