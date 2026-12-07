import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.delegates as Delegates
import Yomu
import Yomu.Core

// Choose the Google Drive folder holding the library.
Kirigami.Dialog {
    id: dialog
    parent: QQC2.Overlay.overlay
    title: qsTr("Choose Library Folder")
    preferredWidth: Kirigami.Units.gridUnit * 28
    preferredHeight: Kirigami.Units.gridUnit * 32
    padding: 0
    standardButtons: Kirigami.Dialog.Close

    customFooterActions: [
        Kirigami.Action {
            text: qsTr("Disconnect Folder")
            icon.name: "window-close"
            icon.color: Kirigami.Theme.textColor
            visible: App.settings.driveFolderId.length > 0
            onTriggered: {
                App.disconnectDriveFolder()
                dialog.close()
            }
        }
    ]

    onOpened: {
        filterField.text = ""
        linkField.text = ""
        linkError.text = ""
        App.listDriveFolders("")
        filterField.forceActiveFocus()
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

    ColumnLayout {
        spacing: 0

        Kirigami.SearchField {
            id: filterField
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.largeSpacing
            placeholderText: qsTr("Search folders")
            onTextChanged: searchDelay.restart()
        }

        QQC2.ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            ListView {
                id: list
                clip: true
                model: App.driveFolders
                delegate: Delegates.RoundedItemDelegate {
                    id: folder
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    text: modelData.name
                    icon.name: modelData.shared ? "folder-publicshare" : "folder"
                    icon.color: Kirigami.Theme.textColor
                    highlighted: modelData.id === App.settings.driveFolderId
                    onClicked: {
                        App.chooseDriveFolder(modelData.id, modelData.name)
                        dialog.close()
                    }
                    contentItem: Delegates.SubtitleContentItem {
                        itemDelegate: folder
                        subtitle: folder.modelData.shared && folder.modelData.owner
                                  ? qsTr("Shared by %1").arg(folder.modelData.owner) : ""
                    }
                }

                QQC2.BusyIndicator {
                    anchors.centerIn: parent
                    running: App.driveFoldersLoading
                    visible: running
                }
                Kirigami.PlaceholderMessage {
                    anchors.centerIn: parent
                    width: parent.width - Kirigami.Units.gridUnit * 4
                    visible: !App.driveFoldersLoading && list.count === 0
                    icon.name: "folder"
                    icon.color: Kirigami.Theme.textColor
                    text: qsTr("No folders found")
                }
            }
        }

        Kirigami.Separator { Layout.fillWidth: true }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.largeSpacing
            spacing: Kirigami.Units.smallSpacing
            QQC2.Label {
                text: qsTr("Or paste a folder link shared with you")
                color: Kirigami.Theme.disabledTextColor
            }
            RowLayout {
                Layout.fillWidth: true
                QQC2.TextField {
                    id: linkField
                    Layout.fillWidth: true
                    placeholderText: "https://drive.google.com/drive/folders/…"
                    onAccepted: App.useDriveFolderLink(text)
                }
                QQC2.Button {
                    text: qsTr("Use Link")
                    icon.name: "insert-link"
                    icon.color: Kirigami.Theme.textColor
                    enabled: linkField.text.trim().length > 0
                    onClicked: App.useDriveFolderLink(linkField.text)
                }
            }
            Kirigami.InlineMessage {
                id: linkError
                Layout.fillWidth: true
                type: Kirigami.MessageType.Error
                visible: text.length > 0
            }
        }
    }
}
