import QtQuick
import QtQuick.Layouts

Item {
    id: root
    required property var theme
    signal openFolderRequested(int taskIndex)

    property string toastTitle: ""
    property string toastDetail: ""
    property string toastKind: "info"
    property int toastTaskIndex: -1
    property bool showing: false

    function show(title, detail, kind, taskIdx) {
        toastTitle = title
        toastDetail = detail
        toastKind = kind || "info"
        toastTaskIndex = taskIdx !== undefined ? taskIdx : -1
        showing = true
        hideTimer.restart()
    }

    Timer {
        id: hideTimer
        interval: 3800
        onTriggered: root.showing = false
    }

    implicitWidth: Math.min(parent ? parent.width - 32 : 380, 380)
    implicitHeight: toastCard.implicitHeight
    visible: opacity > 0.01
    opacity: showing ? 1.0 : 0.0

    Behavior on opacity { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }

    Rectangle {
        id: toastCard
        anchors.left: parent.left
        anchors.right: parent.right
        scale: root.showing ? 1.0 : 0.96
        implicitHeight: toastRow.implicitHeight + 20
        radius: theme.radiusLg
        color: theme.surface
        border.width: 1
        border.color: root.toastKind === "success" ? theme.successBorder
                    : root.toastKind === "error" ? theme.dangerBorder
                    : root.toastKind === "warning" ? theme.warningBorder
                    : theme.borderStrong

        Behavior on scale { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }

        RowLayout {
            id: toastRow
            anchors.fill: parent
            anchors.margins: 10
            spacing: 10

            Rectangle {
                width: 7
                height: 7
                radius: 3.5
                Layout.alignment: Qt.AlignTop
                Layout.topMargin: 5
                color: root.toastKind === "success" ? theme.success
                     : root.toastKind === "error" ? theme.danger
                     : root.toastKind === "warning" ? theme.warning
                     : theme.accent
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Text {
                    Layout.fillWidth: true
                    text: root.toastTitle
                    color: theme.textPrimary
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    text: root.toastDetail
                    color: theme.textSecondary
                    font.family: theme.fontMono
                    font.pixelSize: 10
                    elide: Text.ElideRight
                }
            }

            Rectangle {
                visible: root.toastKind === "success" && root.toastTaskIndex >= 0
                Layout.preferredHeight: 26
                Layout.preferredWidth: openLbl.implicitWidth + 16
                radius: theme.radiusSm
                color: openMa.containsMouse ? theme.success : theme.successSoft
                border.color: theme.successBorder

                Text {
                    id: openLbl
                    anchors.centerIn: parent
                    text: "打开目录"
                    color: openMa.containsMouse ? "#FFFFFF" : theme.success
                    font.pixelSize: 11
                    font.weight: Font.Medium
                }

                MouseArea {
                    id: openMa
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.openFolderRequested(root.toastTaskIndex)
                        root.showing = false
                    }
                }
            }

            Item {
                Layout.preferredWidth: 22
                Layout.preferredHeight: 22
                StudioIcon {
                    anchors.centerIn: parent
                    width: 12; height: 12
                    name: "close"
                    color: theme.textMuted
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.showing = false
                }
            }
        }
    }
}
