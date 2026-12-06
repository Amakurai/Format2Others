import QtQuick

QtObject {
    property bool dark: true

    // Surface palette (modern studio slate)
    readonly property color bg: dark ? "#0D1117" : "#F3F5F9"
    readonly property color surface: dark ? "#161B22" : "#FFFFFF"
    readonly property color surfaceAlt: dark ? "#1C2330" : "#EDF1F7"
    readonly property color surfaceHover: dark ? "#222B3B" : "#E4EAF3"
    readonly property color border: dark ? "#2B3445" : "#D6DCE6"
    readonly property color borderStrong: dark ? "#3B475E" : "#B8C4D6"

    // Typography palette
    readonly property color textPrimary: dark ? "#F0F4FA" : "#111827"
    readonly property color textSecondary: dark ? "#9AA7BA" : "#4B5563"
    readonly property color textMuted: dark ? "#6B788E" : "#6B7280"

    // Brand & semantic accents
    readonly property color accent: "#3B82F6"
    readonly property color accentHover: "#2563EB"
    readonly property color accentSoft: dark ? "#172A4A" : "#DBEAFE"

    readonly property color success: "#10B981"
    readonly property color successSoft: dark ? "#0E2E26" : "#D1FAE5"
    readonly property color warning: "#F59E0B"
    readonly property color warningSoft: dark ? "#33250B" : "#FEF3C7"
    readonly property color danger: "#EF4444"
    readonly property color dangerSoft: dark ? "#3A1418" : "#FEE2E2"

    readonly property int radiusSm: 6
    readonly property int radiusMd: 10
    readonly property int radiusLg: 14
}
