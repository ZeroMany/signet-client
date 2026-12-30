import QtQuick 2.12
import QtQuick.Controls.Basic
import "."

// The phone screens' buttons.
//   primary  accent fill (Unlock, Copy password)
//   outline  a thin border (Cancel, Try again, Lock)
//   solid    text color fill (Turn on NFC)
//   text     accent words only (I don't have it)
Button {
    id: b
    property string kind: "outline"
    property string iconName: ""
    property bool iconAfter: false
    property int iconSize: 16
    property bool busy: false
    property int radius: 14
    property int fontSize: 15
    // Looks switched off but can still be tapped (to say what's missing).
    property bool dimmed: false
    readonly property bool off: (!enabled && !busy) || dimmed

    readonly property color fg: {
        if (off && kind === "primary")
            return Theme.disabledText
        if (kind === "primary")
            return Theme.accentInk
        if (kind === "solid")
            return Theme.window
        if (kind === "text")
            return Theme.accent
        return Theme.text
    }
    readonly property color bg: {
        if (kind === "primary")
            return off ? Theme.disabled : Theme.accentFill
        if (kind === "solid")
            return Theme.text
        return "transparent"
    }

    implicitHeight: 52
    leftPadding: kind === "text" ? 8 : 16
    rightPadding: leftPadding
    topPadding: 0
    bottomPadding: 0
    font.pixelSize: fontSize
    font.weight: Font.DemiBold
    focusPolicy: Qt.StrongFocus
    Accessible.name: text

    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 8
            Spinner {
                visible: b.busy
                size: 18
                lineWidth: 2.5
                trackColor: Theme.tint(b.fg, 30)
                arcColor: b.fg
                anchors.verticalCenter: parent.verticalCenter
            }
            Icon {
                visible: b.iconName !== "" && !b.iconAfter && !b.busy
                name: b.iconName
                color: b.fg
                size: b.iconSize
                anchors.verticalCenter: parent.verticalCenter
            }
            Text {
                text: b.text
                font: b.font
                color: b.fg
                anchors.verticalCenter: parent.verticalCenter
                elide: Text.ElideRight
            }
            Icon {
                visible: b.iconName !== "" && b.iconAfter
                name: b.iconName
                color: b.fg
                size: b.iconSize
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    background: Rectangle {
        radius: b.radius
        color: b.bg
        border.width: b.visualFocus ? 2 : (b.kind === "outline" ? 1 : 0)
        border.color: b.visualFocus ? Theme.accent : Theme.btnBorder
        Rectangle {
            // Pressed: a little darker or lighter.
            anchors.fill: parent
            radius: parent.radius
            color: b.kind === "primary" || b.kind === "solid" ? "#000000" : Theme.text
            opacity: b.down ? 0.12 : 0
        }
    }
}
