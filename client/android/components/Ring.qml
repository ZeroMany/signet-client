import QtQuick 2.12
import "."

// A ring that empties as the seconds run out, with the seconds left in
// the middle (or nothing, for the small one on a list button).
Item {
    id: ring
    property int size: 52
    property real lineWidth: 4.3
    property int seconds: 10
    property int total: 10
    property bool showNumber: true
    property color trackColor: Theme.line
    property color arcColor: Theme.accent
    property color textColor: Theme.text

    width: size
    height: size

    Canvas {
        id: canvas
        anchors.fill: parent
        property real part: ring.total > 0 ? Math.max(0, Math.min(1, ring.seconds / ring.total)) : 0
        property color track: ring.trackColor
        property color arc: ring.arcColor
        onPartChanged: requestPaint()
        onTrackChanged: requestPaint()
        onArcChanged: requestPaint()
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            var r = (width - ring.lineWidth) / 2
            ctx.lineWidth = ring.lineWidth
            ctx.lineCap = "round"
            ctx.strokeStyle = track
            ctx.beginPath()
            ctx.arc(width / 2, height / 2, r, 0, 2 * Math.PI)
            ctx.stroke()
            if (part > 0) {
                ctx.strokeStyle = arc
                ctx.beginPath()
                ctx.arc(width / 2, height / 2, r, -Math.PI / 2, -Math.PI / 2 + 2 * Math.PI * part)
                ctx.stroke()
            }
        }
    }

    Text {
        visible: ring.showNumber
        anchors.centerIn: parent
        text: ring.seconds
        color: ring.textColor
        font.pixelSize: 16
        font.weight: Font.Bold
        Accessible.ignored: true
    }
}
