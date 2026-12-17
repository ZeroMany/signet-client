import QtQuick 2.12
import QtQuick.Controls.Basic
import "."

// "Press the button on your Signet", with the seconds left (the Signet
// counts them) and Cancel.
Sheet {
    id: prompt
    property string action: "to finish unlocking"
    property int seconds: 10
    property int total: 10

    signal cancel()

    label: "Press the button on your Signet"

    function start(what) {
        action = what
        seconds = total
        open = true
    }

    onDismissed: cancel()

    Column {
        width: parent.width
        spacing: 14
        topPadding: 6

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 96
            height: 96
            radius: 26
            color: Theme.softFill
            Picture {
                id: art
                anchors.centerIn: parent
                width: 48
                height: 62
                name: "press"
                colors: [Theme.soft, Theme.device, Theme.accent]
            }
            Pulse {
                visible: prompt.open
                ringSize: 13 * art.width / 30
                lineWidth: 1.6 * art.width / 30
                x: art.x + art.width * 15 / 30 - width / 2
                y: art.y + art.height * 24 / 38 - height / 2
            }
        }
        SgText {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: prompt.label
            font.pixelSize: 22
            font.weight: Font.Bold
            lineHeight: 28
            lineHeightMode: Text.FixedHeight
        }
        SgText {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: prompt.action
            color: Theme.soft
            lineHeight: 22
            lineHeightMode: Text.FixedHeight
        }
        Ring {
            anchors.horizontalCenter: parent.horizontalCenter
            seconds: prompt.seconds
            total: prompt.total
            Accessible.role: Accessible.StaticText
            Accessible.name: prompt.seconds + " seconds left"
        }
    }
    SgButton {
        width: parent.width
        kind: "outline"
        text: "Cancel"
        onClicked: prompt.cancel()
    }
}
