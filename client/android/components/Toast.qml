import QtQuick 2.12
import QtQuick.Controls.Basic
import "."

// A note at the bottom of the screen: "Password copied", "Nothing was
// copied". Shows itself with show(); hides after a while unless it has an
// action, or when closed.
Rectangle {
    id: toast
    property string title
    property string detail
    property bool warn: false
    property string actionText: ""
    property bool shown: false
    // Seconds before it hides itself, 0 to stay.
    property int hideAfter: 5

    signal action()

    function show(t, d, isWarning, act, seconds) {
        title = t
        detail = d || ""
        warn = !!isWarning
        actionText = act || ""
        hideAfter = seconds === undefined ? 5 : seconds
        shown = true
        hideTimer.restart()
    }
    function hide() {
        shown = false
        hideTimer.stop()
    }

    anchors.left: parent.left
    anchors.right: parent.right
    anchors.margins: 12
    anchors.bottom: parent.bottom
    anchors.bottomMargin: shown ? 16 : -height
    Behavior on anchors.bottomMargin { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
    opacity: shown ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: 180 } }
    visible: opacity > 0
    z: 5
    height: Math.max(60, row.implicitHeight + 24)
    radius: 18
    color: Theme.card
    border.width: 1
    border.color: Theme.cardBorder

    Accessible.role: Accessible.AlertMessage
    Accessible.name: title + ". " + detail

    Timer {
        id: hideTimer
        interval: Math.max(1, toast.hideAfter) * 1000
        running: false
        onTriggered: if (toast.hideAfter > 0) toast.shown = false
    }

    Row {
        id: row
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 14
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        spacing: 12

        Rectangle {
            width: 36
            height: 36
            radius: 18
            anchors.verticalCenter: parent.verticalCenter
            color: Theme.tint(toast.warn ? Theme.warning : Theme.success, 18)
            Icon {
                anchors.centerIn: parent
                name: toast.warn ? "mark" : "check"
                color: toast.warn ? Theme.warning : Theme.success
                size: 18
            }
        }
        Column {
            width: row.width - 36 - 12 - (actionButton.visible ? actionButton.width : closeButton.width) - 12
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2
            Text {
                width: parent.width
                text: toast.title
                color: Theme.text
                font.pixelSize: 15
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
            }
            Text {
                width: parent.width
                visible: text !== ""
                text: toast.detail
                color: Theme.soft
                font.pixelSize: 13
                lineHeight: 18
                lineHeightMode: Text.FixedHeight
                wrapMode: Text.WordWrap
            }
        }
        SgButton {
            id: actionButton
            visible: toast.actionText !== ""
            kind: "text"
            text: toast.actionText
            implicitHeight: 44
            fontSize: 14
            anchors.verticalCenter: parent.verticalCenter
            onClicked: toast.action()
        }
        IconButton {
            id: closeButton
            visible: !actionButton.visible
            width: 44
            height: 44
            radius: 12
            iconName: "close"
            iconSize: 16
            iconColor: Theme.soft
            label: "Dismiss"
            anchors.verticalCenter: parent.verticalCenter
            onClicked: toast.hide()
        }
    }
}
