import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Yomu

// Horizontal row of book covers with a title.
ColumnLayout {
    id: shelf
    property string title
    property alias model: list.model
    spacing: Kirigami.Units.largeSpacing

    RowLayout {
        Layout.fillWidth: true
        Kirigami.Heading {
            Layout.fillWidth: true
            level: 2
            color: Theme.ink
            font.family: Theme.serifFamily
            font.weight: Font.DemiBold
            text: shelf.title
        }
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
        Layout.preferredHeight: Kirigami.Units.gridUnit * 7 * 1.5 + Kirigami.Units.gridUnit * 5
        orientation: ListView.Horizontal
        spacing: Kirigami.Units.gridUnit * 1.5
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        cacheBuffer: 600
        topMargin: Kirigami.Units.largeSpacing
        leftMargin: Kirigami.Units.smallSpacing
        rightMargin: Kirigami.Units.smallSpacing

        delegate: BookCard {
            coverWidth: Kirigami.Units.gridUnit * 7
            onOpen: applicationWindow().openBook(key)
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

    BookMenu { id: bookMenu }
}
