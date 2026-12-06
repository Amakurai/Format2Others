import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Rectangle {
    id: root
    required property var theme
    required property var task

    property int previewRev: 0
    readonly property bool isEditable: task.valid && task.editable
    readonly property double durSec: Math.max(0.1, task.durationSec || 0.1)

    color: theme.surface
    radius: theme.radiusLg
    border.color: theme.border
    border.width: 1
    implicitHeight: contentCol.implicitHeight + 24

    FileDialog {
        id: coverFileDialog
        title: "选择自定义封面图片 (JPEG / PNG)"
        nameFilters: ["图片文件 (*.jpg *.jpeg *.png)"]
        onAccepted: {
            f2oApp.setSelectedExternalCoverUrl(selectedFile)
            root.previewRev += 1
        }
    }

    ColumnLayout {
        id: contentCol
        anchors.fill: parent
        anchors.margins: 12
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: "音频元数据与封面管理"
                color: theme.textPrimary
                font.pixelSize: 13
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            CheckBox {
                enabled: root.isEditable
                checked: Boolean(task.preserveMetadata)
                text: "保留源标签"
                indicator: Rectangle {
                    implicitWidth: 16; implicitHeight: 16
                    x: parent.leftPadding
                    y: parent.height / 2 - height / 2
                    radius: 4
                    color: parent.checked ? theme.accent : theme.surfaceAlt
                    border.color: parent.checked ? theme.accent : theme.borderStrong
                    Text {
                        anchors.centerIn: parent
                        visible: parent.parent.checked
                        text: "✓"
                        color: "#FFFFFF"
                        font.pixelSize: 11
                        font.bold: true
                    }
                }
                contentItem: Text {
                    text: parent.text
                    color: theme.textSecondary
                    font.pixelSize: 11
                    leftPadding: parent.indicator.width + 6
                    verticalAlignment: Text.AlignVCenter
                }
                onToggled: f2oApp.updateSelectedOptions({ preserveMetadata: checked }, false)
            }
        }

        // Cover art mode selector + live preview
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Rectangle {
                Layout.preferredWidth: 112
                Layout.preferredHeight: 112
                radius: theme.radiusMd
                color: theme.surfaceAlt
                border.color: theme.border
                clip: true

                Image {
                    id: coverPreview
                    anchors.fill: parent
                    fillMode: Image.PreserveAspectCrop
                    cache: false
                    source: task.valid
                            ? f2oApp.buildCoverPreviewUrl(task.index,
                                                          task.coverFrameTimeSec || 0,
                                                          root.previewRev)
                            : ""
                }

                Text {
                    anchors.centerIn: parent
                    visible: coverPreview.source.toString().length === 0
                    text: task.coverMode === 3 ? "不嵌入封面" : "无封面预览"
                    color: theme.textMuted
                    font.pixelSize: 11
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                Text { text: "封面来源"; color: theme.textSecondary; font.pixelSize: 11 }

                Flow {
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: [
                            { mode: 0, label: "保留原封面", enabled: true },
                            { mode: 1, label: "视频抽帧", enabled: Boolean(task.hasVideo) },
                            { mode: 2, label: "本地图片", enabled: true },
                            { mode: 3, label: "不嵌入", enabled: true }
                        ]

                        delegate: Rectangle {
                            required property var modelData
                            readonly property bool selected: task.coverMode === modelData.mode
                            height: 26
                            width: lbl.implicitWidth + 16
                            radius: theme.radiusSm
                            opacity: modelData.enabled ? 1.0 : 0.4
                            color: selected ? theme.accentSoft : theme.surfaceAlt
                            border.color: selected ? theme.accent : theme.border

                            Text {
                                id: lbl
                                anchors.centerIn: parent
                                text: modelData.label
                                color: selected ? theme.accent : theme.textPrimary
                                font.pixelSize: 11
                                font.weight: selected ? Font.DemiBold : Font.Normal
                            }

                            MouseArea {
                                anchors.fill: parent
                                enabled: root.isEditable && modelData.enabled
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (modelData.mode === 2) {
                                        coverFileDialog.open()
                                    } else {
                                        f2oApp.updateSelectedOptions({ coverMode: modelData.mode }, false)
                                        root.previewRev += 1
                                    }
                                }
                            }
                        }
                    }
                }

                // Frame extraction timestamp slider
                ColumnLayout {
                    visible: task.coverMode === 1 && task.hasVideo
                    Layout.fillWidth: true
                    spacing: 2

                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "抽帧时间点"; color: theme.textMuted; font.pixelSize: 11; Layout.fillWidth: true }
                        Text {
                            text: (task.coverFrameTimeSec || 0).toFixed(1) + "s / " + root.durSec.toFixed(1) + "s"
                            color: theme.accent
                            font.pixelSize: 11
                        }
                    }

                    Slider {
                        id: frameSlider
                        enabled: root.isEditable
                        Layout.fillWidth: true
                        from: 0.0
                        to: Math.max(0.1, root.durSec - 0.1)
                        stepSize: 0.1
                        value: task.coverFrameTimeSec || 0.0
                        onMoved: {
                            f2oApp.updateSelectedOptions({
                                coverFrameTimeSec: Number(value.toFixed(1))
                            }, false)
                            root.previewRev += 1
                        }
                    }
                }
            }
        }

        // Metadata fields grid
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 8
            rowSpacing: 8

            Repeater {
                model: [
                    { key: "title", label: "标题 (Title)", prop: "metaTitle" },
                    { key: "artist", label: "艺术家 (Artist)", prop: "metaArtist" },
                    { key: "album", label: "专辑 (Album)", prop: "metaAlbum" },
                    { key: "date", label: "年份 (Date)", prop: "metaDate" },
                    { key: "genre", label: "流派 (Genre)", prop: "metaGenre" },
                    { key: "track", label: "音轨号 (Track)", prop: "metaTrack" }
                ]

                delegate: ColumnLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 3

                    Text {
                        text: modelData.label
                        color: theme.textMuted
                        font.pixelSize: 11
                    }
                    TextField {
                        id: metaField
                        enabled: root.isEditable
                        Layout.fillWidth: true
                        implicitHeight: 30
                        text: task[modelData.prop] || ""
                        placeholderText: "保持默认"
                        placeholderTextColor: theme.textMuted
                        color: theme.textPrimary
                        font.pixelSize: 12
                        background: Rectangle {
                            color: theme.surfaceAlt
                            border.color: metaField.activeFocus ? theme.accent : theme.border
                            radius: theme.radiusSm
                        }
                        onEditingFinished: {
                            var obj = {}
                            obj[modelData.key] = text
                            f2oApp.updateSelectedMetadata(obj)
                        }
                    }
                }
            }
        }
    }
}
