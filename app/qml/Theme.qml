import QtQuick

QtObject {
    property bool dark: false

    // Typography families per DESIGN.md (Noto Sans CJK SC + DejaVu Sans Mono telemetry)
    readonly property string fontSans: "Noto Sans CJK SC"
    readonly property string fontMono: "DejaVu Sans Mono"

    // Calibrated Architectural Alabaster (Light) & Warm Obsidian (Dark)
    readonly property color bg: dark ? "#141413" : "#FFFFFF"
    readonly property color sidebarBg: dark ? "#191917" : "#F2F0EB"
    readonly property color surface: dark ? "#20201E" : "#FFFFFF"
    readonly property color surfaceAlt: dark ? "#282724" : "#F7F6F2"
    readonly property color surfaceHover: dark ? "#31302C" : "#ECE9E2"
    readonly property color trackBg: dark ? "#121211" : "#E8E5DE"

    readonly property color border: dark ? "#2D2C29" : "#E6E3DC"
    readonly property color borderStrong: dark ? "#403E39" : "#D4D0C7"
    readonly property color shadowLine: dark ? "#0D0D0C" : "#DCD8CF"

    // Warm neutral typography (never pure #000000)
    readonly property color textPrimary: dark ? "#F2F0EB" : "#18181B"
    readonly property color textSecondary: dark ? "#A6A299" : "#6E6B65"
    readonly property color textMuted: dark ? "#736F67" : "#9C9890"

    // Singular Calibrated Accent (Calibrated Cobalt, saturation < 60% per taste-design)
    readonly property color accent: dark ? "#5C8FD6" : "#2D5DA1"
    readonly property color accentHover: dark ? "#4B7EC6" : "#244D88"
    readonly property color accentSoft: dark ? "#1A2638" : "#EEF3FA"
    readonly property color accentBorder: dark ? "#2B4366" : "#C5D6EE"

    // Quiet Sage Ink exclusively for verified Lossless Smart Remux & Completed
    readonly property color success: dark ? "#45B583" : "#2C6E52"
    readonly property color successSoft: dark ? "#15261F" : "#EFF7F3"
    readonly property color successBorder: dark ? "#234537" : "#C6E2D5"

    // Restrained Ochre & Crimson semantics
    readonly property color warning: dark ? "#D99B43" : "#9A6316"
    readonly property color warningSoft: dark ? "#2C2214" : "#FBF4E7"
    readonly property color warningBorder: dark ? "#4F3B1F" : "#EBD7B5"

    readonly property color danger: dark ? "#DF6264" : "#B9383A"
    readonly property color dangerSoft: dark ? "#2E1718" : "#FCEFEF"
    readonly property color dangerBorder: dark ? "#52282A" : "#EFC6C7"

    // High-contrast neutral ink pill for secondary selections
    readonly property color inkPill: dark ? "#F2F0EB" : "#18181B"
    readonly property color inkPillText: dark ? "#141413" : "#FFFFFF"

    readonly property int radiusSm: 6
    readonly property int radiusMd: 10
    readonly property int radiusLg: 12
    readonly property int radiusXl: 16
}
