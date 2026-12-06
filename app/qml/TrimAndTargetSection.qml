import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    required property var theme
    required property var task

    readonly property bool isEditable: Boolean(task.valid && task.editable)
    readonly property double durSec: Math.max(0.1, task.durationSec || 0.1)

    spacing: 20

    function fmtSec(s) {
        var total = Math.max(0, Math.round(s))
        var m = Math.floor(total / 60)
        var sec = total % 60
        return (m < 10 ? "0" : "") + m + ":" + (sec < 10 ? "0" : "") + sec
    }

    // ---------------- Section 1: Video Quality, Resolution & FPS ----------------
    ColumnLayout {
        visible: Boolean(task.mode === 0 && task.hasVideo)
        Layout.fillWidth: true
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: "画面与清晰度"
                color: theme.textPrimary
                font.pixelSize: 13
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            Text {
                visible: Boolean(task.srcWidth > 0)
                text: (task.srcWidth || 0) + "x" + (task.srcHeight || 0)
                color: theme.textMuted
                font.family: theme.fontMono
                font.pixelSize: 11
            }
        }

        // Intuitive Quality Tiers
        ColumnLayout {
            visible: task.qualityMode === 0
            Layout.fillWidth: true
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                Text { text: "画质档位"; color: theme.textSecondary; font.pixelSize: 11; Layout.fillWidth: true }
                Text {
                    text: "CRF " + (task.crf || 22) + (task.crf <= 17 ? " · 母带极清"
                                                      : task.crf <= 21 ? " · 高清推荐"
                                                      : task.crf <= 25 ? " · 体积均衡"
                                                      : " · 轻巧压缩")
                    color: theme.accent
                    font.family: theme.fontMono
                    font.pixelSize: 11
                    font.weight: Font.Medium
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Repeater {
                    model: [
                        { label: "母带极清", sub: "CRF 16", crf: 16 },
                        { label: "高清推荐", sub: "CRF 20", crf: 20 },
                        { label: "体积均衡", sub: "CRF 24", crf: 24 },
                        { label: "轻巧压缩", sub: "CRF 28", crf: 28 }
                    ]
                    delegate: Rectangle {
                        required property var modelData
                        readonly property bool active: Math.abs((task.crf || 22) - modelData.crf) <= 1
                        Layout.fillWidth: true
                        height: 46
                        radius: theme.radiusMd
                        color: active ? theme.accentSoft : theme.surfaceAlt
                        border.color: active ? theme.accent : theme.border
                        scale: qMa.pressed ? 0.97 : 1.0
                        Behavior on scale { NumberAnimation { duration: 90 } }

                        ColumnLayout {
                            anchors.centerIn: parent
                            spacing: 2
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: modelData.label
                                color: active ? theme.accent : theme.textPrimary
                                font.pixelSize: 11
                                font.weight: active ? Font.DemiBold : Font.Normal
                            }
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: modelData.sub
                                color: active ? theme.accent : theme.textMuted
                                font.family: theme.fontMono
                                font.pixelSize: 9
                            }
                        }

                        MouseArea {
                            id: qMa
                            anchors.fill: parent
                            enabled: root.isEditable
                            cursorShape: Qt.PointingHandCursor
                            onClicked: f2oApp.updateSelectedOptions({ crf: modelData.crf, smartRemux: false }, false)
                        }
                    }
                }
            }

            StudioSlider {
                theme: root.theme
                enabled: root.isEditable
                Layout.fillWidth: true
                from: 14; to: 34; stepSize: 1
                value: task.crf || 22
                onMoved: f2oApp.updateSelectedOptions({ crf: Math.round(value), smartRemux: false }, false)
            }
        }

        // Resolution Quick Pills
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 6
            Text { text: "输出分辨率"; color: theme.textSecondary; font.pixelSize: 11 }
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: [
                        { label: "原画", h: 0 },
                        { label: "4K", h: 2160 },
                        { label: "1080p", h: 1080 },
                        { label: "720p", h: 720 },
                        { label: "480p", h: 480 }
                    ]
                    delegate: Rectangle {
                        required property var modelData
                        readonly property bool active: (task.height || 0) === modelData.h
                        Layout.fillWidth: true
                        height: 32
                        radius: theme.radiusSm
                        color: active ? theme.inkPill : theme.surfaceAlt
                        border.color: active ? theme.inkPill : theme.border
                        Text {
                            anchors.centerIn: parent
                            text: modelData.label
                            color: active ? theme.inkPillText : theme.textPrimary
                            font.family: modelData.h > 0 ? theme.fontMono : theme.fontSans
                            font.pixelSize: 11
                            font.weight: active ? Font.DemiBold : Font.Normal
                        }
                        MouseArea {
                            anchors.fill: parent
                            enabled: root.isEditable
                            cursorShape: Qt.PointingHandCursor
                            onClicked: f2oApp.updateSelectedOptions({ width: 0, height: modelData.h }, false)
                        }
                    }
                }
            }
        }

        // FPS & Encoder Row
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 5
                Text { text: "输出帧率 (FPS)"; color: theme.textSecondary; font.pixelSize: 11 }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 5
                    Repeater {
                        model: [
                            { label: "原帧率", fps: 0 },
                            { label: "60", fps: 60 },
                            { label: "30", fps: 30 },
                            { label: "24", fps: 24 }
                        ]
                        delegate: Rectangle {
                            required property var modelData
                            readonly property bool active: Math.round(task.fps || 0) === modelData.fps
                            Layout.fillWidth: true
                            height: 34
                            radius: theme.radiusSm
                            color: active ? theme.inkPill : theme.surfaceAlt
                            border.color: active ? theme.inkPill : theme.border
                            Text {
                                anchors.centerIn: parent
                                text: modelData.label
                                color: active ? theme.inkPillText : theme.textPrimary
                                font.family: modelData.fps > 0 ? theme.fontMono : theme.fontSans
                                font.pixelSize: 11
                                font.weight: active ? Font.DemiBold : Font.Normal
                            }
                            MouseArea {
                                anchors.fill: parent
                                enabled: root.isEditable
                                cursorShape: Qt.PointingHandCursor
                                onClicked: f2oApp.updateSelectedOptions({ fps: modelData.fps }, false)
                            }
                        }
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 5
                Text { text: "视频编码器"; color: theme.textSecondary; font.pixelSize: 11 }
                StudioComboBox {
                    theme: root.theme
                    enabled: root.isEditable
                    Layout.fillWidth: true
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
        }
    }

    Rectangle {
        visible: Boolean(task.mode === 0 && task.hasVideo)
        Layout.fillWidth: true; height: 1; color: theme.border
    }

    // ---------------- Section 2: Trim & Target File Size ----------------
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 14

        Text {
            text: "时间裁剪与体积控制"
            color: theme.textPrimary
            font.pixelSize: 13
            font.weight: Font.DemiBold
        }

        // Range Trim Row
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text { Layout.fillWidth: true; text: "起止时间裁剪"; color: theme.textPrimary; font.pixelSize: 12 }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        font.family: theme.fontMono
                        text: Boolean(task.trimEnabled)
                              ? (root.fmtSec(task.startSec || 0) + " -> " + root.fmtSec(task.endSec || root.durSec)
                                 + "  (" + Math.max(0, (task.endSec || root.durSec) - (task.startSec || 0)).toFixed(1) + "s)")
                              : ("总时长 " + root.fmtSec(root.durSec) + " · 开启后可截取指定片段")
                        color: Boolean(task.trimEnabled) ? theme.accent : theme.textMuted
                        font.pixelSize: 11
                    }
                }
                StudioSwitch {
                    theme: root.theme
                    enabled: root.isEditable
                    checked: Boolean(task.trimEnabled)
                    onToggled: function(newState) {
                        f2oApp.updateSelectedOptions({
                            trimEnabled: newState,
                            startSec: 0.0,
                            endSec: root.durSec
                        }, false)
                    }
                }
            }

            RangeSlider {
                id: trimSlider
                visible: Boolean(task.trimEnabled)
                enabled: root.isEditable
                Layout.fillWidth: true
                implicitHeight: 28
                from: 0.0
                to: root.durSec
                stepSize: 0.1
                first.value: task.startSec || 0.0
                second.value: task.endSec || root.durSec

                background: Rectangle {
                    x: trimSlider.leftPadding
                    y: trimSlider.topPadding + trimSlider.availableHeight / 2 - height / 2
                    width: trimSlider.availableWidth
                    height: 5
                    radius: 2.5
                    color: theme.trackBg

                    Rectangle {
                        x: trimSlider.first.visualPosition * parent.width
                        width: (trimSlider.second.visualPosition - trimSlider.first.visualPosition) * parent.width
                        height: parent.height
                        radius: 2.5
                        color: theme.accent
                    }
                }

                first.handle: Rectangle {
                    x: trimSlider.leftPadding + trimSlider.first.visualPosition * (trimSlider.availableWidth - width)
                    y: trimSlider.topPadding + trimSlider.availableHeight / 2 - height / 2
                    width: 16; height: 16; radius: 8
                    color: "#FFFFFF"
                    border.width: 1.5
                    border.color: trimSlider.first.pressed ? theme.accent : theme.borderStrong
                }

                second.handle: Rectangle {
                    x: trimSlider.leftPadding + trimSlider.second.visualPosition * (trimSlider.availableWidth - width)
                    y: trimSlider.topPadding + trimSlider.availableHeight / 2 - height / 2
                    width: 16; height: 16; radius: 8
                    color: "#FFFFFF"
                    border.width: 1.5
                    border.color: trimSlider.second.pressed ? theme.accent : theme.borderStrong
                }

                first.onMoved: {
                    f2oApp.updateSelectedOptions({
                        startSec: Number(first.value.toFixed(1)),
                        endSec: Number(Math.max(first.value + 0.2, second.value).toFixed(1))
                    }, false)
                }
                second.onMoved: {
                    f2oApp.updateSelectedOptions({
                        startSec: Number(Math.min(first.value, second.value - 0.2).toFixed(1)),
                        endSec: Number(second.value.toFixed(1))
                    }, false)
                }
            }
        }

        // Target File Size
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text { Layout.fillWidth: true; text: "按目标体积压缩"; color: theme.textPrimary; font.pixelSize: 12 }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: "自适应码率预算并支持 2-Pass 精准命中体积上限"
                        color: theme.textMuted
                        font.pixelSize: 11
                    }
                }
                StudioSwitch {
                    theme: root.theme
                    enabled: root.isEditable
                    checked: task.qualityMode === 2
                    onToggled: function(newState) {
                        if (newState) {
                            var defaultMb = Math.max(0.5, Number(((task.durationSec || 10) * 0.12).toFixed(1)))
                            f2oApp.updateSelectedOptions({
                                qualityMode: 2,
                                smartRemux: false,
                                targetSizeMb: (task.targetSizeMb > 0.1) ? task.targetSizeMb : defaultMb
                            }, false)
                        } else {
                            f2oApp.updateSelectedOptions({ qualityMode: 0 }, false)
                        }
                    }
                }
            }

            RowLayout {
                visible: task.qualityMode === 2
                Layout.fillWidth: true
                spacing: 6

                Repeater {
                    model: [
                        { label: "微信 25MB", mb: 25.0 },
                        { label: "邮件 10MB", mb: 10.0 },
                        { label: "社区 8MB", mb: 8.0 },
                        { label: "轻享 2MB", mb: 2.0 }
                    ]
                    delegate: Rectangle {
                        required property var modelData
                        readonly property bool active: Math.abs((task.targetSizeMb || 0) - modelData.mb) < 0.05
                        Layout.fillWidth: true
                        height: 30
                        radius: theme.radiusSm
                        color: active ? theme.accentSoft : theme.surfaceAlt
                        border.color: active ? theme.accent : theme.border
                        Text {
                            anchors.centerIn: parent
                            text: modelData.label
                            color: active ? theme.accent : theme.textPrimary
                            font.pixelSize: 11
                            font.weight: active ? Font.DemiBold : Font.Normal
                        }
                        MouseArea {
                            anchors.fill: parent
                            enabled: root.isEditable
                            cursorShape: Qt.PointingHandCursor
                            onClicked: f2oApp.updateSelectedOptions({ targetSizeMb: modelData.mb }, false)
                        }
                    }
                }
            }

            RowLayout {
                visible: task.qualityMode === 2
                Layout.fillWidth: true
                spacing: 10

                Text { text: "自定义 (MB)"; color: theme.textSecondary; font.pixelSize: 11 }
                TextField {
                    id: sizeInput
                    enabled: root.isEditable
                    Layout.preferredWidth: 86
                    implicitHeight: 32
                    text: (task.targetSizeMb > 0 ? Number(task.targetSizeMb).toFixed(2) : "10.00")
                    color: theme.textPrimary
                    font.family: theme.fontMono
                    font.pixelSize: 12
                    background: Rectangle {
                        color: theme.surfaceAlt
                        border.color: sizeInput.activeFocus ? theme.accent : theme.border
                        radius: theme.radiusSm
                    }
                    onEditingFinished: {
                        var v = parseFloat(text)
                        if (!isNaN(v) && v > 0.05) {
                            f2oApp.updateSelectedOptions({ targetSizeMb: v }, false)
                        }
                    }
                }

                Item { Layout.fillWidth: true }

                RowLayout {
                    visible: task.mode === 0
                    spacing: 8
                    Text { text: "2-Pass 精准控码"; color: theme.textSecondary; font.pixelSize: 11 }
                    StudioSwitch {
                        theme: root.theme
                        enabled: root.isEditable
                        checked: Boolean(task.twoPass)
                        onToggled: function(st) { f2oApp.updateSelectedOptions({ twoPass: st }, false) }
                    }
                }
            }

            Text {
                visible: task.qualityMode === 2 && Boolean(task.planValid)
                text: "VIDEO " + (task.plannedVideoBitrateKbps || 0) + " kbps  ·  AUDIO "
                      + (task.plannedAudioBitrateKbps || 0) + " kbps"
                color: theme.accent
                font.family: theme.fontMono
                font.pixelSize: 11
            }
        }
    }

    Rectangle {
        visible: Boolean(task.hasAudio)
        Layout.fillWidth: true; height: 1; color: theme.border
    }

    // ---------------- Section 3: Audio & Loudness ----------------
    ColumnLayout {
        visible: Boolean(task.hasAudio)
        Layout.fillWidth: true
        spacing: 12

        Text {
            text: "音频与响度处理"
            color: theme.textPrimary
            font.pixelSize: 13
            font.weight: Font.DemiBold
        }

        RowLayout {
            visible: Boolean(task.mode === 0 && task.hasVideo)
            Layout.fillWidth: true
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text { Layout.fillWidth: true; text: "去除视频原声（静音）"; color: theme.textPrimary; font.pixelSize: 12 }
                Text { Layout.fillWidth: true; text: "剥离音轨，仅保留画面流"; color: theme.textMuted; font.pixelSize: 11 }
            }
            StudioSwitch {
                theme: root.theme
                enabled: root.isEditable
                checked: Boolean(task.stripAudio)
                onToggled: function(st) { f2oApp.updateSelectedOptions({ stripAudio: st }, false) }
            }
        }

        ColumnLayout {
            visible: Boolean(!task.stripAudio)
            Layout.fillWidth: true
            spacing: 6
            Text { text: "音频码率"; color: theme.textSecondary; font.pixelSize: 11 }
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: [
                        { label: "320k", kbps: 320 },
                        { label: "256k", kbps: 256 },
                        { label: "192k", kbps: 192 },
                        { label: "128k", kbps: 128 },
                        { label: "96k", kbps: 96 }
                    ]
                    delegate: Rectangle {
                        required property var modelData
                        readonly property bool active: (task.audioBitrateKbps || 192) === modelData.kbps
                        Layout.fillWidth: true
                        height: 30
                        radius: theme.radiusSm
                        color: active ? theme.inkPill : theme.surfaceAlt
                        border.color: active ? theme.inkPill : theme.border
                        Text {
                            anchors.centerIn: parent
                            text: modelData.label
                            color: active ? theme.inkPillText : theme.textPrimary
                            font.family: theme.fontMono
                            font.pixelSize: 11
                            font.weight: active ? Font.DemiBold : Font.Normal
                        }
                        MouseArea {
                            anchors.fill: parent
                            enabled: root.isEditable
                            cursorShape: Qt.PointingHandCursor
                            onClicked: f2oApp.updateSelectedOptions({ audioBitrateKbps: modelData.kbps }, false)
                        }
                    }
                }
            }
        }

        RowLayout {
            visible: Boolean(!task.stripAudio)
            Layout.fillWidth: true
            spacing: 8

            ColumnLayout {
                Layout.fillWidth: true; spacing: 4
                Text { text: "编码器"; color: theme.textSecondary; font.pixelSize: 11 }
                StudioComboBox {
                    theme: root.theme
                    enabled: root.isEditable
                    Layout.fillWidth: true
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
                        if (item) f2oApp.updateSelectedOptions({ audioEncoder: item.name }, false)
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true; spacing: 4
                Text { text: "采样率"; color: theme.textSecondary; font.pixelSize: 11 }
                StudioComboBox {
                    theme: root.theme
                    enabled: root.isEditable
                    Layout.fillWidth: true
                    model: ["保持原采样", "48 kHz", "44.1 kHz", "32 kHz"]
                    currentIndex: task.sampleRate === 48000 ? 1
                                : task.sampleRate === 44100 ? 2
                                : task.sampleRate === 32000 ? 3 : 0
                    onActivated: {
                        var srs = [0, 48000, 44100, 32000]
                        f2oApp.updateSelectedOptions({ sampleRate: srs[currentIndex] }, false)
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true; spacing: 4
                Text { text: "声道"; color: theme.textSecondary; font.pixelSize: 11 }
                StudioComboBox {
                    theme: root.theme
                    enabled: root.isEditable
                    Layout.fillWidth: true
                    model: ["保持原声道", "立体声", "单声道"]
                    currentIndex: task.channels === 2 ? 1 : (task.channels === 1 ? 2 : 0)
                    onActivated: {
                        var chs = [0, 2, 1]
                        f2oApp.updateSelectedOptions({ channels: chs[currentIndex] }, false)
                    }
                }
            }
        }

        RowLayout {
            visible: Boolean(!task.stripAudio)
            Layout.fillWidth: true
            ColumnLayout {
                Layout.fillWidth: true; spacing: 2
                Text { Layout.fillWidth: true; text: "响度标准化 (EBU R128)"; color: theme.textPrimary; font.pixelSize: 12 }
                Text { Layout.fillWidth: true; text: "自动均衡音量至 -16 LUFS，听感平稳不突兀"; color: theme.textMuted; font.pixelSize: 11 }
            }
            StudioSwitch {
                theme: root.theme
                enabled: root.isEditable
                checked: Boolean(task.normalizeLoudness)
                onToggled: function(st) { f2oApp.updateSelectedOptions({ normalizeLoudness: st }, false) }
            }
        }
    }
}
