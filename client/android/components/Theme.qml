pragma Singleton
import QtQuick 2.12

// The phone screens' colors, the same as the desktop app's
// (desktop/theme.cpp): a dark look and a light one, and the accent the
// person picked in Settings. Sizes are in Android's dp, which match the
// design's pixels.
QtObject {
    id: theme

    readonly property bool hasPhone: typeof phoneUi !== "undefined" && phoneUi !== null
    readonly property bool light: hasPhone ? phoneUi.light : false
    readonly property string chosenAccent: hasPhone ? phoneUi.accent : "#28762A"

    // Dark
    readonly property var dark: ({
        window: "#0E1013", field: "#1A1E24", fieldBorder: "#2A3038", card: "#1F242B",
        cardBorder: "#343A44", line: "#22262D", text: "#E8EAEE", soft: "#A4ABB6",
        faint: "#858E9A", btnText: "#C9CED6", btnBorder: "#3A414B", tag: "#20252C",
        success: "#63D297", danger: "#FF8A80", warning: "#F5A35C", panel: "#15181D",
        panelBorder: "#262B33", softFill: "#252A32", inset: "#1A1E24", device: "#3A414B",
        rowSel: "#15181D", disabled: "#2A3038", disabledText: "#858E9A", accentInk: "#17130A",
        scrim: "#99050608", shadow: "#59000000"
    })
    // Light: every text color reads at 4.5:1 or more on the window and the
    // panels.
    readonly property var lightColors: ({
        window: "#F5F6F8", field: "#FFFFFF", fieldBorder: "#CBD1D9", card: "#FFFFFF",
        cardBorder: "#D3D8DF", line: "#DFE3E8", text: "#15181D", soft: "#4F5763",
        faint: "#5B6370", btnText: "#2B3038", btnBorder: "#C6CCD5", tag: "#E6E9ED",
        success: "#137443", danger: "#BE2B21", warning: "#9A4D08", panel: "#FFFFFF",
        panelBorder: "#DCE0E6", softFill: "#EEF0F3", inset: "#F0F2F5", device: "#5A626E",
        rowSel: "#FFFFFF", disabled: "#E3E6EB", disabledText: "#5B6370", accentInk: "#FFFFFF",
        scrim: "#80141820", shadow: "#29000000"
    })
    readonly property var c: light ? lightColors : dark

    readonly property color window: c.window
    readonly property color field: c.field
    readonly property color fieldBorder: c.fieldBorder
    readonly property color card: c.card
    readonly property color cardBorder: c.cardBorder
    readonly property color line: c.line
    readonly property color text: c.text
    readonly property color soft: c.soft
    readonly property color faint: c.faint
    readonly property color btnText: c.btnText
    readonly property color btnBorder: c.btnBorder
    readonly property color tag: c.tag
    readonly property color success: c.success
    readonly property color danger: c.danger
    readonly property color warning: c.warning
    readonly property color panel: c.panel
    readonly property color panelBorder: c.panelBorder
    readonly property color softFill: c.softFill
    readonly property color inset: c.inset
    readonly property color device: c.device
    readonly property color rowSel: c.rowSel
    readonly property color disabled: c.disabled
    readonly property color disabledText: c.disabledText
    readonly property color scrim: c.scrim
    readonly property color shadow: c.shadow
    readonly property color accent: shownAccent(chosenAccent, light)
    // The accent as a background (filled buttons, switches): the chosen
    // color itself where accent has to be lighter to be read as text, like
    // the icon's green in the dark look. accentInk is for text on it.
    readonly property color accentFill: light ? accent : Qt.darker(chosenAccent, 1.0)
    readonly property color accentInk: inkOn(accentFill)
    // Text and icons on an account's letter tile.
    readonly property color tileText: "#0E1013"

    // A color at p percent strength over whatever is behind it.
    function tint(color, p) {
        var q = Qt.darker(color, 1.0)
        return Qt.rgba(q.r, q.g, q.b, p / 100)
    }

    // "RRGGBB" or "AARRGGBB" for the icon pictures (phoneicons.cpp).
    function hex(color) {
        return String(color).replace("#", "")
    }

    function icon(name, color) {
        return "image://icon/" + name + "/" + hex(color)
    }

    // Most accents are light, made for the dark look, and the icon's green
    // is dark, made for the light one. In the other look they're darkened
    // or lightened, keeping their hue, until text in them reads at 4.5:1
    // (as desktop/theme.cpp's accentFor does).
    function luminance(col) {
        function ch(v) { return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4) }
        return 0.2126 * ch(col.r) + 0.7152 * ch(col.g) + 0.0722 * ch(col.b)
    }
    function contrast(a, b) {
        var x = luminance(a), y = luminance(b)
        return (Math.max(x, y) + 0.05) / (Math.min(x, y) + 0.05)
    }
    function inkOn(fill) {
        var ink = Qt.darker(c.accentInk, 1.0)
        return contrast(ink, Qt.darker(fill, 1.0)) >= 4.5 ? ink : Qt.darker("#FFFFFF", 1.0)
    }
    function shownAccent(chosen, isLight) {
        var base = Qt.darker(chosen, 1.0)
        var ref = Qt.darker(isLight ? "#E6E9EE" : "#1F242B", 1.0)
        var step = isLight ? -0.01 : 0.01
        var h = Math.max(0, base.hslHue), s = base.hslSaturation, l = base.hslLightness
        var col = base
        while (l > 0 && l < 1 && contrast(col, ref) < 4.5) {
            l = Math.min(1, Math.max(0, l + step))
            col = Qt.hsla(h, s, l, 1)
        }
        return col
    }
}
