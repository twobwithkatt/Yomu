import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Yomu
import Yomu.Core

// Choose the Google Drive folder holding the library.
Dialog {
    id: dialog
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(560, parent.width - 48)
    height: Math.min(620, parent.height - 48)
    modal: true
    padding: 0
    title: qsTr("Choose Library Folder")

    onOpened: {
        filterField.text = ""
        linkField.text = ""
        linkError.text = ""
        App.listDriveFolders("")
        filterField.forceActiveFocus()
    }

    background: Rectangle {
        radius: Theme.radiusLarge
        color: Theme.elevated
        border.width: Theme.dark ? 1 : 0
        border.color: Theme.separator
    }

    header: Label {
        text: dialog.title
        font.pointSize: Theme.fontSize * 1.35
        font.weight: Font.Bold
        color: Theme.text
        padding: 22
        bottomPadding: 6
    }

    Connections {
        target: App
        function onFolderLinkResolved(ok, message) {
            if (ok)
                dialog.close()
            else
                linkError.text = message
        }
    }

    Timer {
        id: searchDelay
        interval: 350
        onTriggered: App.listDriveFolders(filterField.text)
    }

    contentItem: ColumnLayout {
        spacing: 10

        SearchField {
            id: filterField
            Layout.fillWidth: true
            Layout.leftMargin: 22
            Layout.rightMargin: 22
            placeholderText: qsTr("Search folders")
            onTextChanged: searchDelay.restart()
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: App.driveFolders
            ScrollBar.vertical: ScrollBar {}

            delegate: ItemDelegate {
                required property var modelData
                width: list.width
                highlighted: modelData.id === App.settings.driveFolderId
                leftPadding: 22
                rightPadding: 22
                onClicked: {
                    App.chooseDriveFolder(modelData.id, modelData.name)
                    dialog.close()
                }
                contentItem: RowLayout {
                    spacing: 12
                    Icon {
                        name: modelData.shared ? "folder-shared" : "folder"
                        size: 22
                        color: Theme.accent
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Label {
                            Layout.fillWidth: true
                            text: modelData.name
                            color: Theme.text
                            elide: Text.ElideRight
                        }
                        Label {
                            Layout.fillWidth: true
                            visible: text.length > 0
                            text: modelData.shared && modelData.owner ? qsTr("Shared by %1").arg(modelData.owner) : ""
                            color: Theme.secondaryText
                            font.pointSize: Theme.fontSize * 0.85
                            elide: Text.ElideRight
                        }
                    }
                    Icon {
                        visible: modelData.id === App.settings.driveFolderId
                        name: "check"
                        size: 18
                        color: Theme.accent
                    }
                }
            }

            BusyIndicator {
                anchors.centerIn: parent
                running: App.driveFoldersLoading
                visible: running
            }
            Label {
                anchors.centerIn: parent
                visible: !App.driveFoldersLoading && list.count === 0
                text: qsTr("No folders found")
                color: Theme.secondaryText
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.separator }

        Label {
            Layout.leftMargin: 22
            text: qsTr("Or paste a folder link shared with you")
            color: Theme.secondaryText
            font.pointSize: Theme.fontSize * 0.9
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 22
            Layout.rightMargin: 22
            spacing: 8
            TextField {
                id: linkField
                Layout.fillWidth: true
                placeholderText: "https://drive.google.com/drive/folders/…"
                selectByMouse: true
                onAccepted: App.useDriveFolderLink(text)
            }
            PillButton {
                text: qsTr("Use Link")
                iconName: "link"
                enabled: linkField.text.trim().length > 0
                onClicked: App.useDriveFolderLink(linkField.text)
            }
        }
        Label {
            id: linkError
            Layout.leftMargin: 22
            Layout.rightMargin: 22
            Layout.fillWidth: true
            visible: text.length > 0
            color: Theme.danger
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 16
            Layout.topMargin: 4
            PillButton {
                kind: "plain"
                visible: App.settings.driveFolderId.length > 0
                text: qsTr("Disconnect Folder")
                onClicked: {
                    App.disconnectDriveFolder()
                    dialog.close()
                }
            }
            Item { Layout.fillWidth: true }
            PillButton {
                kind: "plain"
                text: qsTr("Close")
                onClicked: dialog.close()
            }
        }
    }
}
