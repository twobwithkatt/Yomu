import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components
import org.kde.kirigamiaddons.formcard as FormCard
import Yomu
import Yomu.Core

FormCard.FormCardPage {
    id: page
    title: qsTr("Settings")
    background: Rectangle { color: Theme.canvas }

    property real usedBytes: App.library.storageUsed()
    Connections {
        target: App.library
        function onLibraryChanged() { page.usedBytes = App.library.storageUsed() }
        function onBookDownloaded() { page.usedBytes = App.library.storageUsed() }
    }

    // ---------------- General ----------------
    FormCard.FormHeader { title: qsTr("General") }
    FormCard.FormCard {
        FormCard.FormComboBoxDelegate {
            id: languageBox
            text: qsTr("Language")
            description: qsTr("Interface language of Yomu")
            textRole: "label"
            valueRole: "value"
            model: [
                { value: "system", label: qsTr("System default") },
                { value: "en", label: "English" },
                { value: "vi", label: "Tiếng Việt" }
            ]
            Component.onCompleted: currentIndex = indexOfValue(App.settings.language)
            onActivated: App.settings.language = currentValue
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormComboBoxDelegate {
            text: qsTr("Appearance")
            textRole: "label"
            valueRole: "value"
            model: [
                { value: "system", label: qsTr("Follow system") },
                { value: "light", label: qsTr("Light") },
                { value: "dark", label: qsTr("Dark") }
            ]
            Component.onCompleted: currentIndex = indexOfValue(App.settings.colorScheme)
            onActivated: App.settings.colorScheme = currentValue
        }
    }

    // ---------------- Google Drive ----------------
    FormCard.FormHeader { title: qsTr("Google Drive") }
    FormCard.FormCard {
        FormCard.FormTextDelegate {
            text: App.auth.signedIn ? (App.auth.accountName || qsTr("Signed in")) : qsTr("Google account")
            description: {
                if (App.auth.waitingForBrowser)
                    return qsTr("Finish signing in in your web browser…")
                if (App.auth.signedIn)
                    return App.auth.accountEmail
                if (!App.settings.hasGoogleClient)
                    return qsTr("Add a Google OAuth client ID below first.")
                return qsTr("Not connected")
            }
            leading: Components.Avatar {
                implicitWidth: Kirigami.Units.iconSizes.medium
                implicitHeight: Kirigami.Units.iconSizes.medium
                name: App.auth.accountName
                initialsMode: App.auth.signedIn ? Components.Avatar.InitialsMode.UseInitials : Components.Avatar.InitialsMode.UseIcon
                iconSource: "folder-cloud"
            }
            trailing: RowLayout {
                QQC2.BusyIndicator {
                    visible: App.auth.busy
                    running: visible
                    Layout.preferredWidth: Kirigami.Units.iconSizes.smallMedium
                    Layout.preferredHeight: Kirigami.Units.iconSizes.smallMedium
                }
                QQC2.Button {
                    visible: !App.auth.signedIn && !App.auth.waitingForBrowser
                    enabled: App.settings.hasGoogleClient && !App.auth.busy
                    text: qsTr("Sign In")
                    highlighted: true
                    onClicked: App.auth.signIn()
                }
                QQC2.Button {
                    visible: App.auth.waitingForBrowser
                    text: qsTr("Cancel")
                    onClicked: App.auth.cancelSignIn()
                }
                QQC2.Button {
                    visible: App.auth.signedIn
                    text: qsTr("Sign Out")
                    icon.name: "system-log-out"
                    icon.color: Kirigami.Theme.textColor
                    onClicked: App.auth.signOut()
                }
            }
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormButtonDelegate {
            text: qsTr("Library folder")
            description: App.settings.driveFolderName.length > 0 ? App.settings.driveFolderName : qsTr("No folder selected")
            icon.name: "folder-publicshare"
            icon.color: Kirigami.Theme.textColor
            enabled: App.auth.signedIn
            onClicked: folderPicker.open()
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormButtonDelegate {
            text: qsTr("Sync Now")
            description: App.sync.syncing ? qsTr("Syncing…")
                         : (App.sync.lastError.length > 0 ? App.sync.lastError
                            : qsTr("Last synced %1").arg(App.formatRelativeTime(App.sync.lastSyncedAt)))
            icon.name: "view-refresh"
            icon.color: Kirigami.Theme.textColor
            enabled: App.auth.signedIn && !App.sync.syncing
            onClicked: {
                App.sync.syncNow()
                App.library.refreshDrive()
            }
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSwitchDelegate {
            text: qsTr("Sync reading progress")
            description: qsTr("Sync automatically")
            checked: App.settings.autoSync
            onToggled: App.settings.autoSync = checked
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSwitchDelegate {
            text: qsTr("Download new books automatically")
            description: qsTr("Keep every book in the folder available offline")
            checked: App.settings.autoDownload
            onToggled: App.settings.autoDownload = checked
        }
    }
    FormCard.FormSectionText {
        text: qsTr("Yomu reads EPUB files from one Drive folder (yours or shared with you) and keeps reading progress, bookmarks and highlights in a private app folder in your Drive.")
    }

    // ---------------- Google API client ----------------
    FormCard.FormHeader { title: qsTr("Google API Client") }
    FormCard.FormCard {
        FormCard.FormTextFieldDelegate {
            label: qsTr("Client ID")
            text: App.settings.googleClientId
            placeholderText: "xxxx.apps.googleusercontent.com"
            onEditingFinished: App.settings.googleClientId = text
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormTextFieldDelegate {
            label: qsTr("Client secret")
            text: App.settings.googleClientSecret
            echoMode: TextInput.Password
            onEditingFinished: App.settings.googleClientSecret = text
        }
    }
    FormCard.FormSectionText {
        text: qsTr("Create an OAuth client of type “Desktop app” in Google Cloud Console, enable the Google Drive API, then paste the client ID and secret here. See the README for step-by-step instructions.")
    }

    // ---------------- Reading ----------------
    FormCard.FormHeader { title: qsTr("Reading") }
    FormCard.FormCard {
        FormCard.FormSwitchDelegate {
            text: qsTr("Page turn animation")
            checked: App.settings.pageAnimation
            onToggled: App.settings.pageAnimation = checked
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormButtonDelegate {
            text: qsTr("Reset text settings")
            description: qsTr("Font, size, spacing, margins and theme")
            icon.name: "format-text-bold"
            icon.color: Kirigami.Theme.textColor
            onClicked: App.settings.resetReaderStyle()
        }
    }

    // ---------------- Storage ----------------
    FormCard.FormHeader { title: qsTr("Storage") }
    FormCard.FormCard {
        FormCard.FormButtonDelegate {
            text: qsTr("Remove Downloads")
            description: qsTr("Downloaded books") + ": " + App.formatSize(page.usedBytes)
            icon.name: "edit-delete"
            icon.color: Kirigami.Theme.textColor
            onClicked: {
                App.clearDownloads()
                page.usedBytes = App.library.storageUsed()
            }
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormTextFieldDelegate {
            label: qsTr("Device name")
            text: App.settings.deviceName
            onEditingFinished: App.settings.deviceName = text
        }
    }
    FormCard.FormSectionText {
        text: qsTr("Shown with synced reading positions")
    }

    // ---------------- About ----------------
    FormCard.FormHeader { title: qsTr("About") }
    FormCard.FormCard {
        FormCard.FormTextDelegate {
            text: "Yomu " + App.version
            description: qsTr("A calm place to read.")
            leading: Kirigami.Icon {
                source: "qrc:/icons/app.svg"
                implicitWidth: Kirigami.Units.iconSizes.medium
                implicitHeight: Kirigami.Units.iconSizes.medium
            }
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormButtonDelegate {
            text: qsTr("Source code")
            description: "github.com/twobwithkatt/Yomu"
            icon.name: "external-link"
            icon.color: Kirigami.Theme.textColor
            onClicked: App.openExternal("https://github.com/twobwithkatt/Yomu")
        }
    }

    FolderPicker { id: folderPicker }
}
