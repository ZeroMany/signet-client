import QtQuick 2.12
import "."

// The logo and name above the screens shown before unlocking.
Item {
    width: parent ? parent.width : 0
    implicitHeight: 40 + row.height
    Row {
        id: row
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        spacing: 10
        Brand {
            size: 30
            anchors.verticalCenter: parent.verticalCenter
        }
        SgText {
            text: "Signet Vibe"
            font.pixelSize: 20
            font.weight: Font.Bold
            anchors.verticalCenter: parent.verticalCenter
        }
    }
}
