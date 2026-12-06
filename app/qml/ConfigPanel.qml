import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Flickable {
    id: root
    required property var theme
    property bool showMetadataSection: true
    property bool showCoreConfigSection: true
    property bool advancedExpanded: false

    readonly property var task: f2oApp.selectedTask
    readonly property bool isEditable: Boolean(task.valid && task.editable)

    clip: true
    contentWidth: width
    contentHeight: mainCol.implicitHeight + 16
    boundsBehavior: Flickable.StopAtBounds

    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

    ColumnLayout {
        id: mainCol
        width: root.width
        spacing: 12

        // Empty state placeholder when no file is selected
        Rectangle {
            visible: !task.valid
            Layout.fillWidth: true
            implicitHeight: 220
            radius: theme.radiusLg
            color: theme.surface
            border.color: theme.border

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 8
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "尚未选中媒体任务"
                    color: theme.textPrimary
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "拖入视频或音频后，可在此配置格式、无损直通、裁剪、压缩与封面标签"
                    color: theme.textMuted
                    font.pixelSize: 12
                }
            }
        }

        // Core Config & Presets
        ColumnLayout {
            visible: task.valid && root.showCoreConfigSection
            Layout.fillWidth: true
            spacing: 12

            // Live SmartPlanner Banner
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: planCol.implicitHeight + 18
                radius: theme.radiusLg
                color: !task.planValid ? theme.dangerSoft
                     : (task.isRemux ? theme.successSoft : theme.accentSoft)
                border.color: !task.planValid ? theme.danger
                            : (task.isRemux ? theme.success : theme.accent)

                ColumnLayout {
                    id: planCol
                    anchors.fill: parent
                    anchors.margins: 9
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: !task.planValid ? "执行计划受阻"
                                : (task.isRemux ? "智能无损直通已激活（秒级零损失）" : "FFmpeg 编解码管线就绪")
                            color: !task.planValid ? theme.danger
                                 : (task.isRemux ? theme.success : theme.accent)
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                            Layout.fillWidth: true
                        }
                        Text {
                            text: task.fileName || ""
                            color: theme.textSecondary
                            font.pixelSize: 11
                            elide: Text.ElideMiddle
                            Layout.maximumWidth: 180
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        text: task.planSummary || ""
                        color: theme.textPrimary
                        font.pixelSize: 11
                        wrapMode: Text.WordWrap
                    }

                    Repeater {
                        model: task.warnings || []
                        delegate: Text {
                            required property string modelData
                            Layout.fillWidth: true
                            text: "提示: " + modelData
                            color: theme.warning
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }

            // Curated Presets Card
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: presetCol.implicitHeight + 22
                radius: theme.radiusLg
                color: theme.surface
                border.color: theme.border

                ColumnLayout {
                    id: presetCol
                    anchors.fill: parent
                    anchors.margins: 11
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: "场景化快捷预设"
                            color: theme.textPrimary
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                            Layout.fillWidth: true
                        }
                        CheckBox {
                            id: applyAllPresetCheck
                            text: "同步应用到全部队列"
                            checked: false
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
                        }
                    }

                    Flow {
                        id: presetFlow
                        Layout.fillWidth: true
                        spacing: 8

                        Repeater {
                            model: f2oApp.presetsForCurrentMode
                            delegate: Rectangle {
                                required property var modelData
                                width: presetFlow.width > 420 ? Math.floor((presetFlow.width - 8) / 2) : presetFlow.width
                                height: pInner.implicitHeight + 14
                                radius: theme.radiusMd
                                color: pArea.containsMouse ? theme.surfaceHover : theme.surfaceAlt
                                border.color: pArea.containsMouse ? theme.accent : theme.border

                                ColumnLayout {
                                    id: pInner
                                    anchors.fill: parent
                                    anchors.margins: 7
                                    spacing: 3

                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text {
                                            text: modelData.name
                                            color: theme.textPrimary
                                            font.pixelSize: 12
                                            font.weight: Font.DemiBold
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                        Rectangle {
                                            height: 18
                                            width: bLbl.implicitWidth + 10
                                            radius: 4
                                            color: theme.accentSoft
                                            Text {
                                                id: bLbl
                                                anchors.centerIn: parent
                                                text: modelData.badge
                                                color: theme.accent
                                                font.pixelSize: 10
                                            }
                                        }
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.description
                                        color: theme.textMuted
                                        font.pixelSize: 10
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                MouseArea {
                                    id: pArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    enabled: root.isEditable
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: f2oApp.applyPreset(modelData.id, applyAllPresetCheck.checked)
                                }
                            }
                        }
                    }
                }
            }

            // Target Format & Smart Remux Card
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: fmtCol.implicitHeight + 22
                radius: theme.radiusLg
                color: theme.surface
                border.color: theme.border

                ColumnLayout {
                    id: fmtCol
                    anchors.fill: parent
                    anchors.margins: 11
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: "目标输出格式"
                            color: theme.textPrimary
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                            Layout.fillWidth: true
                        }
                        CheckBox {
                            enabled: root.isEditable
                            checked: Boolean(task.smartRemux)
                            text: "智能无损直通"
                            indicator: Rectangle {
                                implicitWidth: 16; implicitHeight: 16
                                x: parent.leftPadding
                                y: parent.height / 2 - height / 2
                                radius: 4
                                color: parent.checked ? theme.success : theme.surfaceAlt
                                border.color: parent.checked ? theme.success : theme.borderStrong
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
                                color: theme.success
                                font.pixelSize: 12
                                font.weight: Font.Medium
                                leftPadding: parent.indicator.width + 6
                                verticalAlignment: Text.AlignVCenter
                            }
                            onToggled: f2oApp.updateSelectedOptions({ smartRemux: checked }, false)
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: 6

                        Repeater {
                            model: task.mode === 0
                                   ? ["mp4", "mkv", "mov", "webm", "avi"]
                                   : ["m4a", "mp3", "flac", "wav", "opus", "ogg"]

                            delegate: Rectangle {
                                required property string modelData
                                readonly property bool selected: (task.targetContainer || "").toLowerCase() === modelData
                                height: 28
                                width: 58
                                radius: theme.radiusSm
                                color: selected ? theme.accent : theme.surfaceAlt
                                border.color: selected ? theme.accent : theme.border

                                Text {
                                    anchors.centerIn: parent
                                    text: modelData.toUpperCase()
                                    color: selected ? "#FFFFFF" : theme.textPrimary
                                    font.pixelSize: 11
                                    font.weight: selected ? Font.DemiBold : Font.Normal
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    enabled: root.isEditable
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: f2oApp.updateSelectedOptions({ targetContainer: modelData }, false)
                                }
                            }
                        }
                    }

                    // Collapsible Advanced Parameters Header
                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: root.advancedExpanded ? "▾ 进阶编解码参数（已展开）" : "▸ 进阶编解码参数（分辨率 / 码率 / 编码器 / 采样率 / 响度）"
                            color: theme.accent
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            Layout.fillWidth: true
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.advancedExpanded = !root.advancedExpanded
                            }
                        }
                    }

                    // Advanced Video + Audio Controls
                    ColumnLayout {
                        visible: root.advancedExpanded
                        Layout.fillWidth: true
                        spacing: 10

                        // Video advanced options
                        GridLayout {
                            visible: task.mode === 0 && task.hasVideo
                            Layout.fillWidth: true
                            columns: 2
                            columnSpacing: 10
                            rowSpacing: 8

                            // Video Encoder
                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 3
                                Text { text: "视频编码器"; color: theme.textMuted; font.pixelSize: 11 }
                                ComboBox {
                                    id: vEncBox
                                    enabled: root.isEditable
                                    Layout.fillWidth: true
                                    implicitHeight: 30
                                    model: f2oApp.videoEncoders
                                    textRole: "label"
                                    currentIndex: {
                                        var arr = f2oApp.videoEncoders
                                        for (var i = 0; i < arr.length; ++i) {
                                            if (arr[i].name === task.videoEncoder) return i
                                        }
                                        return 0
                                    }
                                    onActivated: {
                                        var item = f2oApp.videoEncoders[currentIndex]
                                        if (item) {
                                            f2oApp.updateSelectedOptions({
                                                videoEncoder: item.name,
                                                smartRemux: item.name === "auto" ? task.smartRemux : false
                                            }, false)
                                        }
                                    }
                                }
                            }

                            // Resolution Quick Picker
                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 3
                                Text { text: "输出分辨率"; color: theme.textMuted; font.pixelSize: 11 }
                                ComboBox {
                                    enabled: root.isEditable
                                    Layout.fillWidth: true
                                    implicitHeight: 30
                                    model: ["保持原分辨率", "2160p (4K)", "1080p (Full HD)", "720p (HD)", "480p (SD)"]
                                    currentIndex: task.height === 2160 ? 1
                                                : task.height === 1080 ? 2
                                                : task.height === 720 ? 3
                                                : task.height === 480 ? 4 : 0
                                    onActivated: {
                                        var heights = [0, 2160, 1080, 720, 480]
                                        f2oApp.updateSelectedOptions({ width: 0, height: heights[currentIndex] }, false)
                                    }
                                }
                            }

                            // CRF Quality Slider
                            ColumnLayout {
                                visible: task.qualityMode === 0
                                Layout.fillWidth: true; spacing: 2
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text { text: "画质 CRF (越小越清晰)"; color: theme.textMuted; font.pixelSize: 11; Layout.fillWidth: true }
                                    Text { text: String(task.crf || 22); color: theme.accent; font.pixelSize: 11; font.weight: Font.DemiBold }
                                }
                                Slider {
                                    enabled: root.isEditable
                                    Layout.fillWidth: true
                                    from: 14; to: 36; stepSize: 1
                                    value: task.crf || 22
                                    onMoved: f2oApp.updateSelectedOptions({ crf: Math.round(value), smartRemux: false }, false)
                                }
                            }

                            // FPS Selector
                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 3
                                Text { text: "输出帧率 (FPS)"; color: theme.textMuted; font.pixelSize: 11 }
                                ComboBox {
                                    enabled: root.isEditable
                                    Layout.fillWidth: true
                                    implicitHeight: 30
                                    model: ["保持原帧率", "60 fps", "30 fps", "25 fps", "24 fps"]
                                    currentIndex: task.fps === 60 ? 1
                                                : task.fps === 30 ? 2
                                                : task.fps === 25 ? 3
                                                : task.fps === 24 ? 4 : 0
                                    onActivated: {
                                        var vals = [0, 60, 30, 25, 24]
                                        f2oApp.updateSelectedOptions({ fps: vals[currentIndex] }, false)
                                    }
                                }
                            }
                        }

                        // Audio advanced options
                        GridLayout {
                            visible: Boolean(!task.stripAudio && task.hasAudio)
                            Layout.fillWidth: true
                            columns: 2
                            columnSpacing: 10
                            rowSpacing: 8

                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 3
                                Text { text: "音频编码器"; color: theme.textMuted; font.pixelSize: 11 }
                                ComboBox {
                                    enabled: root.isEditable
                                    Layout.fillWidth: true
                                    implicitHeight: 30
                                    model: f2oApp.audioEncoders
                                    textRole: "label"
                                    currentIndex: {
                                        var arr = f2oApp.audioEncoders
                                        for (var i = 0; i < arr.length; ++i) {
                                            if (arr[i].name === task.audioEncoder) return i
                                        }
                                        return 0
                                    }
                                    onActivated: {
                                        var item = f2oApp.audioEncoders[currentIndex]
                                        if (item) {
                                            f2oApp.updateSelectedOptions({ audioEncoder: item.name }, false)
                                        }
                                    }
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 3
                                Text { text: "音频码率"; color: theme.textMuted; font.pixelSize: 11 }
                                ComboBox {
                                    enabled: root.isEditable
                                    Layout.fillWidth: true
                                    implicitHeight: 30
                                    model: ["320 kbps (极高)", "256 kbps (高)", "192 kbps (推荐)", "128 kbps (标准)", "96 kbps (语音)"]
                                    currentIndex: task.audioBitrateKbps === 320 ? 0
                                                : task.audioBitrateKbps === 256 ? 1
                                                : task.audioBitrateKbps === 128 ? 3
                                                : task.audioBitrateKbps === 96 ? 4 : 2
                                    onActivated: {
                                        var kbps = [320, 256, 192, 128, 96]
                                        f2oApp.updateSelectedOptions({ audioBitrateKbps: kbps[currentIndex] }, false)
                                    }
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 3
                                Text { text: "采样率"; color: theme.textMuted; font.pixelSize: 11 }
                                ComboBox {
                                    enabled: root.isEditable
                                    Layout.fillWidth: true
                                    implicitHeight: 30
                                    model: ["保持原采样率", "48000 Hz", "44100 Hz", "32000 Hz", "24000 Hz"]
                                    currentIndex: task.sampleRate === 48000 ? 1
                                                : task.sampleRate === 44100 ? 2
                                                : task.sampleRate === 32000 ? 3
                                                : task.sampleRate === 24000 ? 4 : 0
                                    onActivated: {
                                        var srs = [0, 48000, 44100, 32000, 24000]
                                        f2oApp.updateSelectedOptions({ sampleRate: srs[currentIndex] }, false)
                                    }
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 3
                                Text { text: "声道布局"; color: theme.textMuted; font.pixelSize: 11 }
                                ComboBox {
                                    enabled: root.isEditable
                                    Layout.fillWidth: true
                                    implicitHeight: 30
                                    model: ["保持原声道", "立体声 (2.0)", "单声道 (1.0)"]
                                    currentIndex: task.channels === 2 ? 1 : (task.channels === 1 ? 2 : 0)
                                    onActivated: {
                                        var chs = [0, 2, 1]
                                        f2oApp.updateSelectedOptions({ channels: chs[currentIndex] }, false)
                                    }
                                }
                            }
                        }

                        // EBU R128 Loudnorm toggle
                        RowLayout {
                            visible: Boolean(!task.stripAudio && task.hasAudio)
                            Layout.fillWidth: true
                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 2
                                Text { text: "音频响度标准化 (EBU R128 loudnorm)"; color: theme.textPrimary; font.pixelSize: 12 }
                                Text { text: "通过 libavfilter 自动均衡音量至 -16 LUFS，避免忽大忽小"; color: theme.textMuted; font.pixelSize: 10 }
                            }
                            Switch {
                                enabled: root.isEditable
                                checked: Boolean(task.normalizeLoudness)
                                onToggled: f2oApp.updateSelectedOptions({ normalizeLoudness: checked }, false)
                            }
                        }
                    }
                }
            }

            // Trim, Mute, and Target File Size Section
            TrimAndTargetSection {
                Layout.fillWidth: true
                theme: root.theme
                task: root.task
            }
        }

        // Metadata & Cover Art Section
        MetadataCoverEditor {
            visible: task.valid && root.showMetadataSection
            Layout.fillWidth: true
            theme: root.theme
            task: root.task
        }
    }
}
