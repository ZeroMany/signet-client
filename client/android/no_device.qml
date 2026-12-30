import QtQuick 2.12
import QtQuick.Layouts 1.12
import "components"

// No Signet plugged in.
Item {
    id: screen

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
                height: 200
                radius: 22
                Picture {
                    id: art
                    anchors.centerIn: parent
                    width: Math.min(300, parent.width - 16)
                    height: width * 176 / 300
                    name: "plug"
                    colors: [Theme.field, Theme.btnBorder, Theme.window, Theme.soft, Theme.device, Theme.success, Theme.accent]
                }
                Pulse {
                    ringSize: 22 * art.width / 300
                    x: art.x + art.width * 210 / 300 - width / 2
                    y: art.y + art.height * 88 / 176 - height / 2
                }
            }

            ColumnLayout {
                width: parent.width
                spacing: 10
                SgText {
                    Layout.fillWidth: true
                    text: "Plug in your Signet"
                    font.pixelSize: 28
                    font.weight: Font.Bold
                    lineHeight: 34
                    lineHeightMode: Text.FixedHeight
                    Accessible.role: Accessible.Heading
                }
                SgText {
                    Layout.fillWidth: true
                    text: "Connect it to this phone’s USB port. Most phones need a small USB OTG adapter or " +
                          "cable. Signet Vibe opens by itself when it sees the device."
                    color: Theme.soft
                    font.pixelSize: 16
                    lineHeight: 24
                    lineHeightMode: Text.FixedHeight
                }
            }

            Panel {
                width: parent.width
                implicitHeight: steps.implicitHeight + 32
                Column {
                    id: steps
                    x: 16
                    y: 16
                    width: parent.width - 32
                    spacing: 12
                    Repeater {
                        model: ["Plug the Signet in. Android may ask to let Signet Vibe use it: tap Allow.",
                                "Keep it plugged in while you use your accounts."]
                        Row {
                            width: steps.width
                            spacing: 12
                            Rectangle {
                                width: 24
                                height: 24
                                radius: 12
                                color: Theme.tag
                                SgText {
                                    anchors.centerIn: parent
                                    text: index + 1
                                    font.pixelSize: 12
                                    font.weight: Font.Bold
                                }
                            }
                            SgText {
                                width: steps.width - 36
                                text: modelData
                                color: Theme.soft
                                font.pixelSize: 14
                                lineHeight: 20
                                lineHeightMode: Text.FixedHeight
                            }
                        }
                    }
                }
            }

            footer: Column {
                width: parent.width
                spacing: 14

                SgText {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: "Signet Vibe works fully offline. Your passwords stay on the device."
                    color: Theme.faint
                    font.pixelSize: 13
                    lineHeight: 19
                    lineHeightMode: Text.FixedHeight
                }
            }
        }
    }
}
