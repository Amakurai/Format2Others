import QtQuick

/// Minimalist 1.5px stroke geometric vector icons rendered natively via Qt6::Svg.
/// Zero Canvas overhead, HiDPI-sharp, and zero emoji/Unicode glyph clutter.
Item {
    id: root
    property string name: ""
    property color color: "#18181B"
    property real strokeWidth: 1.7

    implicitWidth: 16
    implicitHeight: 16

    function svgBody(iconName, strokeCol) {
        var sw = root.strokeWidth.toFixed(2)
        var s = 'fill="none" stroke="' + strokeCol + '" stroke-width="' + sw + '" stroke-linecap="round" stroke-linejoin="round"'
        if (iconName === "moon") {
            return '<path ' + s + ' d="M20 14.5A8 8 0 1 1 9.5 4a6.5 6.5 0 0 0 10.5 10.5z"/>'
        } else if (iconName === "sun") {
            return '<circle ' + s + ' cx="12" cy="12" r="4"/>'
                 + '<path ' + s + ' d="M12 2.5v2.2M12 19.3v2.2M4.9 4.9l1.6 1.6M17.5 17.5l1.6 1.6M2.5 12h2.2M19.3 12h2.2M4.9 19.1l1.6-1.6M17.5 6.5l1.6-1.6"/>'
        } else if (iconName === "plus") {
            return '<path ' + s + ' d="M12 5v14M5 12h14"/>'
        } else if (iconName === "minus") {
            return '<path ' + s + ' d="M5 12h14"/>'
        } else if (iconName === "close") {
            return '<path ' + s + ' d="M6 6l12 12M18 6L6 18"/>'
        } else if (iconName === "bolt") {
            return '<path ' + s + ' d="M13.2 2.8L5.2 13h6l-1.2 8.2L18.8 11h-6l.4-8.2z"/>'
        } else if (iconName === "queue") {
            return '<path ' + s + ' d="M4.5 6.5h15M4.5 12h15M4.5 17.5h10"/>'
        } else if (iconName === "convert") {
            return '<path ' + s + ' d="M4.5 8.5h14.5M14.5 4.5l4.5 4-4.5 4M19.5 15.5H5M9.5 11.5L5 15.5l4.5 4"/>'
        } else if (iconName === "sliders") {
            return '<path ' + s + ' d="M4 7.5h16M4 16.5h16"/>'
                 + '<circle fill="' + strokeCol + '" cx="9" cy="7.5" r="2.2"/>'
                 + '<circle fill="' + strokeCol + '" cx="15" cy="16.5" r="2.2"/>'
        } else if (iconName === "disc") {
            return '<circle ' + s + ' cx="12" cy="12" r="8.5"/>'
                 + '<circle ' + s + ' cx="12" cy="12" r="2.4"/>'
        } else if (iconName === "chevron-down") {
            return '<path ' + s + ' d="M6.5 9.5l5.5 5.5 5.5-5.5"/>'
        } else if (iconName === "media") {
            return '<rect ' + s + ' x="3" y="4.5" width="18" height="15" rx="3.2"/>'
                 + '<polygon fill="' + strokeCol + '" points="10,8.6 16,12 10,15.4"/>'
        }
        return ""
    }

    function buildDataUri() {
        var body = svgBody(root.name, root.color.toString())
        if (body.length === 0) return ""
        var svg = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24">' + body + '</svg>'
        return "data:image/svg+xml;utf8," + encodeURIComponent(svg)
    }

    Image {
        anchors.fill: parent
        smooth: true
        fillMode: Image.PreserveAspectFit
        sourceSize.width: Math.max(24, Math.round(root.width * 2))
        sourceSize.height: Math.max(24, Math.round(root.height * 2))
        source: root.buildDataUri()
    }
}
