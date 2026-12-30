import QtQuick 2.12
import "components"

// A Signet is plugged in and the app is talking to it.
Item {
    PreHeader {
        id: header
        anchors.top: parent.top
    }
    Column {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 32
        anchors.rightMargin: 32
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: -40
        spacing: 18

        Spinner {
            anchors.horizontalCenter: parent.horizontalCenter
        }
        SgText {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: "Connecting to your Signet"
            font.pixelSize: 20
            font.weight: Font.Bold
        }
        SgText {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: "If Android asks whether Signet Vibe may use the USB device, tap Allow."
            color: Theme.soft
            lineHeight: 22
            lineHeightMode: Text.FixedHeight
        }
    }
}
