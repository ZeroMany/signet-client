import QtQuick 2.12
import "."

// Text on the phone screens. Always plain text: names from the Signet are
// shown exactly as written, never read as formatting.
Text {
    color: Theme.text
    font.pixelSize: 15
    wrapMode: Text.WordWrap
    textFormat: Text.PlainText
}
