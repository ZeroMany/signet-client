import QtQuick 2.9
import QtQuick.Window 2.3
import QtQuick.Controls 2.3
import "components" as Components

Item {
    id: loginComponent
    objectName: "loginComponent"
    signal loginSignal(string password, bool useRecovery, string recoverySecret)
    signal cancelTouchSignal()

    property bool hardwareKey: false
    property bool busy: false

    // Called from signetdevicemanager.cpp. Every function takes two
    // arguments; unused ones are ignored.
    function setHardwareKey(required, note)
    {
        hardwareKey = required
        hardwareKeyNote.text = note
        if (!required)
            useRecovery.checked = false
    }

    function setBusy(isBusy, text)
    {
        busy = isBusy
        busyLabel.text = isBusy ? text : ""
        if (isBusy)
            errorLabel.visible = false
    }

    function loginFailed(message, unused)
    {
        setBusy(false, "")
        password.text = ""
        recoverySecret.text = ""
        errorLabel.text = message
        errorLabel.visible = true
    }

    function showTouchPrompt(text, unused)
    {
        touchText.text = text
        touchPrompt.open()
    }

    function hideTouchPrompt(a, b)
    {
        touchPrompt.close()
    }

    Flickable {
        anchors.fill: parent
        contentHeight: column.height + 20
        clip: true

        Column {
            id: column
            y: 10
            width: parent.width
            spacing: 10

            Components.Banner {
                id: banner
            }

            Label {
                text: "Master password"
                anchors.horizontalCenter: parent.horizontalCenter
            }

            TextField {
                id: password
                width: parent.width * 0.8
                anchors.horizontalCenter: parent.horizontalCenter
                echoMode: TextInput.Password
                enabled: !busy
                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhSensitiveData | Qt.ImhNoAutoUppercase
                onTextChanged: errorLabel.visible = false
                onAccepted: unlock.clicked()
            }

            Label {
                id: hardwareKeyNote
                visible: hardwareKey
                width: parent.width * 0.8
                anchors.horizontalCenter: parent.horizontalCenter
                wrapMode: Text.WordWrap
            }

            CheckBox {
                id: useRecovery
                visible: hardwareKey
                enabled: !busy
                width: parent.width * 0.8
                anchors.horizontalCenter: parent.horizontalCenter
                text: "I don't have my YubiKey: use my recovery secret instead"
            }

            TextField {
                id: recoverySecret
                visible: hardwareKey && useRecovery.checked
                enabled: !busy
                width: parent.width * 0.8
                anchors.horizontalCenter: parent.horizontalCenter
                placeholderText: "Recovery secret (40 characters, 0-9 and a-f)"
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhSensitiveData | Qt.ImhNoAutoUppercase
            }

            Button {
                id: unlock
                text: "Unlock"
                enabled: !busy
                anchors.horizontalCenter: parent.horizontalCenter
                onClicked: {
                    Qt.inputMethod.hide()
                    loginSignal(password.text, useRecovery.checked, recoverySecret.text)
                    password.text = ""
                    recoverySecret.text = ""
                }
            }

            BusyIndicator {
                running: busy
                visible: busy
                anchors.horizontalCenter: parent.horizontalCenter
            }

            Label {
                id: busyLabel
                visible: busy
                width: parent.width * 0.8
                anchors.horizontalCenter: parent.horizontalCenter
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }

            Label {
                id: errorLabel
                objectName: "badpasswordWarning"
                visible: false
                color: "#b00020"
                width: parent.width * 0.8
                anchors.horizontalCenter: parent.horizontalCenter
                wrapMode: Text.WordWrap
            }
        }
    }

    // "Hold your YubiKey to the phone", with Cancel.
    Popup {
        id: touchPrompt
        modal: true
        closePolicy: Popup.NoAutoClose
        width: parent.width * 0.85
        x: (parent.width - width) / 2
        y: (parent.height - height) / 3
        Column {
            width: parent.width
            spacing: 12
            Label {
                text: "YubiKey"
                font.bold: true
            }
            Label {
                id: touchText
                width: parent.width
                wrapMode: Text.WordWrap
            }
            Button {
                text: "Cancel"
                anchors.right: parent.right
                onClicked: {
                    touchPrompt.close()
                    cancelTouchSignal()
                }
            }
        }
    }
}
