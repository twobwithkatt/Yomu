import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Yomu
import Yomu.Core

Rectangle {
    id: sidebar
    property string current
    signal selected(string id)
    color: Theme.sidebar

    component NavItem: AbstractButton {
        id: item
        property string itemId
        property string iconName
        property int count: -1
        Layout.fillWidth: true
        implicitHeight: 36
        hoverEnabled: true
        checked: sidebar.current === itemId
        onClicked: sidebar.selected(itemId)
        Accessible.name: text
        background: Rectangle {
            radius: 8
            color: item.checked ? Theme.selected : (item.hovered ? Theme.hover : "transparent")
        }
        contentItem: RowLayout {
            spacing: 10
            Item { Layout.preferredWidth: 2 }
            Icon {
                name: item.iconName
                size: 18
                color: item.checked ? Theme.accent : Theme.secondaryText
            }
            Label {
                Layout.fillWidth: true
                text: item.text
                color: Theme.text
                font.weight: item.checked ? Font.DemiBold : Font.Normal
                elide: Text.ElideRight
            }
            Label {
                visible: item.count >= 0
                text: item.count
                color: Theme.tertiaryText
                font.pointSize: Theme.fontSize * 0.85
            }
            Item { Layout.preferredWidth: 4 }
        }
    }

    component SectionLabel: Label {
        Layout.topMargin: 14
        Layout.leftMargin: 12
        color: Theme.tertiaryText
        font.pointSize: Theme.fontSize * 0.8
        font.weight: Font.DemiBold
        font.capitalization: Font.AllUppercase
        font.letterSpacing: 0.5
    }

    LibraryProxyModel { id: reading; sourceModel: App.library.model; filter: "reading" }
    LibraryProxyModel { id: unread; sourceModel: App.library.model; filter: "unread" }
    LibraryProxyModel { id: finished; sourceModel: App.library.model; filter: "finished" }
    LibraryProxyModel { id: downloaded; sourceModel: App.library.model; filter: "downloaded" }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        anchors.topMargin: 18
        spacing: 2

        RowLayout {
            Layout.leftMargin: 8
            Layout.bottomMargin: 14
            spacing: 10
            Image {
                source: "qrc:/icons/app.svg"
                sourceSize: Qt.size(30, 30)
                Layout.preferredWidth: 30
                Layout.preferredHeight: 30
            }
            Label {
                text: "Yomu"
                font.pointSize: Theme.fontSize * 1.45
                font.weight: Font.Bold
                color: Theme.text
            }
        }

        NavItem { itemId: "home"; iconName: "book-open"; text: qsTr("Reading Now") }
        NavItem { itemId: "all"; iconName: "library"; text: qsTr("Library"); count: App.library.model.count }

        SectionLabel { text: qsTr("Collections") }
        NavItem { itemId: "reading"; iconName: "bookmark"; text: qsTr("In Progress"); count: reading.count }
        NavItem { itemId: "unread"; iconName: "grid"; text: qsTr("Want to Read"); count: unread.count }
        NavItem { itemId: "finished"; iconName: "check-circle"; text: qsTr("Finished"); count: finished.count }
        NavItem { itemId: "downloaded"; iconName: "download"; text: qsTr("On This Device"); count: downloaded.count }

        Item { Layout.fillHeight: true }

        // Account / sync status
        AbstractButton {
            id: account
            Layout.fillWidth: true
            implicitHeight: accountRow.implicitHeight + 16
            hoverEnabled: true
            onClicked: sidebar.selected("settings")
            background: Rectangle {
                radius: 10
                color: account.hovered ? Theme.hover : "transparent"
            }
            contentItem: RowLayout {
                id: accountRow
                spacing: 10
                Rectangle {
                    Layout.preferredWidth: 32
                    Layout.preferredHeight: 32
                    radius: 16
                    color: App.auth.signedIn ? Theme.coverColor(App.auth.accountEmail) : Theme.surfaceAlt
                    Label {
                        anchors.centerIn: parent
                        visible: App.auth.signedIn && App.auth.accountName.length > 0
                        text: App.auth.accountName.charAt(0).toUpperCase()
                        color: "white"
                        font.weight: Font.Bold
                    }
                    Icon {
                        anchors.centerIn: parent
                        visible: !App.auth.signedIn || App.auth.accountName.length === 0
                        name: App.auth.signedIn ? "user" : "cloud"
                        size: 17
                        color: App.auth.signedIn ? "white" : Theme.secondaryText
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Label {
                        Layout.fillWidth: true
                        text: App.auth.signedIn ? (App.auth.accountName || qsTr("Google Drive")) : qsTr("Not connected")
                        color: Theme.text
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    Label {
                        Layout.fillWidth: true
                        text: {
                            if (!App.auth.signedIn)
                                return qsTr("Connect Google Drive")
                            if (App.sync.syncing || App.library.refreshing)
                                return qsTr("Syncing…")
                            return qsTr("Synced %1").arg(App.formatRelativeTime(App.sync.lastSyncedAt))
                        }
                        color: Theme.secondaryText
                        font.pointSize: Theme.fontSize * 0.82
                        elide: Text.ElideRight
                    }
                }
                Icon {
                    name: "sync"
                    size: 16
                    color: Theme.secondaryText
                    visible: App.sync.syncing || App.library.refreshing
                    RotationAnimation on rotation {
                        running: App.sync.syncing || App.library.refreshing
                        from: 0; to: 360; duration: 1000; loops: Animation.Infinite
                    }
                }
            }
        }

        NavItem { itemId: "settings"; iconName: "settings"; text: qsTr("Settings") }
    }
}
