import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    required property var theme
    required property var task

    readonly property bool isEditable: task.valid && task.editable
    readonly property double durSec: Math.max(0.1, task.durationSec || 0.1)

    color: theme.surface
    radius: theme.radiusLg
    border.color: theme.border
    border.width: 1
    implicitHeight: contentCol.implicitHeight + 24

    function fmtSec(s) {
        var total = Math.max(0, Math.round(s))
        var m = Math.floor(total / 60)
        var sec = total % 60
        return (m < 10 ? "0" : "") + m + ":" + (sec < 10 ? "0" : "") + sec
    }

    ColumnLayout {
        id: contentCol
        anchors.fill: parent
        anchors.margins: 12
        spacing: 12

        Text {
            text: "预处理：裁剪 / 静音 / 按体积压缩"
            color: theme.textPrimary
            font.pixelSize: 13
            font.weight: Font.DemiBold
        }

        // 1. Time Range Trim
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 6

            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: "起止时间裁剪"
                    color: theme.textPrimary
                    font.pixelSize: 12
                    Layout.fillWidth: true
                }
                Text {
                    visible: Boolean(task.trimEnabled)
                    text: root.fmtSec(task.startSec || 0) + " → " + root.fmtSec(task.endSec || root.durSec)
                          + "  (" + Math.max(0, (task.endSec || root.durSec) - (task.startSec || 0)).toFixed(1) + "s)"
                    color: theme.accent
                    font.pixelSize: 11
                    font.weight: Font.Medium
                }
                Switch {
                    id: trimCheck
                    enabled: root.isEditable
                    checked: Boolean(task.trimEnabled)
                    indicator: Rectangle {
                        implicitWidth: 38; implicitHeight: 20; radius: 10
                        x: parent.leftPadding; y: parent.height / 2 - height / 2
                        color: parent.checked ? theme.accent : theme.surfaceAlt
                        border.color: parent.checked ? theme.accent : theme.borderStrong
                        Rectangle {
                            x: parent.parent.checked ? parent.width - width - 2 : 2
                            y: 2; width: 16; height: 16; radius: 8
                            color: "#FFFFFF"
                            Behavior on x { NumberAnimation { duration: 120 } }
                        }
                    }
                    onToggled: {
                        f2oApp.updateSelectedOptions({
                            trimEnabled: checked,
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
                from: 0.0
                to: root.durSec
                stepSize: 0.1
                first.value: task.startSec || 0.0
                second.value: task.endSec || root.durSec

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

        Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

        // 2. Strip Audio (Mute)
        RowLayout {
            Layout.fillWidth: true
            visible: Boolean(task.mode === 0 && task.hasVideo)

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    text: "去除视频原声（静音）"
                    color: theme.textPrimary
                    font.pixelSize: 12
                }
                Text {
                    Layout.fillWidth: true
                    text: "仅保留视频画面，输出无音轨文件"
                    color: theme.textMuted
                    font.pixelSize: 11
                }
            }

            Switch {
                enabled: root.isEditable
                checked: Boolean(task.stripAudio)
                indicator: Rectangle {
                    implicitWidth: 38; implicitHeight: 20; radius: 10
                    x: parent.leftPadding; y: parent.height / 2 - height / 2
                    color: parent.checked ? theme.accent : theme.surfaceAlt
                    border.color: parent.checked ? theme.accent : theme.borderStrong
                    Rectangle {
                        x: parent.parent.checked ? parent.width - width - 2 : 2
                        y: 2; width: 16; height: 16; radius: 8
                        color: "#FFFFFF"
                        Behavior on x { NumberAnimation { duration: 120 } }
                    }
                }
                onToggled: f2oApp.updateSelectedOptions({ stripAudio: checked }, false)
            }
        }

        Rectangle {
            visible: Boolean(task.mode === 0 && task.hasVideo)
            Layout.fillWidth: true; height: 1; color: theme.border
        }

        // 3. Target File Size Compression
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        Layout.fillWidth: true
                        text: "按目标文件大小压缩（自适应码率）"
                        color: theme.textPrimary
                        font.pixelSize: 12
                    }
                    Text {
                        text: "精准计算音视频码率预算，适配微信 / 邮件 / 社区大小限制"
                        color: theme.textMuted
                        font.pixelSize: 11
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
                Switch {
                    enabled: root.isEditable
                    checked: (task.qualityMode === 2)
                    indicator: Rectangle {
                        implicitWidth: 38; implicitHeight: 20; radius: 10
                        x: parent.leftPadding; y: parent.height / 2 - height / 2
                        color: parent.checked ? theme.accent : theme.surfaceAlt
                        border.color: parent.checked ? theme.accent : theme.borderStrong
                        Rectangle {
                            x: parent.parent.checked ? parent.width - width - 2 : 2
                            y: 2; width: 16; height: 16; radius: 8
                            color: "#FFFFFF"
                            Behavior on x { NumberAnimation { duration: 120 } }
                        }
                    }
                    onToggled: {
                        if (checked) {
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
                spacing: 8

                Text { text: "目标体积 (MB):"; color: theme.textSecondary; font.pixelSize: 12 }
                TextField {
                    id: sizeInput
                    enabled: root.isEditable
                    Layout.preferredWidth: 88
                    text: (task.targetSizeMb > 0 ? Number(task.targetSizeMb).toFixed(2) : "10.00")
                    color: theme.textPrimary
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

                CheckBox {
                    enabled: root.isEditable
                    visible: task.mode === 0
                    text: "2-Pass 精准控码"
                    checked: Boolean(task.twoPass)
                    contentItem: Text {
                        text: parent.text
                        color: theme.textSecondary
                        font.pixelSize: 12
                        leftPadding: parent.indicator.width + 6
                        verticalAlignment: Text.AlignVCenter
                    }
                    onToggled: f2oApp.updateSelectedOptions({ twoPass: checked }, false)
                }
            }

            Text {
                visible: task.qualityMode === 2 && task.planValid
                text: "预算码率：视频 " + (task.plannedVideoBitrateKbps || 0) + " kbps · 音频 "
                      + (task.plannedAudioBitrateKbps || 0) + " kbps"
                color: theme.accent
                font.pixelSize: 11
            }
        }
    }
}
