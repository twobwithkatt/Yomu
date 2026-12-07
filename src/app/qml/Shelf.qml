import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Yomu
import Yomu.Core

// Horizontal row of book covers with a title.
ColumnLayout {
    id: shelf
    property string title
    property alias model: list.model
    signal openBook(string key)
    signal seeAll()
    spacing: 14

    RowLayout {
        Layout.fillWidth: true
        Label {
            text: shelf.title
            color: Theme.text
            font.pointSize: Theme.fontSize * 1.45
            font.weight: Font.Bold
        }
        Item { Layout.fillWidth: true }
        IconButton {
            iconName: "chevron-left"
            tip: qsTr("Scroll left")
            enabled: !list.atXBeginning
            onClicked: list.flick(2200, 0)
        }
        IconButton {
            iconName: "chevron-right"
            tip: qsTr("Scroll right")
            enabled: !list.atXEnd
            onClicked: list.flick(-2200, 0)
        }
    }

    ListView {
        id: list
        Layout.fillWidth: true
        Layout.preferredHeight: 128 * 1.5 + 74
        orientation: ListView.Horizontal
        spacing: 26
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        cacheBuffer: 600
        // Leave room for shadows.
        topMargin: 8
        leftMargin: 4
        rightMargin: 4

        delegate: BookCard {
            coverWidth: 128
            onOpen: shelf.openBook(key)
            onContextMenuRequested: (x, y) => bookMenu.popupFor(this, key, x, y)
        }

        WheelHandler {
            // Map vertical wheel to horizontal scrolling for mice.
            acceptedDevices: PointerDevice.Mouse
            onWheel: (event) => {
                list.contentX = Math.max(list.originX - list.leftMargin,
                                         Math.min(list.contentX - event.angleDelta.y,
                                                  list.originX + list.contentWidth - list.width + list.rightMargin))
            }
        }
    }

    BookMenu { id: bookMenu; onOpenBook: (key) => shelf.openBook(key) }
}
