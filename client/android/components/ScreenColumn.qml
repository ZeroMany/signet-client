import QtQuick 2.12
import "."

// A screen's content as one column that scrolls when it doesn't fit (a
// small phone, or the keyboard is open). Items in "footer" sit at the
// bottom of the screen, or below the column when it's taller.
Flickable {
    id: flick
    property int sidePadding: 24
    property int topPadding: 28
    property int bottomPadding: 28
    property alias spacing: column.spacing
    default property alias content: column.data
    property alias footer: footerHolder.data

    anchors.fill: parent
    contentWidth: width
    contentHeight: Math.max(height, topPadding + column.height + (footerHolder.height > 0 ? spacing + footerHolder.height : 0) +
                                    bottomPadding)
    boundsBehavior: Flickable.StopAtBounds
    clip: true

    Column {
        id: column
        x: flick.sidePadding
        y: flick.topPadding
        width: flick.width - 2 * flick.sidePadding
        spacing: 20
    }

    Item {
        id: footerHolder
        x: flick.sidePadding
        width: column.width
        height: childrenRect.height
        y: flick.contentHeight - flick.bottomPadding - height
    }
}
