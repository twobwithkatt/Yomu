import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

// Row of exclusive native buttons. model: [{ label, value }]; the owner updates `value`.
RowLayout {
    id: root
    property var model: []
    property var value
    signal activated(var value)
    spacing: 0

    QQC2.ButtonGroup { id: group }

    Repeater {
        model: root.model
        delegate: QQC2.Button {
            required property var modelData
            Layout.fillWidth: true
            text: modelData.label
            checkable: true
            checked: modelData.value === root.value
            QQC2.ButtonGroup.group: group
            onClicked: root.activated(modelData.value)
        }
    }
}
