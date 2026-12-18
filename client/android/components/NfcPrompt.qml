import QtQuick 2.12
import QtQuick.Controls.Basic
import "."

// "Hold your YubiKey to the phone", with Cancel.
Sheet {
    id: prompt
    property string detail
    signal cancel()

    label: "Hold your YubiKey to the phone"
    onDismissed: cancel()

    Column {
        width: parent.width
        spacing: 14
        topPadding: 6

        Rectangle {
            width: parent.width
            height: 170
            radius: 20
            color: Theme.softFill
            Picture {
                id: art
                anchors.centerIn: parent
                width: 240
                height: 160
                name: "nfc"
                colors: [Theme.field, Theme.btnBorder, Theme.accent, Theme.device, Theme.warning]
            }
            Picture {
                id: wave
                anchors.fill: art
                name: "nfcwave"
                colors: [Theme.accent]
                SequentialAnimation on opacity {
                    running: prompt.open
                    loops: Animation.Infinite
                    NumberAnimation { from: 1; to: 0.15; duration: 700; easing.type: Easing.InOutQuad }
                    NumberAnimation { from: 0.15; to: 1; duration: 700; easing.type: Easing.InOutQuad }
                }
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
            text: prompt.detail
            color: Theme.soft
            lineHeight: 22
            lineHeightMode: Text.FixedHeight
        }
    }
    SgButton {
        width: parent.width
        kind: "outline"
        text: "Cancel"
        onClicked: prompt.cancel()
    }
}
