import QtQuick 2.12
import "."

// A small capital heading over a group of settings.
SgText {
    leftPadding: 4
    color: Theme.faint
    font.pixelSize: 12
    font.weight: Font.DemiBold
    font.letterSpacing: 0.7
    font.capitalization: Font.AllUppercase
    wrapMode: Text.NoWrap
}
