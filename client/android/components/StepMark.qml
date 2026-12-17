import QtQuick 2.12
import "."

// One step of unlocking: a numbered ring and its name, lit while it's the
// current step.
Row {
    property int number: 1
    property string label
    property bool current: false
    spacing: 6
    Accessible.role: Accessible.StaticText
    Accessible.name: "Step " + number + ", " + label + (current ? ", now" : "")

    Rectangle {
        width: 22
        height: 22
        radius: 11
        color: "transparent"
        border.width: 1.5
        border.color: current ? Theme.accent : Theme.btnBorder
        anchors.verticalCenter: parent.verticalCenter
        SgText {
            anchors.centerIn: parent
            text: number
            color: current ? Theme.text : Theme.faint
            font.pixelSize: 11
            font.weight: Font.DemiBold
        }
    }
    SgText {
        text: label
        color: current ? Theme.text : Theme.faint
        font.pixelSize: 13
        font.weight: Font.DemiBold
        wrapMode: Text.NoWrap
        anchors.verticalCenter: parent.verticalCenter
    }
}
