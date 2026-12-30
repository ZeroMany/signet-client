import QtQuick 2.12
import QtQuick.Controls.Basic
import QtQuick.Layouts 1.12
import "."

// The phone's own settings: theme and accent (kept on this phone), what
// the app does to keep passwords safe (and whether screenshots are
// blocked), and its version.
Rectangle {
    id: page
    objectName: "settingsPage"
    signal back()

    readonly property bool hasPhone: typeof phoneUi !== "undefined" && phoneUi !== null
    color: Theme.window

    RowLayout {
        id: bar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 6
        anchors.rightMargin: 16
        height: 64
        spacing: 4
        IconButton {
            iconName: "chevron-left"
            iconColor: Theme.text
            label: "Back to accounts"
            onClicked: page.back()
        }
        SgText {
            Layout.fillWidth: true
            text: "Settings"
            font.pixelSize: 20
            font.weight: Font.Bold
            Accessible.role: Accessible.Heading
        }
    }

    Flickable {
        id: flick
        anchors.top: bar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        contentWidth: width
        contentHeight: column.implicitHeight + 28
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollIndicator.vertical: ScrollIndicator {}

        Column {
            id: column
            x: 16
            y: 4
            width: flick.width - 32
            spacing: 10

            SectionLabel { text: "Look"; topPadding: 6 }

            Panel {
                width: parent.width
                height: look.implicitHeight + 32
                radius: 18
                Column {
                    id: look
                    x: 16
                    y: 16
                    width: parent.width - 32
                    spacing: 18

                    Column {
                        width: parent.width
                        spacing: 10
                        SgText {
                            text: "Theme"
                            font.weight: Font.DemiBold
                        }
                        Rectangle {
                            width: parent.width
                            height: 50
                            radius: 14
                            color: Theme.inset
                            Row {
                                id: modes
                                x: 4
                                y: 4
                                spacing: 4
                                readonly property real itemWidth: (parent.width - 8 - 8) / 3
                                Repeater {
                                    model: [["system", "System"], ["dark", "Dark"], ["light", "Light"]]
                                    AbstractButton {
                                        id: mode
                                        readonly property bool on: hasPhone && phoneUi.themeMode === modelData[0]
                                        width: modes.itemWidth
                                        height: 42
                                        checkable: false
                                        focusPolicy: Qt.StrongFocus
                                        Accessible.role: Accessible.RadioButton
                                        Accessible.name: modelData[1] + " theme"
                                        Accessible.checkable: true
                                        Accessible.checked: on
                                        Accessible.onPressAction: clicked()
                                        onClicked: if (hasPhone) phoneUi.themeMode = modelData[0]
                                        background: Rectangle {
                                            radius: 10
                                            color: mode.on ? Theme.card : "transparent"
                                            border.width: mode.visualFocus ? 2 : (mode.on ? 1 : 0)
                                            border.color: mode.visualFocus ? Theme.accent : Theme.cardBorder
                                        }
                                        contentItem: SgText {
                                            text: modelData[1]
                                            color: mode.on ? Theme.text : Theme.soft
                                            font.pixelSize: 14
                                            font.weight: Font.DemiBold
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                    }
                                }
                            }
                        }
                        SgText {
                            visible: hasPhone && phoneUi.themeMode === "system"
                            width: parent.width
                            text: "Follows the phone’s dark theme setting."
                            color: Theme.soft
                            font.pixelSize: 13
                        }
                    }

                    Column {
                        width: parent.width
                        spacing: 12
                        RowLayout {
                            width: parent.width
                            SgText {
                                Layout.fillWidth: true
                                text: "Accent color"
                                font.weight: Font.DemiBold
                            }
                            SgText {
                                text: {
                                    if (!hasPhone)
                                        return ""
                                    var i = phoneUi.accentChoices.indexOf(phoneUi.accent)
                                    return i >= 0 ? phoneUi.accentNames[i] : ""
                                }
                                color: Theme.soft
                                font.pixelSize: 13
                            }
                        }
                        Grid {
                            id: swatches
                            width: parent.width
                            columns: 6
                            readonly property int dot: 44
                            columnSpacing: Math.max(2, Math.floor((width - columns * dot) / (columns - 1)))
                            rowSpacing: 12
                            Repeater {
                                model: hasPhone ? phoneUi.accentChoices : []
                                AbstractButton {
                                    id: swatch
                                    readonly property bool on: hasPhone && phoneUi.accent === modelData
                                    width: swatches.dot
                                    height: swatches.dot
                                    focusPolicy: Qt.StrongFocus
                                    Accessible.role: Accessible.RadioButton
                                    Accessible.name: phoneUi.accentNames[index]
                                    Accessible.checkable: true
                                    Accessible.checked: on
                                    Accessible.onPressAction: clicked()
                                    onClicked: phoneUi.accent = modelData
                                    background: Item {
                                        Rectangle {
                                            visible: swatch.on || swatch.visualFocus
                                            anchors.centerIn: parent
                                            width: parent.width + 10
                                            height: width
                                            radius: width / 2
                                            color: "transparent"
                                            border.width: 2
                                            border.color: swatch.visualFocus && !swatch.on ? Theme.text : modelData
                                        }
                                        Rectangle {
                                            anchors.fill: parent
                                            radius: width / 2
                                            color: modelData
                                        }
                                    }
                                    contentItem: Item {
                                        Icon {
                                            visible: swatch.on
                                            anchors.centerIn: parent
                                            name: "check"
                                            color: Theme.contrast(Qt.darker("#17130A", 1.0), Qt.darker(modelData, 1.0)) >= 4.5 ? "#17130A" : "#FFFFFF"
                                            size: 18
                                        }
                                    }
                                }
                            }
                        }
                        SgText {
                            width: parent.width
                            text: Theme.light ? "The same colors as Signet Vibe on your computer, a little darker on the light theme so text stays easy to read." :
                                                "The same colors as Signet Vibe on your computer."
                            color: Theme.soft
                            font.pixelSize: 13
                            lineHeight: 19
                            lineHeightMode: Text.FixedHeight
                        }
                    }
                }
            }

            SectionLabel { text: "Safety"; topPadding: 10 }

            Panel {
                width: parent.width
                height: safety.implicitHeight
                radius: 18
                Column {
                    id: safety
                    width: parent.width
                    Repeater {
                        model: [
                            ["copy", "Copied passwords clear after 30 s",
                             "And right away when you lock. Android 13 and later hide them from the clipboard preview."],
                            ["lock", "Locks when the phone locks",
                             "Also after 2 minutes without use, or when the Signet is unplugged."]
                        ]
                        Item {
                            width: safety.width
                            height: safetyRow.implicitHeight + 28
                            Rectangle {
                                visible: index > 0
                                width: parent.width
                                height: 1
                                color: Theme.line
                            }
                            Row {
                                id: safetyRow
                                x: 16
                                y: 14
                                width: parent.width - 32
                                spacing: 14
                                Icon {
                                    name: modelData[0]
                                    color: Theme.soft
                                    size: 20
                                }
                                Column {
                                    width: parent.width - 34
                                    spacing: 2
                                    SgText {
                                        width: parent.width
                                        text: modelData[1]
                                        font.weight: Font.Medium
                                    }
                                    SgText {
                                        width: parent.width
                                        text: modelData[2]
                                        color: Theme.soft
                                        font.pixelSize: 13
                                        lineHeight: 18
                                        lineHeightMode: Text.FixedHeight
                                    }
                                }
                            }
                        }
                    }

                    Item {
                        objectName: "screenshotRow"
                        width: safety.width
                        height: Math.max(shotRow.implicitHeight, shotSwitch.implicitHeight) + 28
                        Rectangle {
                            width: parent.width
                            height: 1
                            color: Theme.line
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: shotSwitch.clicked()
                        }
                        Row {
                            id: shotRow
                            x: 16
                            y: 14
                            width: parent.width - 32 - shotSwitch.width - 12
                            spacing: 14
                            Icon {
                                name: "eye-off"
                                color: Theme.soft
                                size: 20
                            }
                            Column {
                                width: parent.width - 34
                                spacing: 2
                                SgText {
                                    width: parent.width
                                    text: "Block screenshots"
                                    font.weight: Font.Medium
                                }
                                SgText {
                                    width: parent.width
                                    text: shotSwitch.on ?
                                              "Screenshots and screen recordings of Signet Vibe come out black, and the recent apps list shows a blank card." :
                                              "Screenshots and screen recordings can show your account names and usernames."
                                    color: Theme.soft
                                    font.pixelSize: 13
                                    lineHeight: 18
                                    lineHeightMode: Text.FixedHeight
                                }
                            }
                        }
                        SgSwitch {
                            id: shotSwitch
                            objectName: "screenshotSwitch"
                            anchors.right: parent.right
                            anchors.rightMargin: 16
                            anchors.verticalCenter: parent.verticalCenter
                            label: "Block screenshots"
                            on: !hasPhone || phoneUi.blockScreenshots
                            onClicked: if (hasPhone) phoneUi.blockScreenshots = !phoneUi.blockScreenshots
                        }
                    }
                }
            }

            SectionLabel { text: "About"; topPadding: 10 }

            Panel {
                width: parent.width
                height: about.implicitHeight + 28
                radius: 18
                Row {
                    id: about
                    x: 16
                    y: 14
                    width: parent.width - 32
                    spacing: 14
                    Brand {
                        size: 26
                    }
                    Column {
                        width: parent.width - 40
                        spacing: 2
                        SgText {
                            objectName: "versionText"
                            width: parent.width
                            text: "Signet Vibe " + (hasPhone ? phoneUi.versionText : "")
                            font.weight: Font.DemiBold
                        }
                        SgText {
                            width: parent.width
                            text: "Read-only on the phone: add and change accounts with Signet Vibe on a computer.\n" +
                                  "An unofficial personal project, based on signet-client by nthdimtech."
                            color: Theme.soft
                            font.pixelSize: 13
                            lineHeight: 18
                            lineHeightMode: Text.FixedHeight
                        }
                    }
                }
            }
        }
    }
}
