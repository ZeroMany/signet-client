import QtQuick 2.12
import QtQuick.Controls.Basic
import "."

// An on/off switch in the accent color, 52 by 32 like Android's own.
AbstractButton {
    id: toggle
    property bool on: false
    property string label: ""

    implicitWidth: 52
    implicitHeight: 48
    focusPolicy: Qt.StrongFocus
    Accessible.role: Accessible.CheckBox
    Accessible.name: label
    Accessible.checkable: true
    Accessible.checked: on
    Accessible.onPressAction: clicked()

    background: Item {}
    contentItem: Item {
        Rectangle {
            id: track
            anchors.verticalCenter: parent.verticalCenter
            width: 52
            height: 32
            radius: 16
            color: toggle.on ? Theme.accentFill : Theme.inset
            border.width: toggle.visualFocus ? 2 : (toggle.on ? 0 : 2)
            border.color: toggle.visualFocus ? Theme.text : Theme.btnBorder
            Behavior on color { ColorAnimation { duration: 120 } }

            Rectangle {
                width: toggle.on ? 24 : 16
                height: width
                radius: width / 2
                anchors.verticalCenter: parent.verticalCenter
                x: toggle.on ? parent.width - width - 4 : 8
                color: toggle.on ? Theme.accentInk : Theme.soft
                Behavior on x { NumberAnimation { duration: 120 } }
            }
        }
    }
}
