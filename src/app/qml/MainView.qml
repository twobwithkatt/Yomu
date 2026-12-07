import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Yomu
import Yomu.Core

// Sidebar + content pages.
Item {
    id: root
    signal openBook(string key)
    signal importBooks()

    property string section: App.debug.section || "home"

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Sidebar {
            id: sidebar
            Layout.fillHeight: true
            Layout.preferredWidth: 236
            current: root.section
            onSelected: (id) => root.section = id
        }

        Rectangle {
            Layout.fillHeight: true
            width: 1
            color: Theme.separator
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: {
                switch (root.section) {
                case "home": return 0
                case "settings": return 2
                default: return 1
                }
            }

            ReadingNowPage {
                onOpenBook: (key) => root.openBook(key)
                onImportBooks: root.importBooks()
                onShowLibrary: root.section = "all"
                onShowSettings: root.section = "settings"
            }
            LibraryPage {
                filter: root.section === "home" || root.section === "settings" ? "all" : root.section
                onOpenBook: (key) => root.openBook(key)
                onImportBooks: root.importBooks()
                onShowSettings: root.section = "settings"
            }
            SettingsPage {}
        }
    }
}
