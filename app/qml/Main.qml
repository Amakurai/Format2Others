import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window

ApplicationWindow {
    id: win
    visible: true
    width: initialWidth > 0 ? initialWidth : 1280
    height: initialHeight > 0 ? initialHeight : 800
    minimumWidth: 380
    minimumHeight: 620
    title: "Format2Others — C++20 FFmpeg 音视频转换工作台"
    color: theme.bg

    readonly property bool isCompact: win.width < 900
    property int mobileTab: initialMobileTab >= 0 ? initialMobileTab : 0

    Theme {
        id: theme
        dark: f2oApp.darkTheme
    }

    FileDialog {
        id: addMediaDialog
        title: "选择要转换的视频或音频文件"
        fileMode: FileDialog.OpenFiles
        nameFilters: [
            "音视频文件 (*.mp4 *.mkv *.mov *.webm *.avi *.m4v *.mp3 *.flac *.wav *.m4a *.aac *.ogg *.opus)",
            "所有文件 (*)"
        ]
        onAccepted: f2oApp.addFileUrls(selectedFiles)
    }

    FolderDialog {
        id: outDirDialog
        title: "选择默认输出文件夹"
        onAccepted: f2oApp.setOutputDirectoryUrl(selectedFolder)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // ---------------- Top Header Bar ----------------
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: win.isCompact ? 98 : 62
            color: theme.surface

            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: theme.border
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                anchors.topMargin: 8
                anchors.bottomMargin: 8
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    // Brand Mark
                    RowLayout {
                        spacing: 8
                        Rectangle {
                            width: 30; height: 30; radius: 8
                            color: theme.accent
                            Text {
                                anchors.centerIn: parent
                                text: "F2O"
                                color: "#FFFFFF"
                                font.pixelSize: 11
                                font.weight: Font.Bold
                            }
                        }
                        ColumnLayout {
                            spacing: 0
                            Text {
                                text: "Format2Others"
                                color: theme.textPrimary
                                font.pixelSize: 15
                                font.weight: Font.Bold
                            }
                            Text {
                                visible: !win.isCompact
                                text: "C++20 · FFmpeg C API · Qt 6"
                                color: theme.textMuted
                                font.pixelSize: 10
                            }
                        }
                    }

                    // Mode Switcher (Desktop inline)
                    RowLayout {
                        visible: !win.isCompact
                        Layout.leftMargin: 16
                        spacing: 4

                        Repeater {
                            model: ["视频转格式", "音频转格式", "视频提取音频"]
                            delegate: Rectangle {
                                required property int index
                                required property string modelData
                                readonly property bool active: f2oApp.currentMode === index
                                height: 32
                                width: mLbl.implicitWidth + 24
                                radius: theme.radiusMd
                                color: active ? theme.accentSoft : "transparent"
                                border.color: active ? theme.accent : "transparent"

                                Text {
                                    id: mLbl
                                    anchors.centerIn: parent
                                    text: modelData
                                    color: active ? theme.accent : theme.textSecondary
                                    font.pixelSize: 12
                                    font.weight: active ? Font.DemiBold : Font.Normal
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: f2oApp.currentMode = index
                                }
                            }
                        }
                    }

                    Item { Layout.fillWidth: true }

                    // Concurrency Pill (Desktop)
                    RowLayout {
                        visible: !win.isCompact
                        spacing: 6
                        Text { text: "并发"; color: theme.textMuted; font.pixelSize: 11 }
                        Rectangle {
                            height: 30
                            width: 84
                            radius: theme.radiusMd
                            color: theme.surfaceAlt
                            border.color: theme.border
                            RowLayout {
                                anchors.fill: parent
                                spacing: 0
                                Rectangle {
                                    Layout.preferredWidth: 26; Layout.fillHeight: true; color: "transparent"
                                    Text { anchors.centerIn: parent; text: "−"; color: theme.textPrimary; font.pixelSize: 14 }
                                    MouseArea {
                                        anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                        onClicked: f2oApp.maxConcurrency = Math.max(1, f2oApp.maxConcurrency - 1)
                                    }
                                }
                                Text {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignHCenter
                                    text: String(f2oApp.maxConcurrency)
                                    color: theme.textPrimary
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                }
                                Rectangle {
                                    Layout.preferredWidth: 26; Layout.fillHeight: true; color: "transparent"
                                    Text { anchors.centerIn: parent; text: "+"; color: theme.textPrimary; font.pixelSize: 14 }
                                    MouseArea {
                                        anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                        onClicked: f2oApp.maxConcurrency = Math.min(f2oApp.hardwareThreads, f2oApp.maxConcurrency + 1)
                                    }
                                }
                            }
                        }
                    }

                    // Theme Toggle Button
                    Button {
                        text: theme.dark ? "浅色" : "深色"
                        onClicked: f2oApp.darkTheme = !f2oApp.darkTheme
                        background: Rectangle {
                            implicitHeight: 30
                            radius: theme.radiusMd
                            color: parent.hovered ? theme.surfaceHover : theme.surfaceAlt
                            border.color: theme.border
                        }
                        contentItem: Text {
                            text: parent.text
                            color: theme.textPrimary
                            font.pixelSize: 11
                            leftPadding: 12; rightPadding: 12
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    // Primary Start / Cancel CTA
                    Button {
                        text: f2oApp.activeCount > 0 ? ("取消全部 (" + f2oApp.activeCount + ")") : "开始全部转换"
                        enabled: f2oApp.totalCount > 0
                        onClicked: {
                            if (f2oApp.activeCount > 0) f2oApp.cancelAll()
                            else f2oApp.startAll()
                        }
                        background: Rectangle {
                            implicitHeight: 32
                            radius: theme.radiusMd
                            color: !parent.enabled ? theme.surfaceAlt
                                 : (f2oApp.activeCount > 0 ? theme.danger
                                                           : (parent.hovered ? theme.accentHover : theme.accent))
                        }
                        contentItem: Text {
                            text: parent.text
                            color: parent.enabled ? "#FFFFFF" : theme.textMuted
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                            leftPadding: 16; rightPadding: 16
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }

                // Compact Mode Switcher Row (Mobile)
                RowLayout {
                    visible: win.isCompact
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: ["视频转格式", "音频转格式", "视频提取音频"]
                        delegate: Rectangle {
                            required property int index
                            required property string modelData
                            readonly property bool active: f2oApp.currentMode === index
                            Layout.fillWidth: true
                            height: 30
                            radius: theme.radiusSm
                            color: active ? theme.accentSoft : theme.surfaceAlt
                            border.color: active ? theme.accent : theme.border

                            Text {
                                anchors.centerIn: parent
                                text: modelData
                                color: active ? theme.accent : theme.textSecondary
                                font.pixelSize: 11
                                font.weight: active ? Font.DemiBold : Font.Normal
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: f2oApp.currentMode = index
                            }
                        }
                    }
                }
            }
        }

        // ---------------- Main Workspace (Desktop Dual-Pane / Mobile Single-Pane) ----------------
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            // Desktop Dual-Pane Layout
            RowLayout {
                id: desktopSplit
                visible: !win.isCompact
                anchors.fill: parent
                anchors.margins: 16
                spacing: 16

                DropQueuePane {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: desktopSplit.width * 0.48
                    Layout.minimumWidth: 420
                    theme: theme
                    onRequestAddFiles: addMediaDialog.open()
                }

                ConfigPanel {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: desktopSplit.width * 0.52
                    Layout.minimumWidth: 440
                    theme: theme
                    showCoreConfigSection: true
                    showMetadataSection: true
                }
            }

            // Mobile / Narrow Responsive Layout
            Item {
                visible: win.isCompact
                anchors.fill: parent
                anchors.margins: 12

                DropQueuePane {
                    visible: win.mobileTab === 0
                    anchors.fill: parent
                    theme: theme
                    onRequestAddFiles: addMediaDialog.open()
                }

                ConfigPanel {
                    visible: win.mobileTab === 1
                    anchors.fill: parent
                    theme: theme
                    showCoreConfigSection: true
                    showMetadataSection: false
                }

                ConfigPanel {
                    visible: win.mobileTab === 2
                    anchors.fill: parent
                    theme: theme
                    showCoreConfigSection: false
                    showMetadataSection: true
                }
            }
        }

        // ---------------- Output Directory & Status Footer ----------------
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 38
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
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 10

                Text {
                    text: f2oApp.statusBanner
                    color: theme.textSecondary
                    font.pixelSize: 11
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                Text {
                    visible: !win.isCompact
                    text: "输出目录: " + f2oApp.outputDirectory
                    color: theme.textMuted
                    font.pixelSize: 11
                    elide: Text.ElideMiddle
                    Layout.maximumWidth: 320
                }

                Button {
                    text: "更改目录"
                    onClicked: outDirDialog.open()
                    background: Rectangle {
                        implicitHeight: 24
                        radius: theme.radiusSm
                        color: parent.hovered ? theme.surfaceHover : theme.surfaceAlt
                        border.color: theme.border
                    }
                    contentItem: Text {
                        text: parent.text
                        color: theme.textPrimary
                        font.pixelSize: 11
                        leftPadding: 10; rightPadding: 10
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }
        }

        // ---------------- Mobile Bottom Navigation Bar ----------------
        MobileNavBar {
            visible: win.isCompact
            Layout.fillWidth: true
            theme: theme
            currentTab: win.mobileTab
            onTabSelected: function(idx) { win.mobileTab = idx }
        }
    }
}
