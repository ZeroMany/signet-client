import QtQuick 2.12
import "."

// A ring that grows and fades around a button in a picture, to say
// "press here". Place it with its center on the button.
Rectangle {
    id: pulse
    property int ringSize: 22
    property real lineWidth: 2
    property color ringColor: Theme.accent

    width: ringSize
    height: ringSize
    radius: width / 2
    color: "transparent"
    border.width: lineWidth
    border.color: ringColor
    opacity: 0.9

    ParallelAnimation {
        running: pulse.visible
        loops: Animation.Infinite
        NumberAnimation { target: pulse; property: "scale"; from: 1; to: 1.9; duration: 1400; easing.type: Easing.OutQuad }
        NumberAnimation { target: pulse; property: "opacity"; from: 0.9; to: 0; duration: 1400; easing.type: Easing.OutQuad }
    }
}
