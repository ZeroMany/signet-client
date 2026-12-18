import QtQuick 2.12
import QtQuick.Controls.Basic
import "."

// A square button with only an icon (Settings, Back, Show password).
// Always give it a label for screen readers.
AbstractButton {
    id: b
    property string iconName
    property color iconColor: Theme.btnText
    property int iconSize: 22
    property string label
    property int radius: 14

    implicitWidth: 48
    implicitHeight: 48
    focusPolicy: Qt.StrongFocus
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.onPressAction: clicked()

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: b.iconName
            color: b.iconColor
            size: b.iconSize
        }
    }
    background: Rectangle {
        radius: b.radius
        color: b.down ? Theme.tint(Theme.text, 10) : "transparent"
        border.width: b.visualFocus ? 2 : 0
        border.color: Theme.accent
    }
}
