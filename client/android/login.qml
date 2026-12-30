import QtQuick 2.12
import QtQuick.Controls.Basic
import QtQuick.Layouts 1.12
import "components"

// Unlock: the master password, then (if this Signet needs one) the
// YubiKey held to the phone or the recovery secret, then the Signet's
// button.
Item {
    id: loginComponent
    objectName: "loginComponent"
    signal loginSignal(string password, bool useRecovery, string recoverySecret)
    signal cancelTouchSignal()
    signal cancelButtonSignal()

    property bool hardwareKey: false
    property int keySlot: 0
    property bool useRecovery: false
    property bool busy: false
    property string busyText: ""
    property string errorText: ""
    // "": a plain error; "nfc": NFC is off; "nonfc": this phone has no NFC.
    property string errorKind: ""
    property string lockNote: ""

    readonly property int nfcState: typeof phoneUi !== "undefined" && phoneUi ? phoneUi.nfcState : 0
    readonly property bool needsKey: hardwareKey && !useRecovery
    readonly property bool nfcOff: needsKey && nfcState === 2
    readonly property bool noNfc: needsKey && nfcState === 1
    readonly property string slotText: keySlot ? " (slot " + keySlot + ")" : ""
    readonly property int step: nfcPrompt.open ? 2 : pressPrompt.open ? 3 : 1

    focus: true

    // Called from signetdevicemanager.cpp. Every function takes two
    // arguments; unused ones are ignored.
    function setHardwareKey(required, slot)
    {
        hardwareKey = required
        keySlot = slot
        if (!required)
            useRecovery = false
    }

    function setBusy(isBusy, text)
    {
        busy = isBusy
        busyText = isBusy ? text : ""
        if (isBusy) {
            errorText = ""
            errorKind = ""
        }
    }

    function loginFailed(message, kind)
    {
        setBusy(false, "")
        nfcPrompt.open = false
        pressPrompt.open = false
        password.clear()
        recoverySecret.clear()
        errorText = message
        errorKind = kind ? kind : ""
    }

    function showTouchPrompt(text, unused)
    {
        nfcPrompt.detail = text
        nfcPrompt.open = true
    }

    function hideTouchPrompt(a, b)
    {
        nfcPrompt.open = false
    }

    function showButtonPrompt(a, b)
    {
        nfcPrompt.open = false
        pressPrompt.start("to finish unlocking")
    }

    function setButtonSeconds(seconds, unused)
    {
        pressPrompt.seconds = seconds
    }

    function hideButtonPrompt(a, b)
    {
        pressPrompt.open = false
    }

    function setLockNote(text, unused)
    {
        lockNote = text
    }

    function unlock()
    {
        if (busy)
            return
        if (password.text.trim() === "") {
            errorText = "Type your master password first."
            errorKind = ""
            password.input.forceActiveFocus()
            return
        }
        if (nfcOff) {
            errorText = "Turn on NFC first, or use your recovery secret."
            errorKind = "nfc"
            return
        }
        if (noNfc) {
            errorText = "Use your recovery secret to unlock on this phone."
            errorKind = "nonfc"
            return
        }
        Qt.inputMethod.hide()
        lockNote = ""
        loginSignal(password.text, useRecovery, recoverySecret.text)
        password.clear()
        recoverySecret.clear()
    }

    Component.onCompleted: {
        if (typeof phoneUi !== "undefined" && phoneUi)
            phoneUi.watchNfc = true
    }
    Component.onDestruction: {
        if (typeof phoneUi !== "undefined" && phoneUi)
            phoneUi.watchNfc = false
    }

    Keys.onBackPressed: (event) => {
        if (pressPrompt.open) {
            pressPrompt.cancel()
            event.accepted = true
        } else if (nfcPrompt.open) {
            nfcPrompt.cancel()
            event.accepted = true
        } else if (useRecovery) {
            useRecovery = false
            event.accepted = true
        } else {
            event.accepted = false
        }
    }

    PreHeader {
        id: header
        anchors.top: parent.top
    }

    Item {
        anchors.top: header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        ScreenColumn {
            id: column
            topPadding: 18
            bottomPadding: 24
            spacing: 18

            // Which Signet is plugged in.
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                implicitWidth: pill.implicitWidth + 24
                implicitHeight: 30
                radius: 15
                color: Theme.tag
                Row {
                    id: pill
                    anchors.centerIn: parent
                    spacing: 8
                    Rectangle {
                        width: 8
                        height: 8
                        radius: 4
                        color: Theme.success
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    SgText {
                        text: (typeof phoneUi !== "undefined" && phoneUi && phoneUi.deviceName ?
                                   phoneUi.deviceName : "Signet") + " connected"
                        color: Theme.btnText
                        font.pixelSize: 13
                        font.weight: Font.Medium
                    }
                }
            }

            // Why it's locked, after a lock.
            Panel {
                visible: lockNote !== ""
                width: parent.width
                implicitHeight: noteRow.implicitHeight + 24
                radius: 14
                Accessible.role: Accessible.StaticText
                Accessible.name: lockNote
                Row {
                    id: noteRow
                    x: 14
                    y: 12
                    width: parent.width - 28
                    spacing: 12
                    Icon {
                        name: "lock"
                        color: Theme.btnText
                        size: 18
                    }
                    SgText {
                        width: parent.width - 30
                        text: lockNote
                        color: Theme.btnText
                        font.pixelSize: 14
                        lineHeight: 20
                        lineHeightMode: Text.FixedHeight
                    }
                }
            }

            // 1 Password, 2 YubiKey (or Secret), 3 Signet button.
            RowLayout {
                visible: hardwareKey
                width: parent.width
                spacing: 8
                StepMark { number: 1; label: "Password"; current: loginComponent.step === 1 }
                Rectangle { Layout.fillWidth: true; Layout.minimumWidth: 6; height: 1; color: Theme.line }
                StepMark { number: 2; label: useRecovery ? "Secret" : "YubiKey"; current: loginComponent.step === 2 }
                Rectangle { Layout.fillWidth: true; Layout.minimumWidth: 6; height: 1; color: Theme.line }
                StepMark { number: 3; label: "Signet button"; current: loginComponent.step === 3 }
            }

            ColumnLayout {
                width: parent.width
                spacing: 8
                SgText {
                    Layout.fillWidth: true
                    text: "Unlock your Signet"
                    font.pixelSize: 28
                    font.weight: Font.Bold
                    lineHeight: 34
                    lineHeightMode: Text.FixedHeight
                    Accessible.role: Accessible.Heading
                }
                SgText {
                    Layout.fillWidth: true
                    text: useRecovery ? "Enter your master password and your recovery secret, then press the button on your Signet." :
                          hardwareKey ? "Enter your master password. Next you’ll hold your YubiKey to the phone, then press the button on your Signet." :
                          "Enter your master password, then press the button on your Signet."
                    color: Theme.soft
                    lineHeight: 22
                    lineHeightMode: Text.FixedHeight
                }
            }

            ColumnLayout {
                width: parent.width
                spacing: 8
                SgText {
                    text: "Master password"
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                }
                SgField {
                    id: password
                    objectName: "passwordField"
                    Layout.fillWidth: true
                    label: "Master password"
                    enabled: !busy
                    accentBorder: true
                    error: errorText !== "" && errorKind === ""
                    onAccepted: unlock()
                    input.onTextChanged: {
                        if (errorKind === "")
                            errorText = ""
                    }
                }
                RowLayout {
                    visible: errorText !== ""
                    Layout.fillWidth: true
                    spacing: 8
                    Icon {
                        Layout.alignment: Qt.AlignTop
                        Layout.topMargin: 1
                        name: "alert"
                        color: Theme.danger
                        size: 18
                    }
                    SgText {
                        objectName: "badpasswordWarning"
                        Layout.fillWidth: true
                        text: errorText
                        color: Theme.danger
                        font.pixelSize: 14
                        lineHeight: 20
                        lineHeightMode: Text.FixedHeight
                        Accessible.role: Accessible.AlertMessage
                        Accessible.name: text
                    }
                }
            }

            ColumnLayout {
                visible: hardwareKey && useRecovery
                width: parent.width
                spacing: 8
                SgText {
                    text: "Recovery secret"
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                }
                SgField {
                    id: recoverySecret
                    Layout.fillWidth: true
                    label: "Recovery secret"
                    placeholder: "40 characters, 0 to 9 and a to f"
                    enabled: !busy
                    onAccepted: unlock()
                }
                SgButton {
                    kind: "text"
                    leftPadding: 0
                    implicitHeight: 44
                    fontSize: 14
                    enabled: !busy
                    text: "I have my YubiKey after all"
                    onClicked: {
                        useRecovery = false
                        recoverySecret.clear()
                    }
                }
            }

            SgButton {
                width: parent.width
                implicitHeight: 54
                kind: "primary"
                fontSize: 16
                text: busy ? (busyText || "Unlocking…") : "Unlock"
                busy: loginComponent.busy
                enabled: !busy
                dimmed: password.text === "" && !busy
                onClicked: unlock()
            }

            // NFC is off: the YubiKey can't be read.
            Rectangle {
                visible: nfcOff
                width: parent.width
                implicitHeight: nfcCol.implicitHeight + 28
                radius: 14
                color: Theme.tint(Theme.warning, errorKind === "nfc" ? 16 : 9)
                border.width: 1
                border.color: Theme.tint(Theme.warning, errorKind === "nfc" ? 70 : 40)
                Column {
                    id: nfcCol
                    x: 14
                    y: 14
                    width: parent.width - 28
                    spacing: 12
                    Row {
                        width: parent.width
                        spacing: 12
                        Icon {
                            name: "nfc-off"
                            color: Theme.warning
                            size: 24
                        }
                        Column {
                            width: parent.width - 36
                            spacing: 3
                            SgText {
                                width: parent.width
                                text: "NFC is turned off"
                                font.weight: Font.DemiBold
                            }
                            SgText {
                                width: parent.width
                                text: "This Signet also needs your YubiKey" + slotText + ", and the phone reads it over NFC."
                                color: Theme.btnText
                                font.pixelSize: 14
                                lineHeight: 20
                                lineHeightMode: Text.FixedHeight
                            }
                        }
                    }
                    Flow {
                        width: parent.width
                        spacing: 8
                        SgButton {
                            kind: "solid"
                            implicitHeight: 44
                            radius: 12
                            fontSize: 14
                            text: "Turn on NFC"
                            iconName: "external"
                            iconAfter: true
                            iconSize: 15
                            onClicked: {
                                if (errorKind === "nfc") {
                                    errorText = ""
                                    errorKind = ""
                                }
                                if (typeof phoneUi !== "undefined" && phoneUi)
                                    phoneUi.openNfcSettings()
                            }
                        }
                        SgButton {
                            kind: "text"
                            implicitHeight: 44
                            fontSize: 14
                            text: "Use recovery secret"
                            onClicked: {
                                useRecovery = true
                                errorText = ""
                                errorKind = ""
                            }
                        }
                    }
                }
            }

            // This phone has no NFC at all.
            Panel {
                visible: noNfc
                width: parent.width
                implicitHeight: noNfcCol.implicitHeight + 28
                radius: 14
                Column {
                    id: noNfcCol
                    x: 14
                    y: 14
                    width: parent.width - 28
                    spacing: 12
                    Row {
                        width: parent.width
                        spacing: 12
                        Icon {
                            name: "nfc-off"
                            color: Theme.soft
                            size: 24
                        }
                        Column {
                            width: parent.width - 36
                            spacing: 3
                            SgText {
                                width: parent.width
                                text: "This phone has no NFC"
                                font.weight: Font.DemiBold
                            }
                            SgText {
                                width: parent.width
                                text: "It can’t read your YubiKey, so unlock this Signet with your recovery secret " +
                                      "instead. Or plug the YubiKey and the Signet into a USB hub."
                                color: Theme.btnText
                                font.pixelSize: 14
                                lineHeight: 20
                                lineHeightMode: Text.FixedHeight
                            }
                        }
                    }
                    SgButton {
                        kind: "outline"
                        implicitHeight: 44
                        radius: 12
                        fontSize: 14
                        text: "Use recovery secret"
                        onClicked: {
                            useRecovery = true
                            errorText = ""
                            errorKind = ""
                        }
                    }
                }
            }

            // NFC is on: a reminder that the YubiKey comes next.
            Panel {
                visible: needsKey && !nfcOff && !noNfc
                width: parent.width
                implicitHeight: Math.max(keyRow.implicitHeight, 44) + 24
                radius: 14
                RowLayout {
                    id: keyRow
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: 14
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 12
                    Icon {
                        name: "yubikey"
                        color: Theme.soft
                        size: 22
                    }
                    SgText {
                        Layout.fillWidth: true
                        text: "This Signet also needs your YubiKey" + slotText + "."
                        color: Theme.btnText
                        font.pixelSize: 14
                        lineHeight: 20
                        lineHeightMode: Text.FixedHeight
                    }
                    SgButton {
                        kind: "text"
                        implicitHeight: 44
                        fontSize: 14
                        enabled: !busy
                        text: "I don’t have it"
                        onClicked: {
                            useRecovery = true
                            errorText = ""
                            errorKind = ""
                        }
                    }
                }
            }

            footer: Column {
                width: parent.width
                spacing: 14

                SgText {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: "Signet Vibe locks itself when this phone locks or the Signet is unplugged."
                    color: Theme.faint
                    font.pixelSize: 13
                    lineHeight: 19
                    lineHeightMode: Text.FixedHeight
                }
            }
        }
    }

    NfcPrompt {
        id: nfcPrompt
        detail: "Hold it flat against the back, near the top, until the phone buzzes. Keep the Signet plugged in."
        onCancel: {
            open = false
            cancelTouchSignal()
        }
    }

    PressPrompt {
        id: pressPrompt
        onCancel: cancelButtonSignal()
    }
}
