import QtQuick 2.12
import "."

// The Signet logo in the accent color.
Picture {
    property int size: 28
    width: size
    height: size
    name: "brand"
    colors: [Theme.accent, Theme.accentInk]
}
