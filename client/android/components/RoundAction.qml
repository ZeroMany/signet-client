import QtQuick 2.12
import QtQuick.Controls.Basic
import "."

// A round button on an account's row: copy the username (person icon) or
// the password (a hand tapping a button, in the accent color).
//   state ""      the icon
//   "waiting"     filled with the accent, a ring empties while the
//                 Signet waits for its button
//   "done"        a green check
AbstractButton {
    id: b
    property string iconName: "user"
    property int iconSize: 19
    property bool accented: false
    property string phase: ""
    property int seconds: 10
    property string label

    readonly property bool done: phase === "done"
    readonly property bool waiting: phase === "waiting"
    readonly property color fg: done ? Theme.success : waiting ? Theme.accentInk : accented ? Theme.accent : Theme.btnText
    readonly property color bg: done ? Theme.tint(Theme.success, 16) : waiting ? Theme.accentFill :
                                accented ? Theme.tint(Theme.accent, 14) : "transparent"
    readonly property color bd: done ? Theme.tint(Theme.success, 40) : waiting ? Theme.accentFill :
                                accented ? Theme.tint(Theme.accent, 38) : Theme.btnBorder

    implicitWidth: 44
    implicitHeight: 44
    focusPolicy: Qt.StrongFocus
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.onPressAction: clicked()

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            visible: !b.waiting
            name: b.done ? "check" : b.iconName
            color: b.fg
            size: b.done ? 19 : b.iconSize
        }
        Ring {
            anchors.centerIn: parent
            visible: b.waiting
            size: 20
            lineWidth: 2.5
            showNumber: false
            seconds: b.seconds
            trackColor: Theme.tint(b.fg, 30)
            arcColor: b.fg
        }
    }
    background: Rectangle {
        radius: width / 2
        color: b.bg
        border.width: b.visualFocus ? 2 : 1
        border.color: b.visualFocus ? Theme.text : b.bd
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: Theme.text
            opacity: b.down ? 0.12 : 0
        }
    }
}
