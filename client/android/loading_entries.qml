import QtQuick 2.12
import "components"

// Reading the accounts from the Signet after unlocking.
Item {
    PreHeader {
        id: header
        anchors.top: parent.top
    }
    Column {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 40
        anchors.rightMargin: 40
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: -50
        spacing: 16

        SgText {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: "Opening your accounts"
            font.pixelSize: 20
            font.weight: Font.Bold
        }
        // signetdevicemanager.cpp sets "to" and "value" as it reads.
        Rectangle {
            id: loadingProgress
            objectName: "loadingProgress"
            property real from: 0
            property real to: 0
            property real value: 0
            readonly property real part: to > from ? Math.min(1, (value - from) / (to - from)) : 0

            width: parent.width
            height: 8
            radius: 4
            color: Theme.line
            Accessible.role: Accessible.ProgressBar
            Accessible.name: "Reading accounts"
            Rectangle {
                width: Math.max(height, parent.width * loadingProgress.part)
                height: parent.height
                radius: 4
                color: Theme.accent
                Behavior on width { NumberAnimation { duration: 120 } }
            }
        }
        SgText {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: loadingProgress.to > 0 ?
                      "Reading " + Math.round(loadingProgress.value) + " of " + Math.round(loadingProgress.to) +
                      " from your Signet" : "Reading your Signet"
            color: Theme.soft
            font.pixelSize: 14
        }
    }
}
