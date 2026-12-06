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
    title: "Format2Others"
    color: theme.bg

    readonly property bool isCompact: win.width < 900
    property int mobileTab: initialMobileTab >= 0 ? initialMobileTab : 0

    Theme {
        id: theme
        dark: f2oApp.darkTheme
    }

    // Keyboard Shortcuts
    Shortcut {
        sequence: StandardKey.Open
        onActivated: addMediaDialog.open()
    }
    Shortcut {
        sequence: "Ctrl+Return"
        onActivated: {
            if (f2oApp.activeCount === 0 && f2oApp.readyCount > 0) {
                f2oApp.startAll()
            }
        }
    }
    Shortcut {
        sequence: "Delete"
        onActivated: {
            if (f2oApp.selectedIndex >= 0) {
                f2oApp.removeTask(f2oApp.selectedIndex)
            }
        }
    }
    Shortcut {
        sequence: "Up"
        onActivated: f2oApp.selectAdjacentTask(-1)
    }
    Shortcut {
        sequence: "Down"
        onActivated: f2oApp.selectAdjacentTask(1)
    }

    Connections {
        target: f2oApp
        function onToastTriggered(title, detail, kind, taskIdx) {
            toast.show(title, detail, kind, taskIdx)
        }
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
        title: "选择自定义输出文件夹"
        onAccepted: f2oApp.setOutputDirectoryUrl(selectedFolder)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // ---------------- Minimalist Typographic Top Toolbar (No App Icon) ----------------
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: win.isCompact ? 104 : 62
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
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                anchors.topMargin: 10
                anchors.bottomMargin: 10
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    // Pure typographic header (no icon box on main page)
                    ColumnLayout {
                        spacing: 1
                        Text {
                            text: "Format2Others"
                            color: theme.textPrimary
                            font.pixelSize: 16
                            font.weight: Font.Bold
                        }
                        Text {
                            visible: !win.isCompact
                            text: "FFmpeg 6.1 Native Engine"
                            color: theme.textMuted
                            font.family: theme.fontMono
                            font.pixelSize: 9
                        }
                    }

                    Item { Layout.fillWidth: true }

                    StudioSegmented {
                        visible: !win.isCompact
                        Layout.preferredWidth: 320
                        theme: theme
                        pillHeight: 34
                        labels: ["视频转格式", "音频转格式", "视频提取音频"]
                        currentIndex: f2oApp.currentMode
                        onActivated: function(idx) { f2oApp.currentMode = idx }
                    }

                    Item { Layout.fillWidth: true }

                    // Compact Concurrency Stepper (Monospace + StudioIcon)
                    RowLayout {
                        visible: !win.isCompact
                        spacing: 6
                        Text { text: "并发"; color: theme.textMuted; font.pixelSize: 11 }
                        Rectangle {
                            Layout.preferredHeight: 30
                            Layout.preferredWidth: 82
                            radius: 15
                            color: theme.surfaceAlt
                            border.color: theme.border
                            RowLayout {
                                anchors.fill: parent
                                spacing: 0
                                Item {
                                    Layout.preferredWidth: 26; Layout.fillHeight: true
                                    StudioIcon {
                                        anchors.centerIn: parent
                                        width: 11; height: 11
                                        name: "minus"
                                        color: theme.textSecondary
                                    }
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
                                    font.family: theme.fontMono
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                }
                                Item {
                                    Layout.preferredWidth: 26; Layout.fillHeight: true
                                    StudioIcon {
                                        anchors.centerIn: parent
                                        width: 11; height: 11
                                        name: "plus"
                                        color: theme.textSecondary
                                    }
                                    MouseArea {
                                        anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                        onClicked: f2oApp.maxConcurrency = Math.min(f2oApp.hardwareThreads, f2oApp.maxConcurrency + 1)
                                    }
                                }
                            }
                        }
                    }

                    // Minimal Vector Theme Toggle Pill (Zero Unicode/Emoji)
                    Rectangle {
                        Layout.preferredHeight: 30
                        Layout.preferredWidth: themeRow.implicitWidth + 22
                        radius: 15
                        color: themeMa.containsMouse ? theme.surfaceHover : theme.surfaceAlt
                        border.color: theme.border
                        scale: themeMa.pressed ? 0.96 : 1.0
                        Behavior on scale { NumberAnimation { duration: 90 } }

                        RowLayout {
                            id: themeRow
                            anchors.centerIn: parent
                            spacing: 6
                            StudioIcon {
                                width: 13; height: 13
                                name: theme.dark ? "sun" : "moon"
                                color: theme.textPrimary
                            }
                            Text {
                                text: theme.dark ? "浅色" : "暗夜"
                                color: theme.textPrimary
                                font.pixelSize: 11
                                font.weight: Font.Medium
                            }
                        }
                        MouseArea {
                            id: themeMa
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: f2oApp.darkTheme = !f2oApp.darkTheme
                        }
                    }
                }

                // Compact Mode Switcher (Mobile)
                StudioSegmented {
                    visible: win.isCompact
                    Layout.fillWidth: true
                    theme: theme
                    pillHeight: 32
                    fontSize: 11
                    labels: ["视频转格式", "音频转格式", "视频提取音频"]
                    currentIndex: f2oApp.currentMode
                    onActivated: function(idx) { f2oApp.currentMode = idx }
                }
            }
        }

        // ---------------- Asymmetric 44% / 56% Architectural Workbench ----------------
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            RowLayout {
                id: desktopSplit
                visible: !win.isCompact
                anchors.fill: parent
                spacing: 0

                // Left 44%: Warm Stone Queue Tray
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: desktopSplit.width * 0.44
                    Layout.minimumWidth: 400
                    color: theme.sidebarBg

                    DropQueuePane {
                        anchors.fill: parent
                        anchors.margins: 18
                        theme: theme
                        onRequestAddFiles: addMediaDialog.open()
                    }
                }

                Rectangle {
                    Layout.fillHeight: true
                    width: 1
                    color: theme.border
                }

                // Right 56%: Uninterrupted Architectural White Inspector Sheet
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: desktopSplit.width * 0.56
                    Layout.minimumWidth: 460
                    color: theme.surface

                    ConfigPanel {
                        anchors.fill: parent
                        anchors.leftMargin: 24
                        anchors.rightMargin: 24
                        anchors.topMargin: 18
                        anchors.bottomMargin: 16
                        theme: theme
                        showTabHeader: true
                        onRequestChooseOutputDir: outDirDialog.open()
                    }
                }
            }

            // Mobile / Narrow Responsive Layout (< 900px)
            Rectangle {
                visible: win.isCompact
                anchors.fill: parent
                color: win.mobileTab === 0 ? theme.sidebarBg : theme.surface

                DropQueuePane {
                    visible: win.mobileTab === 0
                    anchors.fill: parent
                    anchors.margins: 14
                    theme: theme
                    onRequestAddFiles: addMediaDialog.open()
                }

                ConfigPanel {
                    visible: win.mobileTab >= 1
                    anchors.fill: parent
                    anchors.margins: 16
                    theme: theme
                    showTabHeader: false
                    activeTab: Math.max(0, win.mobileTab - 1)
                    onRequestChooseOutputDir: outDirDialog.open()
                }
            }

            ToastOverlay {
                id: toast
                z: 50
                theme: theme
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 16
                onOpenFolderRequested: function(idx) { f2oApp.openOutputFolder(idx) }
            }
        }

        // ---------------- Bottom Action & Global Progress Dock ----------------
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 58
            color: theme.surface

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                height: f2oApp.activeCount > 0 ? 3 : 1
                color: theme.border

                Rectangle {
                    visible: f2oApp.activeCount > 0
                    width: parent.width * Math.max(0.02, Math.min(1.0, f2oApp.overallProgress / 100.0))
                    height: parent.height
                    color: theme.accent
                    Behavior on width { NumberAnimation { duration: 120 } }
                }
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                spacing: 12

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        Layout.fillWidth: true
                        text: f2oApp.queueSummaryText
                        color: theme.textPrimary
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        elide: Text.ElideRight
                    }
                    Text {
                        visible: !win.isCompact
                        Layout.fillWidth: true
                        text: f2oApp.statusBanner
                        color: theme.textMuted
                        font.family: theme.fontMono
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                }

                // Singular Calibrated Cobalt Primary CTA with Tactile Scale Push
                Rectangle {
                    readonly property bool busy: f2oApp.activeCount > 0
                    readonly property bool canStart: f2oApp.readyCount > 0
                    Layout.preferredHeight: 38
                    Layout.preferredWidth: ctaRow.implicitWidth + 34
                    radius: 19
                    scale: ctaMa.pressed ? 0.97 : 1.0
                    color: busy ? (ctaMa.containsMouse ? "#A22F31" : theme.danger)
                         : (!canStart ? theme.trackBg
                            : (ctaMa.containsMouse ? theme.accentHover : theme.accent))
                    Behavior on color { ColorAnimation { duration: 120 } }
                    Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }

                    RowLayout {
                        id: ctaRow
                        anchors.centerIn: parent
                        spacing: 8
                        Text {
                            text: parent.parent.busy
                                  ? ("停止全部 (" + f2oApp.activeCount + ")")
                                  : (f2oApp.readyCount > 0 ? ("开始转换 · " + f2oApp.readyCount + " 项") : "开始转换")
                            color: (parent.parent.busy || parent.parent.canStart) ? "#FFFFFF" : theme.textMuted
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                        }
                        Text {
                            visible: !win.isCompact && !parent.parent.busy && parent.parent.canStart
                            text: "Ctrl+Enter"
                            color: Qt.rgba(1, 1, 1, 0.72)
                            font.family: theme.fontMono
                            font.pixelSize: 10
                        }
                    }

                    MouseArea {
                        id: ctaMa
                        anchors.fill: parent
                        hoverEnabled: true
                        enabled: parent.busy || parent.canStart
                        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                        onClicked: {
                            if (parent.busy) f2oApp.cancelAll()
                            else f2oApp.startAll()
                        }
                    }
                }
            }
        }

        MobileNavBar {
            visible: win.isCompact
            Layout.fillWidth: true
            theme: theme
            currentTab: win.mobileTab
            onTabSelected: function(idx) { win.mobileTab = idx }
        }
    }
}
