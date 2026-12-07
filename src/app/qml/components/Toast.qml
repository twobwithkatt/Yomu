import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Yomu
import Yomu.Core

// Transient notification pill at the bottom of the window.
Item {
    id: toast
    anchors.horizontalCenter: parent.horizontalCenter
    anchors.bottom: parent.bottom
    anchors.bottomMargin: shown ? 28 : -height
    width: Math.min(parent.width - 48, row.implicitWidth + 36)
    height: row.implicitHeight + 22
    z: 1000
    property bool shown: false
    property bool error: false
    property string message

    Behavior on anchors.bottomMargin { NumberAnimation { duration: Theme.animationNormal; easing.type: Easing.OutCubic } }
    opacity: shown ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: Theme.animationNormal } }

    function show(text, isError) {
        message = text
        error = !!isError
        shown = true
        hideTimer.restart()
    }

    Timer {
        id: hideTimer
        interval: toast.error ? 6000 : 3500
        onTriggered: toast.shown = false
    }

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: Theme.dark ? "#3A3A3C" : "#1D1D1F"
        border.width: Theme.dark ? 1 : 0
        border.color: Theme.separator
    }

    RowLayout {
        id: row
        anchors.centerIn: parent
        width: Math.min(implicitWidth, toast.width - 36)
        spacing: 10
        Icon {
            name: toast.error ? "info" : "check"
            size: 18
            color: toast.error ? "#FF6961" : "#30D158"
        }
        Label {
            Layout.fillWidth: true
            text: toast.message
            color: "white"
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
        }
    }

    TapHandler { onTapped: toast.shown = false }
}
