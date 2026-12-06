import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root
    required property var theme
    property int currentTab: 0
    signal tabSelected(int idx)

    implicitHeight: 62
    color: theme.surface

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
                { label: "队列", icon: "queue" },
                { label: "快捷转换", icon: "convert" },
                { label: "画质裁剪", icon: "sliders" },
                { label: "封面标签", icon: "disc" }
            ]

            delegate: Rectangle {
                required property int index
                required property var modelData
                readonly property bool active: root.currentTab === index

                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 46
                radius: theme.radiusMd
                color: active ? theme.accentSoft : "transparent"

                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 3
                    StudioIcon {
                        Layout.alignment: Qt.AlignHCenter
                        width: 16; height: 16
                        name: modelData.icon
                        color: active ? theme.accent : theme.textMuted
                    }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: modelData.label
                        color: active ? theme.accent : theme.textSecondary
                        font.pixelSize: 11
                        font.weight: active ? Font.DemiBold : Font.Normal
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
