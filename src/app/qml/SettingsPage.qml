import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Yomu
import Yomu.Core

Item {
    id: page

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.implicitHeight + 80
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: column
            width: Math.min(720, flick.width - 2 * Theme.pageMargin)
            x: (flick.width - width) / 2
            y: 28
            spacing: 26

            Label {
                text: qsTr("Settings")
                color: Theme.text
                font.pointSize: Theme.fontSize * 2.4
                font.weight: Font.Bold
            }

            // ---------------- General ----------------
            SettingsGroup {
                Layout.fillWidth: true
                title: qsTr("General")

                SettingsRow {
                    iconName: "globe"
                    iconBackground: "#0A84FF"
                    title: qsTr("Language")
                    subtitle: qsTr("Interface language of Yomu")
                    ComboBox {
                        id: languageBox
                        Layout.preferredWidth: 190
                        textRole: "label"
                        valueRole: "value"
                        model: [
                            { value: "system", label: qsTr("System default") },
                            { value: "en", label: "English" },
                            { value: "vi", label: "Tiếng Việt" }
                        ]
                        currentIndex: Math.max(0, indexOfValue(App.settings.language))
                        onActivated: App.settings.language = currentValue
                    }
                }
                SettingsRow {
                    iconName: Theme.dark ? "moon" : "sun"
                    iconBackground: "#5E5CE6"
                    title: qsTr("Appearance")
                    showSeparator: false
                    SegmentedControl {
                        Layout.preferredWidth: 260
                        value: App.settings.colorScheme
                        model: [
                            { value: "system", label: qsTr("Auto") },
                            { value: "light", label: qsTr("Light") },
                            { value: "dark", label: qsTr("Dark") }
                        ]
                        onActivated: (v) => App.settings.colorScheme = v
                    }
                }
            }

            // ---------------- Google Drive ----------------
            SettingsGroup {
                Layout.fillWidth: true
                title: qsTr("Google Drive")
                footer: qsTr("Yomu reads EPUB files from one Drive folder (yours or shared with you) and keeps reading progress, bookmarks and highlights in a private app folder in your Drive.")

                SettingsRow {
                    iconName: App.auth.signedIn ? "user" : "drive"
                    iconBackground: App.auth.signedIn ? Theme.coverColor(App.auth.accountEmail) : "#34A853"
                    title: App.auth.signedIn ? (App.auth.accountName || qsTr("Signed in")) : qsTr("Google account")
                    subtitle: {
                        if (App.auth.waitingForBrowser)
                            return qsTr("Finish signing in in your web browser…")
                        if (App.auth.signedIn)
                            return App.auth.accountEmail
                        if (!App.settings.hasGoogleClient)
                            return qsTr("Add a Google OAuth client ID below first.")
                        return qsTr("Not connected")
                    }
                    PillButton {
                        visible: !App.auth.signedIn && !App.auth.waitingForBrowser
                        enabled: App.settings.hasGoogleClient && !App.auth.busy
                        busy: App.auth.busy && !App.auth.waitingForBrowser
                        text: qsTr("Sign In")
                        onClicked: App.auth.signIn()
                    }
                    PillButton {
                        visible: App.auth.waitingForBrowser
                        kind: "plain"
                        text: qsTr("Cancel")
                        onClicked: App.auth.cancelSignIn()
                    }
                    PillButton {
                        visible: App.auth.signedIn
                        kind: "plain"
                        text: qsTr("Sign Out")
                        iconName: "logout"
                        onClicked: App.auth.signOut()
                    }
                }

                SettingsRow {
                    iconName: "folder-shared"
                    iconBackground: "#FF9F0A"
                    title: qsTr("Library folder")
                    subtitle: App.settings.driveFolderName.length > 0 ? App.settings.driveFolderName : qsTr("No folder selected")
                    enabled: App.auth.signedIn
                    opacity: enabled ? 1 : 0.5
                    PillButton {
                        kind: "tinted"
                        text: App.settings.driveFolderId.length > 0 ? qsTr("Change…") : qsTr("Choose…")
                        onClicked: folderPicker.open()
                    }
                }

                SettingsRow {
                    iconName: "sync"
                    iconBackground: "#30B0C7"
                    title: qsTr("Sync reading progress")
                    subtitle: App.sync.syncing ? qsTr("Syncing…")
                              : (App.sync.lastError.length > 0 ? App.sync.lastError
                                 : qsTr("Last synced %1").arg(App.formatRelativeTime(App.sync.lastSyncedAt)))
                    enabled: App.auth.signedIn
                    opacity: enabled ? 1 : 0.5
                    PillButton {
                        kind: "plain"
                        text: qsTr("Sync Now")
                        busy: App.sync.syncing
                        enabled: !App.sync.syncing
                        onClicked: {
                            App.sync.syncNow()
                            App.library.refreshDrive()
                        }
                    }
                    Switch {
                        checked: App.settings.autoSync
                        onToggled: App.settings.autoSync = checked
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Sync automatically")
                    }
                }

                SettingsRow {
                    iconName: "download"
                    iconBackground: "#64D2FF"
                    title: qsTr("Download new books automatically")
                    subtitle: qsTr("Keep every book in the folder available offline")
                    showSeparator: false
                    Switch {
                        checked: App.settings.autoDownload
                        onToggled: App.settings.autoDownload = checked
                    }
                }
            }

            // ---------------- Google API client ----------------
            SettingsGroup {
                Layout.fillWidth: true
                title: qsTr("Google API Client")
                footer: qsTr("Create an OAuth client of type “Desktop app” in Google Cloud Console, enable the Google Drive API, then paste the client ID and secret here. See the README for step-by-step instructions.")

                SettingsRow {
                    title: qsTr("Client ID")
                    TextField {
                        Layout.preferredWidth: 340
                        text: App.settings.googleClientId
                        placeholderText: "xxxx.apps.googleusercontent.com"
                        selectByMouse: true
                        onEditingFinished: App.settings.googleClientId = text
                    }
                }
                SettingsRow {
                    title: qsTr("Client secret")
                    showSeparator: false
                    TextField {
                        Layout.preferredWidth: 340
                        text: App.settings.googleClientSecret
                        echoMode: TextInput.Password
                        selectByMouse: true
                        onEditingFinished: App.settings.googleClientSecret = text
                    }
                }
            }

            // ---------------- Reading ----------------
            SettingsGroup {
                Layout.fillWidth: true
                title: qsTr("Reading")

                SettingsRow {
                    iconName: "palette"
                    iconBackground: "#BF5AF2"
                    title: qsTr("Page turn animation")
                    Switch {
                        checked: App.settings.pageAnimation
                        onToggled: App.settings.pageAnimation = checked
                    }
                }
                SettingsRow {
                    iconName: "text-format"
                    iconBackground: "#8E8E93"
                    title: qsTr("Reset text settings")
                    subtitle: qsTr("Font, size, spacing, margins and theme")
                    showSeparator: false
                    PillButton {
                        kind: "plain"
                        text: qsTr("Reset")
                        onClicked: App.settings.resetReaderStyle()
                    }
                }
            }

            // ---------------- Storage ----------------
            SettingsGroup {
                Layout.fillWidth: true
                title: qsTr("Storage")

                SettingsRow {
                    id: storageRow
                    iconName: "folder"
                    iconBackground: "#8E8E93"
                    title: qsTr("Downloaded books")
                    subtitle: App.formatSize(usedBytes)
                    property real usedBytes: 0
                    Component.onCompleted: usedBytes = App.library.storageUsed()
                    Connections {
                        target: App.library
                        function onLibraryChanged() { storageRow.usedBytes = App.library.storageUsed() }
                        function onBookDownloaded() { storageRow.usedBytes = App.library.storageUsed() }
                    }
                    PillButton {
                        kind: "danger"
                        text: qsTr("Remove Downloads")
                        onClicked: {
                            App.clearDownloads()
                            storageRow.usedBytes = App.library.storageUsed()
                        }
                    }
                }
                SettingsRow {
                    iconName: "user"
                    iconBackground: "#8E8E93"
                    title: qsTr("Device name")
                    subtitle: qsTr("Shown with synced reading positions")
                    showSeparator: false
                    TextField {
                        Layout.preferredWidth: 220
                        text: App.settings.deviceName
                        selectByMouse: true
                        onEditingFinished: App.settings.deviceName = text
                    }
                }
            }

            // ---------------- About ----------------
            ColumnLayout {
                Layout.fillWidth: true
                Layout.topMargin: 10
                spacing: 4
                Image {
                    Layout.alignment: Qt.AlignHCenter
                    source: "qrc:/icons/app.svg"
                    sourceSize: Qt.size(56, 56)
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: "Yomu " + App.version
                    color: Theme.text
                    font.weight: Font.DemiBold
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("A calm place to read.")
                    color: Theme.secondaryText
                }
            }
        }
    }

    FolderPicker { id: folderPicker }
}
