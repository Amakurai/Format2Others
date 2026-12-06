import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    required property var theme
    signal requestAddFiles()

    DropArea {
        id: paneDropArea
        anchors.fill: parent
        z: 10
        onDropped: function(drop) {
            if (drop.hasUrls) {
                f2oApp.addFileUrls(drop.urls)
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        z: 11
        visible: paneDropArea.containsDrag
        radius: theme.radiusLg
        color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.08)
        border.width: 2
        border.color: theme.accent

        Rectangle {
            anchors.centerIn: parent
            width: dragHintLbl.implicitWidth + 40
            height: 40
            radius: 20
            color: theme.surface
            border.color: theme.accent
            border.width: 1

            Text {
                id: dragHintLbl
                anchors.centerIn: parent
                text: "松开即可导入到转换队列"
                color: theme.accent
                font.pixelSize: 13
                font.weight: Font.DemiBold
            }
        }
    }

    // ---------------- Composed Onboarding Empty State ----------------
    Item {
        visible: f2oApp.totalCount === 0
        anchors.fill: parent

        Rectangle {
            anchors.fill: parent
            radius: theme.radiusXl
            color: theme.surface
            border.width: 1
            border.color: theme.border

            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(parent.width - 48, 340)
                spacing: 14

                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    width: 60
                    height: 60
                    radius: 16
                    color: theme.surfaceAlt
                    border.color: theme.border

                    StudioIcon {
                        anchors.centerIn: parent
                        width: 26; height: 26
                        name: "media"
                        color: theme.accent
                    }
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: "拖入视频或音频开始转换"
                    color: theme.textPrimary
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: "支持 MP4 / MKV / MOV / WebM / MP3 / FLAC / WAV / M4A / Opus 与整文件夹批量导入"
                    color: theme.textSecondary
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                    lineHeight: 1.4
                }

                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 8
                    Repeater {
                        model: ["01 拖入媒体", "02 选择格式", "03 极速输出"]
                        delegate: Rectangle {
                            required property string modelData
                            height: 24
                            width: stepLbl.implicitWidth + 16
                            radius: 12
                            color: theme.surfaceAlt
                            border.color: theme.border
                            Text {
                                id: stepLbl
                                anchors.centerIn: parent
                                text: modelData
                                color: theme.textSecondary
                                font.family: theme.fontMono
                                font.pixelSize: 10
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 4
                    width: 160
                    height: 40
                    radius: 20
                    color: emptyAddMa.containsMouse ? theme.accentHover : theme.accent
                    scale: emptyAddMa.pressed ? 0.97 : 1.0
                    Behavior on color { ColorAnimation { duration: 120 } }
                    Behavior on scale { NumberAnimation { duration: 90 } }

                    RowLayout {
                        anchors.centerIn: parent
                        spacing: 6
                        StudioIcon { width: 13; height: 13; name: "plus"; color: "#FFFFFF" }
                        Text {
                            text: "选择本地文件"
                            color: "#FFFFFF"
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                        }
                    }

                    MouseArea {
                        id: emptyAddMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.requestAddFiles()
                    }
                }

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "Ctrl+O 导入  ·  Ctrl+Enter 开始转换"
                    color: theme.textMuted
                    font.family: theme.fontMono
                    font.pixelSize: 10
                }
            }
        }
    }

    // ---------------- Populated Queue View ----------------
    ColumnLayout {
        visible: f2oApp.totalCount > 0
        anchors.fill: parent
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text {
                text: "转换队列"
                color: theme.textPrimary
                font.pixelSize: 14
                font.weight: Font.DemiBold
            }

            Rectangle {
                height: 20
                width: cntLbl.implicitWidth + 12
                radius: 10
                color: theme.surface
                border.color: theme.border
                Text {
                    id: cntLbl
                    anchors.centerIn: parent
                    text: String(f2oApp.totalCount)
                    color: theme.textSecondary
                    font.family: theme.fontMono
                    font.pixelSize: 11
                    font.weight: Font.Medium
                }
            }

            Item { Layout.fillWidth: true }

            Rectangle {
                visible: f2oApp.completedCount > 0
                Layout.preferredHeight: 28
                Layout.preferredWidth: ccLbl.implicitWidth + 14
                radius: theme.radiusSm
                color: ccMa.containsMouse ? theme.surfaceHover : "transparent"
                Text {
                    id: ccLbl
                    anchors.centerIn: parent
                    text: "清理已完成"
                    color: theme.textSecondary
                    font.pixelSize: 11
                }
                MouseArea {
                    id: ccMa
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: f2oApp.clearCompleted()
                }
            }

            Rectangle {
                Layout.preferredHeight: 28
                Layout.preferredWidth: clLbl.implicitWidth + 14
                radius: theme.radiusSm
                color: clMa.containsMouse ? theme.dangerSoft : "transparent"
                Text {
                    id: clLbl
                    anchors.centerIn: parent
                    text: "清空"
                    color: clMa.containsMouse ? theme.danger : theme.textMuted
                    font.pixelSize: 11
                }
                MouseArea {
                    id: clMa
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: f2oApp.clearAll()
                }
            }

            Rectangle {
                Layout.preferredHeight: 30
                Layout.preferredWidth: addMoreRow.implicitWidth + 20
                radius: 15
                color: addMoreMa.containsMouse ? theme.accentHover : theme.inkPill
                scale: addMoreMa.pressed ? 0.97 : 1.0
                Behavior on color { ColorAnimation { duration: 120 } }
                Behavior on scale { NumberAnimation { duration: 90 } }

                RowLayout {
                    id: addMoreRow
                    anchors.centerIn: parent
                    spacing: 5
                    StudioIcon {
                        width: 11; height: 11
                        name: "plus"
                        color: addMoreMa.containsMouse ? "#FFFFFF" : theme.inkPillText
                    }
                    Text {
                        text: "添加文件"
                        color: addMoreMa.containsMouse ? "#FFFFFF" : theme.inkPillText
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }
                }
                MouseArea {
                    id: addMoreMa
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.requestAddFiles()
                }
            }
        }

        ListView {
            id: queueList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: f2oApp.taskModel

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            // Smooth cascade entrance animation (GPU opacity + y slide)
            add: Transition {
                NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 180; easing.type: Easing.OutCubic }
            }

            delegate: Rectangle {
                id: card
                required property int index
                required property string fileName
                required property string outputFileName
                required property string mediaSummary
                required property string durationText
                required property bool hasVideo
                required property string thumbnailUrl
                required property string inputSizeText
                required property string estimatedSizeText
                required property string targetContainer
                required property bool isRemux
                required property bool planValid
                required property string taskState
                required property string stateLabel
                required property real progress
                required property string speedText
                required property string etaText
                required property string passText
                required property string outputSizeText
                required property string compressionText
                required property string errorMessage

                readonly property bool isSelected: f2oApp.selectedIndex === index
                readonly property bool isBusy: taskState === "queued" || taskState === "planning" || taskState === "running"

                width: queueList.width
                implicitHeight: cardInner.implicitHeight + (card.isBusy ? 22 : 16)
                radius: theme.radiusLg
                color: theme.surface
                border.width: isSelected ? 1.5 : 1
                border.color: isSelected ? theme.accent
                              : (taskState === "failed" ? theme.dangerBorder
                                 : (cardHover.containsMouse ? theme.borderStrong : theme.border))
                clip: true

                Behavior on border.color { ColorAnimation { duration: 120 } }

                Rectangle {
                    visible: card.isSelected
                    anchors.left: parent.left
                    anchors.leftMargin: 4
                    anchors.top: parent.top
                    anchors.topMargin: 12
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 12
                    width: 3
                    radius: 1.5
                    color: theme.accent
                }

                MouseArea {
                    id: cardHover
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: f2oApp.selectedIndex = index
                }

                ColumnLayout {
                    id: cardInner
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.leftMargin: 13
                    anchors.rightMargin: 12
                    anchors.topMargin: 10
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        // Video First-Frame Thumbnail / Drawn Audio Waveform
                        Rectangle {
                            Layout.preferredWidth: 68
                            Layout.preferredHeight: 48
                            radius: theme.radiusMd
                            color: card.hasVideo ? "#18181B" : theme.surfaceAlt
                            border.color: theme.border
                            border.width: 1
                            clip: true

                            Image {
                                anchors.fill: parent
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                                sourceSize.width: 136
                                sourceSize.height: 96
                                source: card.thumbnailUrl
                                visible: card.thumbnailUrl.length > 0
                            }

                            Row {
                                visible: card.thumbnailUrl.length === 0
                                anchors.centerIn: parent
                                spacing: 3
                                Repeater {
                                    model: [9, 17, 25, 15, 21, 11]
                                    delegate: Rectangle {
                                        required property int modelData
                                        width: 2.5
                                        height: modelData
                                        radius: 1.25
                                        anchors.verticalCenter: parent.verticalCenter
                                        color: theme.accent
                                        opacity: 0.72
                                    }
                                }
                            }

                            Rectangle {
                                visible: card.durationText.length > 0
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                anchors.margins: 3
                                height: 15
                                width: durLbl.implicitWidth + 8
                                radius: 4
                                color: Qt.rgba(0.09, 0.09, 0.11, 0.74)
                                Text {
                                    id: durLbl
                                    anchors.centerIn: parent
                                    text: card.durationText
                                    color: "#FFFFFF"
                                    font.family: theme.fontMono
                                    font.pixelSize: 9
                                }
                            }
                        }

                        // Metadata & Status Column
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 3

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                // Perpetual calm pulse dot when actively running
                                Rectangle {
                                    visible: card.isBusy
                                    width: 7; height: 7; radius: 3.5
                                    color: theme.accent
                                    SequentialAnimation on opacity {
                                        running: card.isBusy
                                        loops: Animation.Infinite
                                        NumberAnimation { from: 1.0; to: 0.3; duration: 700; easing.type: Easing.InOutSine }
                                        NumberAnimation { from: 0.3; to: 1.0; duration: 700; easing.type: Easing.InOutSine }
                                    }
                                }

                                Text {
                                    text: card.fileName
                                    color: theme.textPrimary
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideMiddle
                                    Layout.fillWidth: true
                                }

                                // Smart Remux / Transcode Tonal Badge (zero Unicode symbols)
                                Rectangle {
                                    visible: card.planValid && card.taskState !== "completed" && card.taskState !== "failed"
                                    Layout.preferredHeight: 20
                                    Layout.preferredWidth: modePillRow.implicitWidth + 12
                                    radius: 10
                                    color: card.isRemux ? theme.successSoft : theme.surfaceAlt
                                    border.color: card.isRemux ? theme.successBorder : theme.border
                                    RowLayout {
                                        id: modePillRow
                                        anchors.centerIn: parent
                                        spacing: 3
                                        StudioIcon {
                                            visible: card.isRemux
                                            width: 10; height: 10
                                            name: "bolt"
                                            color: theme.success
                                        }
                                        Text {
                                            text: card.isRemux ? "无损直通" : "重编码"
                                            color: card.isRemux ? theme.success : theme.textSecondary
                                            font.pixelSize: 10
                                            font.weight: Font.Medium
                                        }
                                    }
                                }

                                Rectangle {
                                    visible: card.taskState !== "ready"
                                    Layout.preferredHeight: 20
                                    Layout.preferredWidth: stPillLbl.implicitWidth + 12
                                    radius: 10
                                    color: card.taskState === "completed" ? theme.successSoft
                                         : card.taskState === "failed" ? theme.dangerSoft
                                         : card.taskState === "canceled" ? theme.warningSoft
                                         : theme.accentSoft
                                    border.color: card.taskState === "completed" ? theme.successBorder
                                                : card.taskState === "failed" ? theme.dangerBorder
                                                : card.taskState === "canceled" ? theme.warningBorder
                                                : theme.accentBorder
                                    Text {
                                        id: stPillLbl
                                        anchors.centerIn: parent
                                        text: card.taskState === "running"
                                              ? (card.progress.toFixed(0) + "%")
                                              : card.stateLabel
                                        color: card.taskState === "completed" ? theme.success
                                             : card.taskState === "failed" ? theme.danger
                                             : card.taskState === "canceled" ? theme.warning
                                             : theme.accent
                                        font.family: card.taskState === "running" ? theme.fontMono : theme.fontSans
                                        font.pixelSize: 10
                                        font.weight: Font.DemiBold
                                    }
                                }
                            }

                            // Monospace source telemetry line
                            Text {
                                Layout.fillWidth: true
                                text: card.mediaSummary + "  ·  " + card.inputSizeText
                                color: theme.textSecondary
                                font.family: theme.fontMono
                                font.pixelSize: 10
                                elide: Text.ElideRight
                            }

                            // Output preview / progress telemetry + contextual action
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Text {
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                    font.family: theme.fontMono
                                    font.pixelSize: 10
                                    color: card.taskState === "failed" || !card.planValid ? theme.danger
                                         : (card.taskState === "completed" ? theme.success : theme.textMuted)
                                    text: {
                                        if (card.taskState === "failed" || !card.planValid) {
                                            return card.errorMessage
                                        }
                                        if (card.taskState === "completed") {
                                            return "-> " + card.targetContainer + "  " + card.outputSizeText
                                                   + (card.compressionText.length > 0 ? " (" + card.compressionText + ")" : "")
                                        }
                                        if (card.isBusy) {
                                            return (card.passText.length > 0 ? card.passText + " · " : "")
                                                   + (card.speedText.length > 0 ? card.speedText : "处理中")
                                                   + (card.etaText.length > 0 ? " · ETA " + card.etaText : "")
                                        }
                                        return "-> " + card.outputFileName
                                               + (card.estimatedSizeText.length > 0 ? "  ·  " + card.estimatedSizeText : "")
                                    }
                                }

                                Rectangle {
                                    visible: card.taskState === "completed"
                                    Layout.preferredHeight: 22
                                    Layout.preferredWidth: openDirLbl.implicitWidth + 14
                                    radius: 11
                                    color: openDirMa.containsMouse ? theme.success : theme.successSoft
                                    border.color: theme.successBorder
                                    Text {
                                        id: openDirLbl
                                        anchors.centerIn: parent
                                        text: "打开目录"
                                        color: openDirMa.containsMouse ? "#FFFFFF" : theme.success
                                        font.pixelSize: 10
                                        font.weight: Font.Medium
                                    }
                                    MouseArea {
                                        id: openDirMa
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: f2oApp.openOutputFolder(index)
                                    }
                                }

                                Rectangle {
                                    visible: card.isBusy
                                    Layout.preferredHeight: 22
                                    Layout.preferredWidth: cancelLbl.implicitWidth + 14
                                    radius: 11
                                    color: cancelMa.containsMouse ? theme.warning : theme.warningSoft
                                    border.color: theme.warningBorder
                                    Text {
                                        id: cancelLbl
                                        anchors.centerIn: parent
                                        text: "停止"
                                        color: cancelMa.containsMouse ? "#FFFFFF" : theme.warning
                                        font.pixelSize: 10
                                        font.weight: Font.Medium
                                    }
                                    MouseArea {
                                        id: cancelMa
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: f2oApp.cancelTask(index)
                                    }
                                }

                                Rectangle {
                                    visible: card.taskState === "failed" || card.taskState === "canceled"
                                    Layout.preferredHeight: 22
                                    Layout.preferredWidth: retryLbl.implicitWidth + 14
                                    radius: 11
                                    color: retryMa.containsMouse ? theme.accent : theme.accentSoft
                                    border.color: theme.accentBorder
                                    Text {
                                        id: retryLbl
                                        anchors.centerIn: parent
                                        text: "重试"
                                        color: retryMa.containsMouse ? "#FFFFFF" : theme.accent
                                        font.pixelSize: 10
                                        font.weight: Font.Medium
                                    }
                                    MouseArea {
                                        id: retryMa
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: f2oApp.retryTask(index)
                                    }
                                }

                                Rectangle {
                                    visible: cardHover.containsMouse || card.isSelected
                                    Layout.preferredWidth: 22
                                    Layout.preferredHeight: 22
                                    radius: 11
                                    color: rmMa.containsMouse ? theme.dangerSoft : "transparent"
                                    StudioIcon {
                                        anchors.centerIn: parent
                                        width: 10; height: 10
                                        name: "close"
                                        color: rmMa.containsMouse ? theme.danger : theme.textMuted
                                    }
                                    MouseArea {
                                        id: rmMa
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: f2oApp.removeTask(index)
                                    }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    visible: card.isBusy
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 3
                    color: theme.trackBg

                    Rectangle {
                        width: parent.width * Math.max(0.02, Math.min(1.0, card.progress / 100.0))
                        height: parent.height
                        color: theme.accent
                        Behavior on width { NumberAnimation { duration: 100 } }
                    }
                }
            }
        }
    }
}
