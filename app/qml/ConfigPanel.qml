import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    required property var theme
    property int activeTab: initialInspectorTab >= 0 ? initialInspectorTab : 0
    property bool showTabHeader: true
    signal requestChooseOutputDir()

    readonly property var task: f2oApp.selectedTask
    readonly property bool isEditable: Boolean(task.valid && task.editable)

    readonly property var videoFormats: [
        { id: "mp4",  sub: "全平台通用" },
        { id: "mkv",  sub: "全编码无损" },
        { id: "mov",  sub: "剪辑后期" },
        { id: "webm", sub: "网页轻量" },
        { id: "avi",  sub: "传统兼容" }
    ]

    readonly property var audioFormats: [
        { id: "m4a",  sub: "极速无损提取" },
        { id: "mp3",  sub: "全设备通用" },
        { id: "flac", sub: "无损母带" },
        { id: "wav",  sub: "后期无压缩" },
        { id: "opus", sub: "超小高清晰" },
        { id: "ogg",  sub: "开放标准" }
    ]

    ColumnLayout {
        anchors.fill: parent
        spacing: 16

        // Top Segmented Tab Switcher (Progressive Disclosure)
        StudioSegmented {
            visible: root.showTabHeader && Boolean(task.valid)
            Layout.fillWidth: true
            theme: root.theme
            pillHeight: 36
            labels: ["快捷转换", "剪辑与画质", "封面与标签"]
            currentIndex: root.activeTab
            onActivated: function(idx) { root.activeTab = idx }
        }

        // Empty State (Architectural Negative Space)
        Item {
            visible: !task.valid
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(parent.width - 48, 320)
                spacing: 8

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "转换参数工作区"
                    color: theme.textPrimary
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                }
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: "在左侧导入视频或音频后，可在此切换目标格式、预览智能无损直通策略、裁剪画面或编辑封面标签"
                    color: theme.textMuted
                    font.pixelSize: 12
                    lineHeight: 1.45
                }
            }
        }

        // Continuous Uninterrupted Architectural Inspector Sheet (No nested card boxes!)
        Flickable {
            visible: Boolean(task.valid)
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: tabStack.implicitHeight + 16
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            ColumnLayout {
                id: tabStack
                width: parent.width
                spacing: 0

                // ==================== TAB 0: QUICK CONVERT ====================
                ColumnLayout {
                    visible: root.activeTab === 0
                    Layout.fillWidth: true
                    spacing: 20

                    // Section 1: Target Format Selector
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "目标格式"
                                color: theme.textPrimary
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                Layout.fillWidth: true
                            }
                            Text {
                                text: task.fileName || ""
                                color: theme.textMuted
                                font.family: theme.fontMono
                                font.pixelSize: 11
                                elide: Text.ElideMiddle
                                Layout.maximumWidth: 240
                            }
                        }

                        Flow {
                            id: fmtFlow
                            Layout.fillWidth: true
                            spacing: 8

                            Repeater {
                                model: task.mode === 0 ? root.videoFormats : root.audioFormats

                                delegate: Rectangle {
                                    required property var modelData
                                    readonly property bool selected: (task.targetContainer || "").toLowerCase() === modelData.id
                                    readonly property int cols: fmtFlow.width > 420 ? (task.mode === 0 ? 5 : 3) : 3
                                    width: Math.floor((fmtFlow.width - (cols - 1) * 8) / cols)
                                    height: 54
                                    radius: theme.radiusMd
                                    color: selected ? theme.accentSoft
                                         : (fmtMa.containsMouse ? theme.surfaceHover : theme.surfaceAlt)
                                    border.width: selected ? 1.5 : 1
                                    border.color: selected ? theme.accent : theme.border
                                    scale: fmtMa.pressed ? 0.97 : 1.0

                                    Behavior on color { ColorAnimation { duration: 110 } }
                                    Behavior on scale { NumberAnimation { duration: 100; easing.type: Easing.OutCubic } }

                                    ColumnLayout {
                                        anchors.centerIn: parent
                                        spacing: 2
                                        Text {
                                            Layout.alignment: Qt.AlignHCenter
                                            text: modelData.id.toUpperCase()
                                            color: selected ? theme.accent : theme.textPrimary
                                            font.family: theme.fontMono
                                            font.pixelSize: 13
                                            font.weight: Font.Bold
                                        }
                                        Text {
                                            Layout.alignment: Qt.AlignHCenter
                                            text: modelData.sub
                                            color: selected ? theme.accent : theme.textMuted
                                            font.pixelSize: 10
                                        }
                                    }

                                    MouseArea {
                                        id: fmtMa
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        enabled: root.isEditable
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: f2oApp.updateSelectedOptions({ targetContainer: modelData.id }, false)
                                    }
                                }
                            }
                        }
                    }

                    // Hairline Divider
                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

                    // Section 2: Transparent Execution Strategy Strip
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: stratCol.implicitHeight + 22
                            radius: theme.radiusMd
                            color: !task.planValid ? theme.dangerSoft
                                 : (task.isRemux ? theme.successSoft : theme.surfaceAlt)
                            border.width: 1
                            border.color: !task.planValid ? theme.dangerBorder
                                        : (task.isRemux ? theme.successBorder : theme.border)

                            ColumnLayout {
                                id: stratCol
                                anchors.fill: parent
                                anchors.margins: 11
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10

                                    StudioIcon {
                                        visible: Boolean(task.planValid && task.isRemux)
                                        width: 15; height: 15
                                        name: "bolt"
                                        color: theme.success
                                        Layout.alignment: Qt.AlignTop
                                        Layout.topMargin: 2
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 3
                                        Text {
                                            Layout.fillWidth: true
                                            text: !task.planValid ? "当前参数无法执行"
                                                : (task.isRemux ? "智能无损直通已激活" : "将执行 FFmpeg 编解码转换")
                                            color: !task.planValid ? theme.danger
                                                 : (task.isRemux ? theme.success : theme.textPrimary)
                                            font.pixelSize: 12
                                            font.weight: Font.DemiBold
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            wrapMode: Text.WordWrap
                                            text: !task.planValid ? (task.planSummary || "")
                                                : (task.isRemux
                                                   ? ("零重编码流拷贝，秒级完成且无画质/音质损失"
                                                      + (task.estimatedSizeText ? "  ·  预估 " + task.estimatedSizeText : ""))
                                                   : (task.planSummary
                                                      + (task.estimatedSizeText ? "  ·  预估 " + task.estimatedSizeText : "")))
                                            color: theme.textSecondary
                                            font.pixelSize: 11
                                        }
                                    }

                                    StudioSwitch {
                                        theme: root.theme
                                        activeColor: theme.success
                                        enabled: root.isEditable
                                        checked: Boolean(task.smartRemux)
                                        onToggled: function(st) { f2oApp.updateSelectedOptions({ smartRemux: st }, false) }
                                    }
                                }

                                RowLayout {
                                    visible: Boolean(task.planValid && !task.isRemux && task.remuxReason && task.remuxReason.length > 0)
                                    Layout.fillWidth: true
                                    spacing: 8

                                    Text {
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        text: "原因：" + (task.remuxReason || "")
                                        color: theme.textMuted
                                        font.pixelSize: 11
                                    }

                                    Rectangle {
                                        visible: Boolean(task.canRestoreRemux)
                                        Layout.preferredHeight: 24
                                        Layout.preferredWidth: restoreLbl.implicitWidth + 16
                                        radius: 12
                                        color: restoreMa.containsMouse ? theme.success : theme.successSoft
                                        border.color: theme.successBorder
                                        Text {
                                            id: restoreLbl
                                            anchors.centerIn: parent
                                            text: "恢复无损直通"
                                            color: restoreMa.containsMouse ? "#FFFFFF" : theme.success
                                            font.pixelSize: 10
                                            font.weight: Font.Medium
                                        }
                                        MouseArea {
                                            id: restoreMa
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            enabled: root.isEditable
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: f2oApp.restoreSmartRemuxForSelected()
                                        }
                                    }
                                }

                                Repeater {
                                    model: task.warnings || []
                                    delegate: Text {
                                        required property string modelData
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        text: "注意：" + modelData
                                        color: theme.warning
                                        font.pixelSize: 11
                                    }
                                }
                            }
                        }
                    }

                    // Hairline Divider
                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

                    // Section 3: Curated Presets (2-column clean tiles directly on architectural sheet)
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "场景化预设"
                                color: theme.textPrimary
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                Layout.fillWidth: true
                            }

                            Rectangle {
                                visible: f2oApp.totalCount > 1
                                Layout.preferredHeight: 26
                                Layout.preferredWidth: syncAllLbl.implicitWidth + 16
                                radius: 13
                                color: syncAllMa.containsMouse ? theme.accentSoft : theme.surfaceAlt
                                border.color: syncAllMa.containsMouse ? theme.accentBorder : theme.border
                                Text {
                                    id: syncAllLbl
                                    anchors.centerIn: parent
                                    text: "应用当前配置到全部"
                                    color: syncAllMa.containsMouse ? theme.accent : theme.textSecondary
                                    font.pixelSize: 10
                                    font.weight: Font.Medium
                                }
                                MouseArea {
                                    id: syncAllMa
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: f2oApp.applySelectedConfigToAll()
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
                                    height: pInner.implicitHeight + 18
                                    radius: theme.radiusMd
                                    color: pArea.containsMouse ? theme.surfaceHover : theme.surfaceAlt
                                    border.color: pArea.containsMouse ? theme.borderStrong : theme.border
                                    scale: pArea.pressed ? 0.985 : 1.0

                                    Behavior on color { ColorAnimation { duration: 110 } }
                                    Behavior on scale { NumberAnimation { duration: 100; easing.type: Easing.OutCubic } }

                                    ColumnLayout {
                                        id: pInner
                                        anchors.fill: parent
                                        anchors.margins: 9
                                        spacing: 4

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
                                            Text {
                                                text: modelData.badge
                                                color: theme.textMuted
                                                font.pixelSize: 10
                                            }
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.description
                                            color: theme.textSecondary
                                            font.pixelSize: 10
                                            wrapMode: Text.WordWrap
                                            maximumLineCount: 2
                                            elide: Text.ElideRight
                                        }
                                    }

                                    MouseArea {
                                        id: pArea
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        enabled: root.isEditable
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: f2oApp.applyPreset(modelData.id, false)
                                    }
                                }
                            }
                        }
                    }

                    // Hairline Divider
                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

                    // Section 4: Smart Output Location Row (clean borderless row)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text {
                                Layout.fillWidth: true
                                text: "保存到源文件同目录"
                                color: theme.textPrimary
                                font.pixelSize: 12
                                font.weight: Font.Medium
                            }
                            Text {
                                Layout.fillWidth: true
                                elide: Text.ElideMiddle
                                font.family: theme.fontMono
                                text: f2oApp.saveToSourceFolder
                                      ? ("-> " + (task.outputFileName || ""))
                                      : f2oApp.outputDirectory
                                color: theme.textMuted
                                font.pixelSize: 11
                            }
                        }

                        Rectangle {
                            visible: !f2oApp.saveToSourceFolder
                            Layout.preferredHeight: 28
                            Layout.preferredWidth: chDirLbl.implicitWidth + 18
                            radius: theme.radiusSm
                            color: chDirMa.containsMouse ? theme.surfaceHover : theme.surfaceAlt
                            border.color: theme.border
                            Text {
                                id: chDirLbl
                                anchors.centerIn: parent
                                text: "选择目录"
                                color: theme.textPrimary
                                font.pixelSize: 11
                            }
                            MouseArea {
                                id: chDirMa
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.requestChooseOutputDir()
                            }
                        }

                        StudioSwitch {
                            theme: root.theme
                            checked: f2oApp.saveToSourceFolder
                            onToggled: function(st) { f2oApp.saveToSourceFolder = st }
                        }
                    }
                }

                // ==================== TAB 1: EDIT & QUALITY ====================
                TrimAndTargetSection {
                    visible: root.activeTab === 1
                    Layout.fillWidth: true
                    theme: root.theme
                    task: root.task
                }

                // ==================== TAB 2: COVER & METADATA ====================
                MetadataCoverEditor {
                    visible: root.activeTab === 2
                    Layout.fillWidth: true
                    theme: root.theme
                    task: root.task
                }
            }
        }
    }
}
