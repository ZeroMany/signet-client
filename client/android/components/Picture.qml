import QtQuick 2.12
import "."

// A picture from phoneicons.cpp, in several colors (in the order the
// picture lists them).
Image {
    property string name
    property var colors: []

    function idFor() {
        var parts = [name]
        for (var i = 0; i < colors.length; i++)
            parts.push(Theme.hex(colors[i]))
        return parts.join("/")
    }

    sourceSize: Qt.size(width, height)
    source: name ? "image://icon/" + idFor() : ""
    fillMode: Image.PreserveAspectFit
    smooth: true
    Accessible.ignored: true
}
