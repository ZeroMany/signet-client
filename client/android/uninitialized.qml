import QtQuick 2.9
import QtQuick.Window 2.2
import QtQuick.Controls 2.2
import "components" as Components

Column {
    padding: 10
    spacing: 10
    Components.Banner {
        id: banner
    }
    Label {
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width * 0.8
        wrapMode: Text.WordWrap
        padding: 10
        text: "This Signet hasn't been set up yet. Set it up with the Signet app on a computer, then plug it in here again."
    }
}
