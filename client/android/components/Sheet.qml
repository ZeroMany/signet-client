import QtQuick 2.12
import QtQuick.Controls.Basic
import "."

// A panel that slides up from the bottom over a dimmed screen: the
// YubiKey and Signet button prompts, and an account's details.
Item {
    id: sheet
    property bool open: false
    // Tapping the dimmed part or Back closes it (details). Prompts that
    // wait for the Signet or the YubiKey have their own Cancel button.
    property bool dismissable: false
    property string label
    default property alias content: column.data

    // The person tapped outside, or pressed Back.
    signal dismissed()

    anchors.fill: parent
    z: 10
    visible: open || panel.y < height - 1

    Rectangle {
        anchors.fill: parent
        color: Theme.scrim
        opacity: sheet.open ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 180 } }
        MouseArea {
            anchors.fill: parent
            onClicked: if (sheet.dismissable) sheet.dismissed()
        }
    }

    Rectangle {
        id: panel
        width: parent.width
        // Rounded at the top only: the bottom corners are below the screen.
        height: column.implicitHeight + 26
        radius: 26
        color: Theme.card
        border.width: 1
        border.color: Theme.cardBorder
        y: sheet.open ? sheet.height - column.implicitHeight : sheet.height
        Behavior on y { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }

        Accessible.role: Accessible.Dialog
        Accessible.name: sheet.label

        // Taps on the panel itself don't reach the dimmed part.
        MouseArea { anchors.fill: parent }

        Column {
            id: column
            x: 20
            width: parent.width - 40
            topPadding: 10
            bottomPadding: 28
            spacing: 18

            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 36
                height: 4
                radius: 2
                color: Theme.btnBorder
            }
        }
    }
}
