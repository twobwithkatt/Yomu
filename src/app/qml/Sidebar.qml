import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components
import org.kde.kirigamiaddons.delegates as Delegates
import Yomu
import Yomu.Core

// Sidebar (Plasma 6 style): sections, collections with counts, account and settings.
Kirigami.OverlayDrawer {
    id: drawer
    property Kirigami.ApplicationWindow window
    property string current
    signal selected(string id)

    edge: Qt.application.layoutDirection === Qt.RightToLeft ? Qt.RightEdge : Qt.LeftEdge
    // Hidden while reading: the book gets the whole window.
    // Own width check: Kirigami's wideScreen follows PageRow's multi-column mode, which is
    // always "narrow" for this single-column app on newer Kirigami. Hidden while reading.
    // (Computed inline: Kirigami's ApplicationWindow re-assigns `modal` of its global drawer.)
    function shouldBeModal() {
        return !window || window.width < Kirigami.Units.gridUnit * 40 || window.readerOpen
    }
    Binding on modal { value: drawer.shouldBeModal(); restoreMode: Binding.RestoreNone }
    Binding on drawerOpen { value: !drawer.shouldBeModal(); restoreMode: Binding.RestoreNone }
    handleVisible: window !== null && window.width < Kirigami.Units.gridUnit * 40 && !window.readerOpen
    width: Kirigami.Units.gridUnit * 14
    leftPadding: 0
    rightPadding: 0
    topPadding: 0
    bottomPadding: 0

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false

    LibraryProxyModel { id: reading; sourceModel: App.library.model; filter: "reading" }
    LibraryProxyModel { id: unread; sourceModel: App.library.model; filter: "unread" }
    LibraryProxyModel { id: finished; sourceModel: App.library.model; filter: "finished" }
    LibraryProxyModel { id: downloaded; sourceModel: App.library.model; filter: "downloaded" }

    component NavItem: Delegates.RoundedItemDelegate {
        id: item
        property string itemId
        property string iconName
        property int count: -1
        Layout.fillWidth: true
        icon.source: Theme.icon(iconName)
        icon.color: Kirigami.Theme.textColor
        highlighted: drawer.current === itemId
        onClicked: {
            drawer.selected(itemId)
            if (drawer.modal)
                drawer.close()
        }
        contentItem: RowLayout {
            spacing: Kirigami.Units.smallSpacing
            Delegates.DefaultContentItem {
                itemDelegate: item
                Layout.fillWidth: true
            }
            QQC2.Label {
                visible: item.count >= 0
                text: item.count
                color: Kirigami.Theme.disabledTextColor
                font: Kirigami.Theme.smallFont
            }
        }
    }

    contentItem: ColumnLayout {
        spacing: 0

        // App header, aligned with the page toolbar.
        QQC2.ToolBar {
            Layout.fillWidth: true
            Layout.preferredHeight: drawer.window ? drawer.window.pageStack.globalToolBar.preferredHeight : implicitHeight
            leftPadding: Kirigami.Units.largeSpacing
            contentItem: RowLayout {
                spacing: Kirigami.Units.smallSpacing
                Kirigami.Icon {
                    source: "qrc:/icons/app.svg"
                    implicitWidth: Kirigami.Units.iconSizes.medium
                    implicitHeight: Kirigami.Units.iconSizes.medium
                }
                Kirigami.Heading {
                    Layout.fillWidth: true
                    text: "Yomu"
                    level: 2
                    type: Kirigami.Heading.Type.Primary
                }
            }
        }

        QQC2.ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            QQC2.ScrollBar.horizontal.policy: QQC2.ScrollBar.AlwaysOff

            ColumnLayout {
                width: drawer.width
                spacing: 0

                Item { Layout.preferredHeight: Kirigami.Units.smallSpacing }
                NavItem { itemId: "home"; iconName: "book-open"; text: qsTr("Reading Now") }
                NavItem { itemId: "all"; iconName: "library"; text: qsTr("Library"); count: App.library.model.count }

                Kirigami.Heading {
                    Layout.fillWidth: true
                    Layout.topMargin: Kirigami.Units.largeSpacing
                    Layout.leftMargin: Kirigami.Units.largeSpacing * 2
                    level: 5
                    type: Kirigami.Heading.Type.Secondary
                    text: qsTr("Collections")
                }
                NavItem { itemId: "reading"; iconName: "bookmark"; text: qsTr("In Progress"); count: reading.count }
                NavItem { itemId: "unread"; iconName: "grid"; text: qsTr("Want to Read"); count: unread.count }
                NavItem { itemId: "finished"; iconName: "check-circle"; text: qsTr("Finished"); count: finished.count }
                NavItem { itemId: "downloaded"; iconName: "download"; text: qsTr("On This Device"); count: downloaded.count }
            }
        }

        Kirigami.Separator { Layout.fillWidth: true }

        // Account / sync status
        Delegates.RoundedItemDelegate {
            id: account
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.smallSpacing
            text: App.auth.signedIn ? (App.auth.accountName || qsTr("Google Drive")) : qsTr("Not connected")
            onClicked: drawer.selected("settings")
            contentItem: RowLayout {
                spacing: Kirigami.Units.largeSpacing
                Components.Avatar {
                    Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                    Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                    name: App.auth.accountName
                    initialsMode: App.auth.signedIn ? Components.Avatar.InitialsMode.UseInitials : Components.Avatar.InitialsMode.UseIcon
                    iconSource: App.auth.signedIn ? "user" : Theme.icon("cloud")
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    QQC2.Label {
                        Layout.fillWidth: true
                        text: account.text
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        text: {
                            if (!App.auth.signedIn)
                                return qsTr("Connect Google Drive")
                            if (App.sync.syncing || App.library.refreshing)
                                return qsTr("Syncing…")
                            return qsTr("Synced %1").arg(App.formatRelativeTime(App.sync.lastSyncedAt))
                        }
                        color: Kirigami.Theme.disabledTextColor
                        font: Kirigami.Theme.smallFont
                        elide: Text.ElideRight
                    }
                }
                QQC2.BusyIndicator {
                    visible: App.sync.syncing || App.library.refreshing
                    running: visible
                    Layout.preferredWidth: Kirigami.Units.iconSizes.smallMedium
                    Layout.preferredHeight: Kirigami.Units.iconSizes.smallMedium
                }
            }
        }

        NavItem {
            Layout.bottomMargin: Kirigami.Units.smallSpacing
            itemId: "settings"
            iconName: "settings"
            text: qsTr("Settings")
        }
    }
}
