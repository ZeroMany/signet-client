import QtQuick 2.12
import "."

// A turning ring: "working on it".
Item {
    id: spinner
    property int size: 44
    property real lineWidth: 4
    property color trackColor: Theme.line
    property color arcColor: Theme.accent
    width: size
    height: size

    Canvas {
        id: canvas
        anchors.fill: parent
        property color track: spinner.trackColor
        property color arc: spinner.arcColor
        onTrackChanged: requestPaint()
        onArcChanged: requestPaint()
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            var r = (width - spinner.lineWidth) / 2
            ctx.lineWidth = spinner.lineWidth
            ctx.lineCap = "round"
            ctx.strokeStyle = track
            ctx.beginPath()
            ctx.arc(width / 2, height / 2, r, 0, 2 * Math.PI)
            ctx.stroke()
            ctx.strokeStyle = arc
            ctx.beginPath()
            ctx.arc(width / 2, height / 2, r, -Math.PI / 2, 0)
            ctx.stroke()
        }
        RotationAnimator on rotation {
            running: spinner.visible
            from: 0
            to: 360
            duration: 900
            loops: Animation.Infinite
        }
    }
}
