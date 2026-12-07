import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Effects
import org.kde.kirigami as Kirigami
import Yomu

// Book cover with rounded corners and a soft shadow. Without an image a
// typographic cover is generated from the title.
Item {
    id: root
    property url source
    property string title
    property string author
    property real radius: Kirigami.Units.cornerRadius
    property bool elevated: true
    property real elevation: 1.0          // shadow strength (hover lifts the book)
    readonly property bool hasImage: img.status === Image.Ready
    // Shader effects need a GPU scene graph; the software renderer gets a plain cover.
    readonly property bool effects: GraphicsInfo.api !== GraphicsInfo.Software

    implicitWidth: Kirigami.Units.gridUnit * 8
    implicitHeight: implicitWidth * 1.5

    Rectangle { // fallback shadow without shader effects
        visible: root.elevated && !root.effects
        anchors.fill: face
        anchors.topMargin: 3
        anchors.bottomMargin: -4
        radius: root.radius + 2
        color: Qt.rgba(0, 0, 0, Theme.dark ? 0.45 : 0.14)
    }

    Item {
        id: face
        anchors.fill: parent
        visible: !root.effects
        layer.enabled: root.effects

        // Generated cover
        Rectangle {
            anchors.fill: parent
            radius: root.radius
            visible: !root.hasImage
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.lighter(Theme.coverColor(root.title), 1.25) }
                GradientStop { position: 1; color: Theme.coverColor(root.title) }
            }
            Rectangle { // spine shading
                width: parent.width * 0.06
                height: parent.height
                color: Qt.rgba(0, 0, 0, 0.12)
            }
            Column {
                anchors.fill: parent
                anchors.margins: parent.width * 0.11
                anchors.topMargin: parent.height * 0.14
                spacing: parent.height * 0.04
                QQC2.Label {
                    width: parent.width
                    text: root.title
                    color: "white"
                    font.family: Theme.serifFamily
                    font.pixelSize: Math.max(10, root.width * 0.11)
                    font.weight: Font.DemiBold
                    wrapMode: Text.Wrap
                    maximumLineCount: 5
                    elide: Text.ElideRight
                    lineHeight: 1.05
                }
                Rectangle { width: parent.width * 0.3; height: 1.5; color: Qt.rgba(1, 1, 1, 0.6) }
                QQC2.Label {
                    width: parent.width
                    text: root.author
                    color: Qt.rgba(1, 1, 1, 0.85)
                    font.pixelSize: Math.max(8, root.width * 0.072)
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
            }
        }

        Image {
            id: img
            anchors.fill: parent
            source: root.source
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            cache: true
            smooth: true
            mipmap: true
            sourceSize.width: Math.ceil(root.width * 2)
            opacity: status === Image.Ready ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Kirigami.Units.longDuration } }
        }

        // Subtle page-edge highlight like a physical book.
        Rectangle {
            x: parent.width * 0.025
            width: 1
            height: parent.height
            color: Qt.rgba(1, 1, 1, 0.18)
        }
        Rectangle {
            anchors.fill: parent
            color: "transparent"
            radius: root.radius
            border.width: 1
            border.color: Qt.rgba(0, 0, 0, Theme.dark ? 0.35 : 0.08)
        }
    }

    // Rounded corners + soft shadow in one pass.
    MultiEffect {
        visible: root.effects
        source: face
        anchors.fill: face
        maskEnabled: true
        maskSource: mask
        maskThresholdMin: 0.5
        maskSpreadAtMin: 1.0
        shadowEnabled: root.elevated
        shadowColor: Theme.shadow
        shadowBlur: 0.35 + 0.45 * root.elevation
        shadowVerticalOffset: 2 + 5 * root.elevation
        shadowHorizontalOffset: 0
        autoPaddingEnabled: true
    }

    Item {
        id: mask
        width: face.width
        height: face.height
        layer.enabled: true
        visible: false
        Rectangle {
            anchors.fill: parent
            radius: root.radius
            color: "black"
        }
    }
}
