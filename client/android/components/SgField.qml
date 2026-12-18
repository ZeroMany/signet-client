import QtQuick 2.12
import QtQuick.Controls.Basic
import "."

// A text box for a password or the recovery secret, with an eye button to
// show what was typed.
Rectangle {
    id: box
    property alias text: input.text
    property alias input: input
    property string placeholder: ""
    property string label: ""
    property bool secret: true
    property bool canReveal: true
    property bool revealed: false
    property bool error: false
    property bool accentBorder: false

    signal accepted()

    function clear() {
        input.text = ""
        revealed = false
    }

    implicitHeight: 54
    radius: 14
    color: Theme.field
    border.width: input.activeFocus ? 2 : 1.5
    border.color: error ? Theme.danger : (input.activeFocus || accentBorder) ? Theme.tint(Theme.accent, 70) : Theme.fieldBorder

    TextField {
        id: input
        anchors.left: parent.left
        anchors.right: eye.visible ? eye.left : parent.right
        anchors.leftMargin: 4
        anchors.rightMargin: eye.visible ? 0 : 4
        anchors.verticalCenter: parent.verticalCenter
        height: parent.height - 4
        leftPadding: 12
        rightPadding: 8
        echoMode: box.secret && !box.revealed ? TextInput.Password : TextInput.Normal
        passwordCharacter: "•"
        color: Theme.text
        selectionColor: Theme.tint(Theme.accent, 45)
        selectedTextColor: Theme.text
        placeholderText: box.placeholder
        placeholderTextColor: Theme.faint
        font.pixelSize: 17
        inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhSensitiveData | Qt.ImhNoAutoUppercase |
                          (box.secret && !box.revealed ? Qt.ImhHiddenText : 0)
        background: Item {}
        Accessible.name: box.label
        onAccepted: box.accepted()
    }

    IconButton {
        id: eye
        visible: box.secret && box.canReveal
        anchors.right: parent.right
        anchors.rightMargin: 4
        anchors.verticalCenter: parent.verticalCenter
        width: 46
        height: 46
        radius: 12
        iconName: box.revealed ? "eye-off" : "eye"
        iconSize: 20
        iconColor: Theme.soft
        label: box.revealed ? "Hide " + box.label.toLowerCase() : "Show " + box.label.toLowerCase()
        focusPolicy: Qt.NoFocus
        onClicked: box.revealed = !box.revealed
    }
}
