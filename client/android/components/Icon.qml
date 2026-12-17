import QtQuick 2.12
import "."

// A line icon from phoneicons.cpp in one color.
Image {
    property string name
    property color color: Theme.text
    property int size: 20

    width: size
    height: size
    sourceSize: Qt.size(size, size)
    source: name ? Theme.icon(name, color) : ""
    fillMode: Image.PreserveAspectFit
    smooth: true
    Accessible.ignored: true
}
