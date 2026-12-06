import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

ColumnLayout {
    id: root
    required property var theme
    required property var task

    property int previewRev: 0
    readonly property bool isEditable: Boolean(task.valid && task.editable)
    readonly property double durSec: Math.max(0.1, task.durationSec || 0.1)

    spacing: 20

    FileDialog {
        id: coverFileDialog
        title: "选择自定义封面图片 (JPEG / PNG)"
        nameFilters: ["图片文件 (*.jpg *.jpeg *.png)"]
        onAccepted: {
            f2oApp.setSelectedExternalCoverUrl(selectedFile)
            root.previewRev += 1
        }
    }

    // ---------------- Section 1: Cover Art & Video Frame Scrubber ----------------
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: "专辑封面与视频抽帧"
                color: theme.textPrimary
                font.pixelSize: 13
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            Text {
                text: task.coverMode === 1 ? "实时抽帧"
                    : task.coverMode === 0 ? "沿用原封面"
                    : task.coverMode === 2 ? "自定义图片" : "不嵌入"
                color: theme.textMuted
                font.pixelSize: 11
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 16

            Rectangle {
                Layout.preferredWidth: 128
                Layout.preferredHeight: 128
                radius: theme.radiusMd
                color: theme.surfaceAlt
                border.color: theme.borderStrong
                border.width: 1
                clip: true

                Image {
                    id: coverPreview
                    anchors.fill: parent
                    fillMode: Image.PreserveAspectCrop
                    cache: false
                    asynchronous: true
                    source: task.valid
                            ? f2oApp.buildCoverPreviewUrl(task.index,
                                                          task.coverFrameTimeSec || 0,
                                                          root.previewRev)
                            : ""
                }

                ColumnLayout {
                    anchors.centerIn: parent
                    visible: coverPreview.source.toString().length === 0
                    spacing: 6
                    StudioIcon {
                        Layout.alignment: Qt.AlignHCenter
                        width: 24; height: 24
                        name: "disc"
                        color: theme.textMuted
                    }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: task.coverMode === 3 ? "不嵌入封面" : "暂无封面"
                        color: theme.textMuted
                        font.pixelSize: 11
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 10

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
                            height: 30
                            width: lbl.implicitWidth + 18
                            radius: 15
                            opacity: modelData.enabled ? 1.0 : 0.4
                            color: selected ? theme.inkPill : theme.surfaceAlt
                            border.color: selected ? theme.inkPill : theme.border

                            Text {
                                id: lbl
                                anchors.centerIn: parent
                                text: modelData.label
                                color: selected ? theme.inkPillText : theme.textPrimary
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

                ColumnLayout {
                    visible: Boolean(task.coverMode === 1 && task.hasVideo)
                    Layout.fillWidth: true
                    spacing: 3

                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "抽帧时间点"; color: theme.textMuted; font.pixelSize: 11; Layout.fillWidth: true }
                        Text {
                            text: (task.coverFrameTimeSec || 0).toFixed(1) + "s / " + root.durSec.toFixed(1) + "s"
                            color: theme.accent
                            font.family: theme.fontMono
                            font.pixelSize: 11
                            font.weight: Font.Medium
                        }
                    }

                    StudioSlider {
                        theme: root.theme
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

                Text {
                    visible: !(task.coverMode === 1 && task.hasVideo)
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: "自动封装为 MP3 (ID3v2) / M4A / MP4 / FLAC 标准封面流，播放器原生显示"
                    color: theme.textMuted
                    font.pixelSize: 11
                }
            }
        }
    }

    Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

    // ---------------- Section 2: Metadata Tags ----------------
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text { Layout.fillWidth: true; text: "音频与媒体标签"; color: theme.textPrimary; font.pixelSize: 13; font.weight: Font.DemiBold }
                Text { Layout.fillWidth: true; text: "跨容器保留并覆写 ID3 / Vorbis / MP4 元数据"; color: theme.textMuted; font.pixelSize: 11 }
            }
            RowLayout {
                spacing: 8
                Text { text: "保留源标签"; color: theme.textSecondary; font.pixelSize: 11 }
                StudioSwitch {
                    theme: root.theme
                    enabled: root.isEditable
                    checked: Boolean(task.preserveMetadata)
                    onToggled: function(st) { f2oApp.updateSelectedOptions({ preserveMetadata: st }, false) }
                }
            }
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 12
            rowSpacing: 12

            Repeater {
                model: [
                    { key: "title", label: "标题 (Title)", prop: "metaTitle" },
                    { key: "artist", label: "艺术家 (Artist)", prop: "metaArtist" },
                    { key: "album", label: "专辑 (Album)", prop: "metaAlbum" },
                    { key: "date", label: "发行年份 (Date)", prop: "metaDate" },
                    { key: "genre", label: "流派 (Genre)", prop: "metaGenre" },
                    { key: "track", label: "音轨号 (Track)", prop: "metaTrack" }
                ]

                delegate: ColumnLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 4

                    Text {
                        text: modelData.label
                        color: theme.textSecondary
                        font.pixelSize: 11
                    }
                    TextField {
                        id: metaField
                        enabled: root.isEditable
                        Layout.fillWidth: true
                        implicitHeight: 36
                        leftPadding: 10
                        rightPadding: 10
                        text: task[modelData.prop] || ""
                        placeholderText: "保持默认"
                        placeholderTextColor: theme.textMuted
                        color: theme.textPrimary
                        font.pixelSize: 12
                        background: Rectangle {
                            color: theme.surfaceAlt
                            border.width: 1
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
