import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    required property var theme
    signal requestAddFiles()

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        // Drag & Drop Zone
        Rectangle {
            id: dropCard
            Layout.fillWidth: true
            Layout.preferredHeight: f2oApp.totalCount === 0 ? 210 : 112
            radius: theme.radiusLg
            color: dropArea.containsDrag ? theme.accentSoft : theme.surface
            border.width: dropArea.containsDrag ? 2 : 1
            border.color: dropArea.containsDrag ? theme.accent : theme.borderStrong
            clip: true

            Behavior on Layout.preferredHeight { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

            DropArea {
                id: dropArea
                anchors.fill: parent
                onDropped: function(drop) {
                    if (drop.hasUrls) {
                        f2oApp.addFileUrls(drop.urls)
                    }
                }
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 5

                Item { Layout.fillHeight: true }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: dropArea.containsDrag ? "松开鼠标导入媒体文件" : "拖拽视频 / 音频文件或文件夹到此处"
                    color: dropArea.containsDrag ? theme.accent : theme.textPrimary
                    font.pixelSize: f2oApp.totalCount === 0 ? 16 : 13
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    text: "MP4 / MKV / MOV / WebM / MP3 / FLAC / WAV / M4A / Opus · 自动无损直通分析"
                    color: theme.textMuted
                    font.pixelSize: 11
                }

                Button {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 2
                    text: "+ 选择本地文件"
                    onClicked: root.requestAddFiles()
                    background: Rectangle {
                        implicitWidth: 132
                        implicitHeight: 30
                        radius: theme.radiusMd
                        color: parent.hovered ? theme.accentHover : theme.accent
                    }
                    contentItem: Text {
                        text: parent.text
                        color: "#FFFFFF"
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Item { Layout.fillHeight: true }
            }
        }

        // Queue Header Bar
        RowLayout {
            Layout.fillWidth: true
            visible: f2oApp.totalCount > 0

            Text {
                text: "转换队列 (" + f2oApp.totalCount + ")"
                color: theme.textPrimary
                font.pixelSize: 13
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }

            Text {
                visible: f2oApp.completedCount > 0
                text: "已完成 " + f2oApp.completedCount + " 项"
                color: theme.success
                font.pixelSize: 11
            }

            Button {
                text: "清理已完成"
                enabled: f2oApp.completedCount > 0
                onClicked: f2oApp.clearCompleted()
                background: Rectangle {
                    implicitHeight: 26
                    radius: theme.radiusSm
                    color: parent.hovered ? theme.surfaceHover : theme.surfaceAlt
                    border.color: theme.border
                }
                contentItem: Text {
                    text: parent.text
                    color: parent.enabled ? theme.textSecondary : theme.textMuted
                    font.pixelSize: 11
                    leftPadding: 10
                    rightPadding: 10
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Button {
                text: "清空"
                onClicked: f2oApp.clearAll()
                background: Rectangle {
                    implicitHeight: 26
                    radius: theme.radiusSm
                    color: parent.hovered ? theme.dangerSoft : theme.surfaceAlt
                    border.color: theme.border
                }
                contentItem: Text {
                    text: parent.text
                    color: parent.hovered ? theme.danger : theme.textSecondary
                    font.pixelSize: 11
                    leftPadding: 10
                    rightPadding: 10
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }

        // Task Cards List
        ListView {
            id: queueList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: f2oApp.taskModel

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Rectangle {
                id: card
                required property int index
                required property string fileName
                required property string mediaSummary
                required property string inputSizeText
                required property string targetContainer
                required property string planSummary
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
                implicitHeight: cardCol.implicitHeight + 20
                radius: theme.radiusLg
                color: isSelected ? theme.surfaceAlt : theme.surface
                border.width: isSelected ? 2 : 1
                border.color: isSelected ? theme.accent
                              : (taskState === "failed" ? theme.danger : theme.border)

                MouseArea {
                    anchors.fill: parent
                    onClicked: f2oApp.selectedIndex = index
                }

                ColumnLayout {
                    id: cardCol
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 6

                    // Row 1: filename + target format + state pill
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Text {
                            text: card.fileName
                            color: theme.textPrimary
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                            elide: Text.ElideMiddle
                            Layout.fillWidth: true
                        }

                        // Target format badge
                        Rectangle {
                            height: 22
                            width: fmtLbl.implicitWidth + 14
                            radius: theme.radiusSm
                            color: theme.accentSoft
                            Text {
                                id: fmtLbl
                                anchors.centerIn: parent
                                text: "→ " + card.targetContainer
                                color: theme.accent
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                            }
                        }

                        // Smart Remux / Transcode indicator
                        Rectangle {
                            visible: card.planValid
                            height: 22
                            width: remuxLbl.implicitWidth + 14
                            radius: theme.radiusSm
                            color: card.isRemux ? theme.successSoft : theme.surfaceAlt
                            border.color: card.isRemux ? theme.success : theme.border
                            Text {
                                id: remuxLbl
                                anchors.centerIn: parent
                                text: card.isRemux ? "无损直通" : "重编码"
                                color: card.isRemux ? theme.success : theme.textSecondary
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                            }
                        }

                        // Task state pill
                        Rectangle {
                            height: 22
                            width: stLbl.implicitWidth + 14
                            radius: theme.radiusSm
                            color: card.taskState === "completed" ? theme.successSoft
                                 : card.taskState === "failed" ? theme.dangerSoft
                                 : card.taskState === "running" ? theme.accentSoft
                                 : card.taskState === "canceled" ? theme.warningSoft
                                 : theme.surfaceAlt
                            Text {
                                id: stLbl
                                anchors.centerIn: parent
                                text: card.stateLabel
                                color: card.taskState === "completed" ? theme.success
                                     : card.taskState === "failed" ? theme.danger
                                     : card.taskState === "running" ? theme.accent
                                     : card.taskState === "canceled" ? theme.warning
                                     : theme.textSecondary
                                font.pixelSize: 10
                                font.weight: Font.Medium
                            }
                        }
                    }

                    // Row 2: media probe metadata & input size
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Text {
                            text: card.mediaSummary + "  ·  " + card.inputSizeText
                            color: theme.textSecondary
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Text {
                            visible: card.outputSizeText.length > 0
                            text: "输出 " + card.outputSizeText + (card.compressionText.length > 0 ? " (" + card.compressionText + ")" : "")
                            color: theme.success
                            font.pixelSize: 11
                            font.weight: Font.Medium
                        }
                    }

                    // Row 3: live plan summary or error
                    Text {
                        Layout.fillWidth: true
                        text: card.taskState === "failed" && card.errorMessage.length > 0
                              ? "错误: " + card.errorMessage
                              : card.planSummary
                        color: (card.taskState === "failed" || !card.planValid) ? theme.danger : theme.textMuted
                        font.pixelSize: 11
                        elide: Text.ElideRight
                    }

                    // Row 4: progress bar (visible when running/queued/completed)
                    ColumnLayout {
                        visible: card.isBusy || card.taskState === "completed"
                        Layout.fillWidth: true
                        spacing: 3

                        Rectangle {
                            Layout.fillWidth: true
                            height: 6
                            radius: 3
                            color: theme.bg
                            clip: true

                            Rectangle {
                                width: parent.width * Math.max(0, Math.min(1, card.progress / 100.0))
                                height: parent.height
                                radius: 3
                                color: card.taskState === "completed" ? theme.success : theme.accent
                                Behavior on width { NumberAnimation { duration: 90 } }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            visible: card.isBusy
                            Text {
                                text: card.progress.toFixed(1) + "%"
                                      + (card.passText.length > 0 ? "  ·  " + card.passText : "")
                                color: theme.accent
                                font.pixelSize: 10
                                font.weight: Font.Medium
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                visible: card.speedText.length > 0
                                text: "速度 " + card.speedText
                                      + (card.etaText.length > 0 ? "  ·  剩余 " + card.etaText : "")
                                color: theme.textSecondary
                                font.pixelSize: 10
                            }
                        }
                    }

                    // Row 5: quick card actions
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Item { Layout.fillWidth: true }

                        Button {
                            visible: card.taskState === "ready"
                            enabled: card.planValid
                            text: "开始"
                            onClicked: f2oApp.startTask(index)
                            background: Rectangle {
                                implicitHeight: 24
                                radius: theme.radiusSm
                                color: parent.hovered ? theme.accentHover : theme.accent
                            }
                            contentItem: Text {
                                text: parent.text
                                color: "#FFFFFF"
                                font.pixelSize: 11
                                leftPadding: 10; rightPadding: 10
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        Button {
                            visible: card.isBusy
                            text: "取消"
                            onClicked: f2oApp.cancelTask(index)
                            background: Rectangle {
                                implicitHeight: 24
                                radius: theme.radiusSm
                                color: theme.warningSoft
                                border.color: theme.warning
                            }
                            contentItem: Text {
                                text: parent.text
                                color: theme.warning
                                font.pixelSize: 11
                                leftPadding: 10; rightPadding: 10
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        Button {
                            visible: card.taskState === "failed" || card.taskState === "canceled"
                            text: "重试"
                            onClicked: f2oApp.retryTask(index)
                            background: Rectangle {
                                implicitHeight: 24
                                radius: theme.radiusSm
                                color: theme.accentSoft
                                border.color: theme.accent
                            }
                            contentItem: Text {
                                text: parent.text
                                color: theme.accent
                                font.pixelSize: 11
                                leftPadding: 10; rightPadding: 10
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        Button {
                            visible: card.taskState === "completed"
                            text: "打开目录"
                            onClicked: f2oApp.openOutputFolder(index)
                            background: Rectangle {
                                implicitHeight: 24
                                radius: theme.radiusSm
                                color: theme.successSoft
                                border.color: theme.success
                            }
                            contentItem: Text {
                                text: parent.text
                                color: theme.success
                                font.pixelSize: 11
                                leftPadding: 10; rightPadding: 10
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        Button {
                            text: "移除"
                            onClicked: f2oApp.removeTask(index)
                            background: Rectangle {
                                implicitHeight: 24
                                radius: theme.radiusSm
                                color: parent.hovered ? theme.dangerSoft : "transparent"
                                border.color: theme.border
                            }
                            contentItem: Text {
                                text: parent.text
                                color: parent.hovered ? theme.danger : theme.textMuted
                                font.pixelSize: 11
                                leftPadding: 8; rightPadding: 8
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }
                }
            }
        }
    }
}
