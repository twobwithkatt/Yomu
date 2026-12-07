import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components
import Yomu
import Yomu.Core

// Library navigation and account status.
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

    background: Rectangle {
        color: Theme.sidebar
        Rectangle {
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.right: drawer.edge === Qt.LeftEdge ? parent.right : undefined
            anchors.left: drawer.edge === Qt.RightEdge ? parent.left : undefined
            width: 1
            color: Theme.divider
        }
    }

    component SidebarItem: QQC2.ItemDelegate {
        id: item
        Layout.fillWidth: true
        Layout.leftMargin: Kirigami.Units.largeSpacing
        Layout.rightMargin: Kirigami.Units.largeSpacing
        horizontalPadding: Kirigami.Units.largeSpacing * 1.35
        verticalPadding: Kirigami.Units.largeSpacing
        hoverEnabled: true
        background: Rectangle {
            radius: 8
            color: item.highlighted ? Theme.accentSurface
                 : item.hovered || item.down ? Theme.withAlpha(Theme.ink, 0.07) : "transparent"
            border.width: item.visualFocus ? 2 : 0
            border.color: Theme.accent
        }
    }

    component NavItem: SidebarItem {
        id: item
        property string itemId
        property string iconName
        property int count: -1
        highlighted: drawer.current === itemId
        onClicked: drawer.choose(itemId)
        contentItem: RowLayout {
            spacing: Kirigami.Units.largeSpacing
            Icon {
                name: item.iconName
                color: item.highlighted ? Theme.accent : Theme.secondary
            }
            QQC2.Label {
                Layout.fillWidth: true
                text: item.text
                color: item.highlighted ? Theme.accent : Theme.ink
                font.weight: item.highlighted ? Font.DemiBold : Font.Normal
                elide: Text.ElideRight
            }
            QQC2.Label {
                visible: item.count >= 0
                text: item.count
                color: item.highlighted ? Theme.accent : Theme.secondary
                font: Kirigami.Theme.smallFont
            }
        }
    }

    function choose(id) {
        selected(id)
        if (modal)
            close()
    }

    contentItem: ColumnLayout {
        spacing: 0

        // App header, aligned with the page toolbar.
        QQC2.ToolBar {
            Layout.fillWidth: true
            Layout.preferredHeight: drawer.window ? drawer.window.pageStack.globalToolBar.preferredHeight : implicitHeight
            leftPadding: Kirigami.Units.largeSpacing * 2
            background: Item {}
            contentItem: RowLayout {
                spacing: Kirigami.Units.largeSpacing
                Kirigami.Icon {
                    source: "qrc:/icons/app.svg"
                    implicitWidth: Kirigami.Units.iconSizes.medium
                    implicitHeight: Kirigami.Units.iconSizes.medium
                }
                Kirigami.Heading {
                    Layout.fillWidth: true
                    text: "Yomu"
                    color: Theme.ink
                    font.weight: Font.Bold
                    level: 2
                }
            }
        }

        QQC2.ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            QQC2.ScrollBar.horizontal.policy: QQC2.ScrollBar.AlwaysOff

            ColumnLayout {
                width: drawer.width
                spacing: 2

                Item { Layout.preferredHeight: Kirigami.Units.largeSpacing }
                NavItem { itemId: "home"; iconName: "book-open"; text: qsTr("Reading Now") }
                NavItem { itemId: "all"; iconName: "library"; text: qsTr("Library"); count: App.library.model.count }

                Kirigami.Heading {
                    Layout.fillWidth: true
                    Layout.topMargin: Kirigami.Units.largeSpacing
                    Layout.leftMargin: Kirigami.Units.largeSpacing * 2
                    level: 5
                    color: Theme.secondary
                    font.weight: Font.DemiBold
                    text: qsTr("Collections")
                }
                NavItem { itemId: "reading"; iconName: "bookmark"; text: qsTr("In Progress"); count: reading.count }
                NavItem { itemId: "unread"; iconName: "grid"; text: qsTr("Want to Read"); count: unread.count }
                NavItem { itemId: "finished"; iconName: "check-circle"; text: qsTr("Finished"); count: finished.count }
                NavItem { itemId: "downloaded"; iconName: "download"; text: qsTr("On This Device"); count: downloaded.count }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: Kirigami.Units.largeSpacing * 2
            Layout.rightMargin: Kirigami.Units.largeSpacing * 2
            implicitHeight: 1
            color: Theme.divider
        }

        // Account / sync status
        SidebarItem {
            id: account
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.smallSpacing
            text: App.auth.signedIn ? (App.auth.accountName || qsTr("Google Drive")) : qsTr("Not connected")
            onClicked: drawer.choose("settings")
            contentItem: RowLayout {
                spacing: Kirigami.Units.largeSpacing
                Components.Avatar {
                    visible: App.auth.signedIn
                    Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                    Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                    name: App.auth.accountName
                    initialsMode: Components.Avatar.InitialsMode.UseInitials
                }
                Rectangle {
                    visible: !App.auth.signedIn
                    Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                    Layout.preferredHeight: Layout.preferredWidth
                    radius: width / 2
                    color: Theme.accentSurface
                    Icon { anchors.centerIn: parent; name: "cloud"; size: 16; color: Theme.accent }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    QQC2.Label {
                        Layout.fillWidth: true
                        text: account.text
                        color: Theme.ink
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
                        color: Theme.secondary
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
