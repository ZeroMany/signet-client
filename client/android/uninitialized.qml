import QtQuick 2.12
import QtQuick.Layouts 1.12
import "components"

// The Signet has no vault yet: it's set up on a computer.
Item {
    id: screen
    objectName: "uninitializedItem"
    signal retrySignal()

    PreHeader {
        id: header
        anchors.top: parent.top
    }

    Item {
        anchors.top: header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        ScreenColumn {
            Panel {
                width: parent.width
                height: 180
                radius: 22
                Picture {
                    anchors.centerIn: parent
                    width: 120
                    height: 140
                    name: "notsetup"
                    colors: [Theme.soft, Theme.device, Theme.warning]
                }
            }
            SgText {
                width: parent.width
                text: "This Signet isn’t set up yet"
                font.pixelSize: 28
                font.weight: Font.Bold
                lineHeight: 34
                lineHeightMode: Text.FixedHeight
                Accessible.role: Accessible.Heading
            }
            SgText {
                width: parent.width
                text: "Set it up with the Signet app on a computer first: it makes your master password and " +
                      "your first backup. Then plug it in here again."
                color: Theme.soft
                font.pixelSize: 16
                lineHeight: 24
                lineHeightMode: Text.FixedHeight
            }
            footer: Column {
                width: parent.width
                spacing: 14
                SgButton {
                    width: parent.width
                    kind: "outline"
                    text: "Try again"
                    onClicked: screen.retrySignal()
                }
            }
        }
    }
}
