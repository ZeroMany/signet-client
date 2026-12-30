import QtQuick 2.12
import QtQuick.Window 2.12
import QtQuick.Controls.Basic
import "components"

Window {
    visible: true
    title: qsTr("Signet Vibe")
    color: Theme.window
    width: 390
    height: 844

    // signetdevicemanager.cpp picks the screen: plug in, connecting,
    // unlock, loading, accounts, not set up.
    Loader {
        id: mainLoader
        objectName: "mainLoader"
        anchors.fill: parent
        focus: true
    }
}
