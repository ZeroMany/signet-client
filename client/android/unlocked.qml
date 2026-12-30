import QtQuick 2.12
import QtQuick.Controls.Basic
import QtQuick.Layouts 1.12
import "components"

// The accounts on the unlocked Signet: search, folders, and each
// account's username and password buttons. Tapping an account opens its
// details. Settings opens over the list.
Item {
    id: unlockedItem
    objectName: "unlockedItem"

    signal lockSignal()
    signal copyUsernameSignal(int uid)
    signal copyPasswordSignal(int uid)
    signal cancelButtonSignal()
    signal clearClipboardSignal()

    readonly property bool hasModels: typeof entryModel !== "undefined" && entryModel !== null
    property bool settingsOpen: false
    // The account whose password waits for the Signet's button.
    property int pendingUid: -1
    property string pendingTitle: ""
    // The account whose username or password was just copied, for the
    // check mark on its button.
    property int doneUid: -1
    property string doneKind: ""
    property int buttonSeconds: 10
    // Seconds until a copied password is cleared from the clipboard.
    property int clipLeft: 0
    property int detailUid: -1
    property var detail: ({})

    focus: true

    // ---- Called from signetdevicemanager.cpp (two arguments each) ----

    function showNote(text, warn)
    {
        toast.show(text, "", !!warn, "", 8)
    }

    function usernameCopied(uid, title)
    {
        markDone(uid, "user")
        toast.show(title + " username copied", "No button press needed. It clears from the clipboard in 30 s.",
                   false, "", 5)
    }

    function showButtonPrompt(uid, title)
    {
        pendingUid = uid
        pendingTitle = title
        buttonSeconds = 10
        toast.hide()
        detailSheet.open = false
        pressPrompt.start("to copy the " + title + " password")
    }

    function setButtonSeconds(seconds, unused)
    {
        buttonSeconds = seconds
        pressPrompt.seconds = seconds
    }

    function hideButtonPrompt(a, b)
    {
        pressPrompt.open = false
        pendingUid = -1
    }

    function passwordCopied(uid, seconds)
    {
        hideButtonPrompt()
        markDone(uid, "pw")
        clipLeft = seconds
        clipTimer.restart()
        toast.show("Password copied", clipText(), false, "Clear now", 0)
    }

    function notPressed(uid, title)
    {
        hideButtonPrompt()
        toast.show("Nothing was copied",
                   "The Signet’s button wasn’t pressed. Tap the button icon to try again.", true, "", 6)
    }

    // ---- Here ----

    function clipText()
    {
        return "Paste it now. It clears from the clipboard in " + clipLeft + " s."
    }

    function markDone(uid, kind)
    {
        doneUid = uid
        doneKind = kind
        doneTimer.restart()
    }

    function openDetail(uid)
    {
        detail = hasModels ? entryModel.get(uid) : ({})
        if (detail.uid === undefined)
            return
        detailUid = uid
        toast.hide()
        detailSheet.open = true
    }

    function copyPassword(uid)
    {
        if (pendingUid !== -1)
            return
        copyPasswordSignal(uid)
    }

    function copyUsername(uid)
    {
        detailSheet.open = false
        copyUsernameSignal(uid)
    }

    Timer {
        id: doneTimer
        interval: 2600
        onTriggered: {
            doneUid = -1
            doneKind = ""
        }
    }

    Timer {
        id: clipTimer
        interval: 1000
        repeat: true
        onTriggered: {
            clipLeft = clipLeft - 1
            if (clipLeft <= 0) {
                stop()
                if (toast.actionText !== "")
                    toast.hide()
            } else if (toast.actionText !== "") {
                toast.detail = clipText()
            }
        }
    }

    Keys.onBackPressed: (event) => {
        event.accepted = true
        if (pressPrompt.open)
            pressPrompt.cancel()
        else if (detailSheet.open)
            detailSheet.open = false
        else if (settingsOpen)
            settingsOpen = false
        else if (search.text !== "")
            search.text = ""
        else
            event.accepted = false
    }

    // ---- The accounts ----

    Item {
        id: accountsPage
        anchors.fill: parent
        visible: !settingsOpen

        // Signet, Unlocked, Settings, Lock
        RowLayout {
            id: topBar
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 20
            anchors.rightMargin: 8
            height: 64
            spacing: 10
            Brand {
                size: 28
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                SgText {
                    Layout.fillWidth: true
                    text: typeof phoneUi !== "undefined" && phoneUi && phoneUi.deviceName ? phoneUi.deviceName : "Signet"
                    font.pixelSize: 17
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                    wrapMode: Text.NoWrap
                }
                Row {
                    spacing: 6
                    Rectangle {
                        width: 7
                        height: 7
                        radius: 3.5
                        color: Theme.success
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    SgText {
                        text: "Unlocked"
                        color: Theme.success
                        font.pixelSize: 12
                    }
                }
            }
            IconButton {
                iconName: "sliders"
                iconColor: Theme.btnText
                label: "Settings"
                onClicked: {
                    toast.hide()
                    settingsOpen = true
                }
            }
            SgButton {
                kind: "outline"
                implicitHeight: 40
                radius: 12
                leftPadding: 12
                rightPadding: 14
                fontSize: 14
                iconName: "lock"
                iconSize: 17
                text: "Lock"
                onClicked: lockSignal()
            }
        }

        // Search
        Rectangle {
            id: searchBox
            anchors.top: topBar.bottom
            anchors.topMargin: 2
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            height: 50
            radius: 14
            color: Theme.field
            border.width: search.activeFocus ? 2 : 1
            border.color: search.activeFocus ? Theme.tint(Theme.accent, 70) : Theme.fieldBorder

            Icon {
                id: searchIcon
                anchors.left: parent.left
                anchors.leftMargin: 14
                anchors.verticalCenter: parent.verticalCenter
                name: "search"
                color: Theme.soft
                size: 19
            }
            TextField {
                id: search
                objectName: "searchField"
                anchors.left: searchIcon.right
                anchors.right: clearSearch.visible ? clearSearch.left : parent.right
                anchors.leftMargin: 2
                anchors.rightMargin: clearSearch.visible ? 0 : 8
                anchors.verticalCenter: parent.verticalCenter
                height: parent.height - 4
                leftPadding: 8
                rightPadding: 4
                color: Theme.text
                selectionColor: Theme.tint(Theme.accent, 45)
                selectedTextColor: Theme.text
                placeholderText: "Search " + (hasModels ? entryModel.total : 0) +
                                 ((hasModels && entryModel.total === 1) ? " account" : " accounts")
                placeholderTextColor: Theme.soft
                font.pixelSize: 16
                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                background: Item {}
                Accessible.name: "Search accounts"
                onTextChanged: if (hasModels) entryModel.query = text
            }
            IconButton {
                id: clearSearch
                visible: search.text !== ""
                anchors.right: parent.right
                anchors.rightMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                width: 40
                height: 40
                radius: 10
                iconName: "close"
                iconSize: 16
                iconColor: Theme.soft
                label: "Clear search"
                onClicked: search.text = ""
            }
        }

        // Folders: a row of chips that slides sideways. A fade and an
        // arrow at the edge show there are more.
        Item {
            id: chipsRow
            anchors.top: searchBox.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            visible: hasModels && folderModel.count > 1
            height: visible ? 56 : 0

            ListView {
                id: chips
                objectName: "folderChips"
                anchors.fill: parent
                anchors.topMargin: 12
                anchors.bottomMargin: 6
                orientation: ListView.Horizontal
                spacing: 8
                leftMargin: 16
                rightMargin: 16
                boundsBehavior: Flickable.StopAtBounds
                clip: true
                model: hasModels ? folderModel : null
                Behavior on contentX {
                    enabled: chips.animateScroll
                    NumberAnimation { duration: 250; easing.type: Easing.OutCubic }
                }
                property bool animateScroll: false

                delegate: AbstractButton {
                    id: chip
                    readonly property bool on: hasModels && entryModel.folder === model.name
                    height: 38
                    width: chipText.implicitWidth + chipCount.implicitWidth + 7 + 28
                    focusPolicy: Qt.StrongFocus
                    Accessible.role: Accessible.Button
                    Accessible.name: model.label + ", " + model.count + (on ? ", shown" : "")
                    Accessible.onPressAction: clicked()
                    onClicked: {
                        if (hasModels)
                            entryModel.folder = model.name
                        chips.positionViewAtIndex(index, ListView.Contain)
                    }
                    background: Rectangle {
                        radius: 19
                        color: chip.on ? Theme.tint(Theme.accent, 16) : (chip.down ? Theme.tint(Theme.text, 8) : "transparent")
                        border.width: chip.visualFocus ? 2 : 1
                        border.color: chip.visualFocus ? Theme.text : chip.on ? Theme.tint(Theme.accent, 45) : Theme.btnBorder
                    }
                    contentItem: Item {
                        Row {
                            anchors.centerIn: parent
                            spacing: 7
                            SgText {
                                id: chipText
                                text: model.label
                                color: chip.on ? Theme.accent : Theme.btnText
                                font.pixelSize: 14
                                font.weight: Font.DemiBold
                                wrapMode: Text.NoWrap
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            SgText {
                                id: chipCount
                                text: model.count
                                color: chip.on ? Theme.accent : Theme.btnText
                                opacity: 0.8
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                                wrapMode: Text.NoWrap
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                    }
                }
            }

            // Fades at the edges where more chips are hidden.
            Rectangle {
                visible: !chips.atXBeginning
                anchors.left: parent.left
                y: chips.y
                width: 36
                height: chips.height
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Theme.window }
                    GradientStop { position: 1; color: Theme.tint(Theme.window, 0) }
                }
            }
            Rectangle {
                visible: !chips.atXEnd
                anchors.right: parent.right
                y: chips.y
                width: 110
                height: chips.height
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Theme.tint(Theme.window, 0) }
                    GradientStop { position: 0.6; color: Theme.window }
                    GradientStop { position: 1; color: Theme.window }
                }
            }
            AbstractButton {
                id: moreChips
                visible: !chips.atXEnd
                anchors.right: parent.right
                anchors.rightMargin: 6
                y: chips.y
                width: 38
                height: 38
                focusPolicy: Qt.StrongFocus
                Accessible.role: Accessible.Button
                Accessible.name: "Show more folders"
                Accessible.onPressAction: clicked()
                onClicked: {
                    chips.animateScroll = true
                    var end = chips.contentWidth - chips.width + chips.rightMargin
                    chips.contentX = Math.min(end, chips.contentX + 200)
                    chips.animateScroll = false
                }
                background: Rectangle {
                    radius: 19
                    color: Theme.card
                    border.width: moreChips.visualFocus ? 2 : 1
                    border.color: moreChips.visualFocus ? Theme.text : Theme.cardBorder
                }
                contentItem: Item {
                    Icon {
                        anchors.centerIn: parent
                        name: "chevron-right"
                        color: Theme.text
                        size: 18
                    }
                }
            }
        }

        // The accounts, A to Z.
        ListView {
            id: list
            objectName: "entryList"
            anchors.top: chipsRow.bottom
            anchors.topMargin: chipsRow.visible ? 0 : 12
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: 8
            anchors.rightMargin: 8
            clip: true
            spacing: 2
            topMargin: 4
            // Room for the note at the bottom.
            bottomMargin: 110
            boundsBehavior: Flickable.StopAtBounds
            model: hasModels ? entryModel : null
            ScrollIndicator.vertical: ScrollIndicator {}

            header: SgText {
                width: list.width
                topPadding: 8
                bottomPadding: 6
                leftPadding: 12
                visible: hasModels && entryModel.count > 0
                height: visible ? implicitHeight : 0
                text: {
                    if (!hasModels)
                        return ""
                    var upper
                    if (entryModel.query.trim() !== "")
                        upper = entryModel.count + (entryModel.count === 1 ? " match" : " matches")
                    else if (entryModel.folder === "")
                        upper = "A to Z"
                    else
                        upper = entryModel.folder + ", A to Z"
                    return upper.toUpperCase()
                }
                color: Theme.faint
                font.pixelSize: 12
                font.weight: Font.DemiBold
                font.letterSpacing: 0.7
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
            }

            delegate: Rectangle {
                id: row
                readonly property bool pending: unlockedItem.pendingUid === model.uid
                readonly property bool pwDone: unlockedItem.doneUid === model.uid && unlockedItem.doneKind === "pw"
                readonly property bool userDone: unlockedItem.doneUid === model.uid && unlockedItem.doneKind === "user"
                width: list.width
                height: 64
                radius: 16
                color: pending || pwDone || userDone ? Theme.rowSel : "transparent"

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 8
                    spacing: 8

                    AbstractButton {
                        id: openButton
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        focusPolicy: Qt.StrongFocus
                        Accessible.role: Accessible.Button
                        Accessible.name: model.title + (model.user ? ", " + model.user : "") + ". Open details"
                        Accessible.onPressAction: clicked()
                        onClicked: unlockedItem.openDetail(model.uid)
                        background: Rectangle {
                            radius: 12
                            color: openButton.down ? Theme.tint(Theme.text, 6) : "transparent"
                            border.width: openButton.visualFocus ? 2 : 0
                            border.color: Theme.accent
                        }
                        contentItem: RowLayout {
                            spacing: 12
                            Rectangle {
                                width: 42
                                height: 42
                                radius: 12
                                color: model.tileColor
                                SgText {
                                    anchors.centerIn: parent
                                    text: model.letter
                                    color: Theme.tileText
                                    font.pixelSize: 17
                                    font.weight: Font.Bold
                                }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                SgText {
                                    Layout.fillWidth: true
                                    text: model.title
                                    font.pixelSize: 16
                                    font.weight: Font.DemiBold
                                    wrapMode: Text.NoWrap
                                    elide: Text.ElideRight
                                }
                                SgText {
                                    Layout.fillWidth: true
                                    visible: text !== ""
                                    text: model.sub
                                    color: Theme.soft
                                    font.pixelSize: 13
                                    wrapMode: Text.NoWrap
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }
                    RoundAction {
                        iconName: "user"
                        phase: row.userDone ? "done" : ""
                        label: "Copy the " + model.title + " username"
                        enabled: model.user !== ""
                        opacity: enabled ? 1 : 0.4
                        onClicked: unlockedItem.copyUsername(model.uid)
                    }
                    RoundAction {
                        iconName: "tap"
                        iconSize: 23
                        accented: true
                        phase: row.pending ? "waiting" : row.pwDone ? "done" : ""
                        seconds: unlockedItem.buttonSeconds
                        label: "Copy the " + model.title + " password (press the Signet’s button)"
                        onClicked: unlockedItem.copyPassword(model.uid)
                    }
                }
            }

            footer: Item {
                width: list.width
                visible: hasModels && entryModel.count === 0
                height: visible ? empty.implicitHeight + 96 : 0
                Column {
                    id: empty
                    y: 48
                    x: 24
                    width: parent.width - 48
                    spacing: 10
                    Icon {
                        anchors.horizontalCenter: parent.horizontalCenter
                        name: "search"
                        color: Theme.soft
                        size: 30
                    }
                    SgText {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: !hasModels ? "" : entryModel.total === 0 ? "No accounts on this Signet yet" :
                              entryModel.query.trim() !== "" ? "Nothing matches “" + entryModel.query.trim() + "”" :
                              "No accounts in this folder"
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                    }
                    SgText {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: hasModels && entryModel.total === 0 ? "Add accounts with Signet Vibe on a computer." :
                              "Search looks in names, usernames, websites and folders. New accounts are added with Signet Vibe on a computer."
                        color: Theme.soft
                        font.pixelSize: 14
                        lineHeight: 20
                        lineHeightMode: Text.FixedHeight
                    }
                }
            }
        }
    }

    // ---- Settings ----

    Loader {
        anchors.fill: parent
        active: settingsOpen
        visible: settingsOpen
        sourceComponent: SettingsPage {
            onBack: settingsOpen = false
        }
    }

    // ---- Over the list ----

    Toast {
        id: toast
        onAction: {
            clipTimer.stop()
            clipLeft = 0
            doneUid = -1
            hide()
            clearClipboardSignal()
        }
    }

    Sheet {
        id: detailSheet
        objectName: "detailSheet"
        dismissable: true
        label: detail.title || ""
        onDismissed: open = false

        RowLayout {
            width: parent.width
            spacing: 14
            Rectangle {
                width: 52
                height: 52
                radius: 15
                color: detail.tileColor || Theme.tag
                SgText {
                    anchors.centerIn: parent
                    text: detail.letter || ""
                    color: Theme.tileText
                    font.pixelSize: 21
                    font.weight: Font.Bold
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                SgText {
                    Layout.fillWidth: true
                    text: detail.title || ""
                    font.pixelSize: 21
                    font.weight: Font.Bold
                    lineHeight: 26
                    lineHeightMode: Text.FixedHeight
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
                Rectangle {
                    visible: !!detail.folder
                    implicitWidth: folderTag.implicitWidth + 16
                    implicitHeight: 22
                    radius: 7
                    color: Theme.tag
                    SgText {
                        id: folderTag
                        anchors.centerIn: parent
                        text: detail.folder || ""
                        color: Theme.soft
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        wrapMode: Text.NoWrap
                    }
                }
            }
        }

        Rectangle {
            width: parent.width
            height: fields.implicitHeight
            radius: 16
            color: Theme.inset
            Column {
                id: fields
                width: parent.width
                Repeater {
                    model: [
                        { label: "Username", value: detail.user || "", note: false },
                        { label: "Website", value: detail.site || "", note: false },
                        { label: "Password", value: "Stays on the Signet. Copying it needs a press of the Signet’s button.", note: true }
                    ]
                    Item {
                        width: fields.width
                        visible: modelData.note || modelData.value !== ""
                        height: visible ? fieldText.implicitHeight + 24 : 0
                        Rectangle {
                            visible: index > 0
                            width: parent.width
                            height: 1
                            color: Theme.line
                        }
                        Column {
                            id: fieldText
                            x: 14
                            y: 12
                            width: parent.width - 28
                            spacing: 2
                            SgText {
                                width: parent.width
                                text: modelData.label
                                color: Theme.faint
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                            }
                            SgText {
                                width: parent.width
                                text: modelData.value
                                color: modelData.note ? Theme.soft : Theme.text
                                font.pixelSize: modelData.note ? 14 : 16
                                wrapMode: modelData.note ? Text.WordWrap : Text.WrapAnywhere
                            }
                        }
                    }
                }
            }
        }

        RowLayout {
            width: parent.width
            spacing: 10
            SgButton {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                kind: "outline"
                text: "Copy username"
                enabled: !!detail.user
                onClicked: unlockedItem.copyUsername(detailUid)
            }
            SgButton {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                kind: "primary"
                text: "Copy password"
                onClicked: unlockedItem.copyPassword(detailUid)
            }
        }
    }

    PressPrompt {
        id: pressPrompt
        onCancel: cancelButtonSignal()
    }
}
