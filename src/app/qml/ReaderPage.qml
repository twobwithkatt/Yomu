import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import QtQuick.Window
import QtWebEngine
import QtWebChannel
import Yomu
import Yomu.Core

// Full-window reading view (pushed as a Kirigami layer).
Kirigami.Page {
    id: page
    title: session.title
    padding: 0
    globalToolBarStyle: Kirigami.ApplicationHeaderStyle.None
    Kirigami.ColumnView.fillWidth: true
    property alias bookKey: session.bookKey
    readonly property string bookTitle: session.title
    signal closeRequested()

    readonly property var rt: Theme.readerTheme(App.settings.readerTheme)
    readonly property color pageColor: rt.background
    readonly property color inkColor: rt.foreground
    readonly property color mutedInk: rt.secondary
    readonly property bool darkPage: rt.dark
    readonly property color chromeAccent: darkPage ? "#FFC6A4" : "#963E1E"
    // Bars take the page color (slightly tinted) so they belong to the reading theme.
    readonly property color chromeColor: Qt.tint(pageColor, darkPage ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0, 0, 0, 0.035))
    readonly property color chromeHover: Qt.rgba(inkColor.r, inkColor.g, inkColor.b, 0.08)
    readonly property color chromeLine: Qt.rgba(inkColor.r, inkColor.g, inkColor.b, 0.10)

    property bool chromeVisible: true
    readonly property bool panelOpen: contents.opened || search.opened || appearance.opened || selectionMenu.opened || noteDialog.opened

    function showChrome() {
        chromeVisible = true
        chromeTimer.restart()
    }
    function toggleChrome() {
        chromeVisible = !chromeVisible
        if (chromeVisible)
            chromeTimer.restart()
    }

    Rectangle {
        anchors.fill: parent
        color: page.pageColor
        Behavior on color { ColorAnimation { duration: Kirigami.Units.longDuration } }
    }

    ReaderSession {
        id: session
        WebChannel.id: "reader"
        library: App.library
        settings: App.settings
        sync: App.sync
        // The whole reading area; the web view is narrower by 2 x sidePadding.
        viewportWidth: Math.round(page.width)
        viewportHeight: Math.round(page.height)

        onChapterRequested: (url) => {
            loadingCover.visible = true
            view.url = url
        }
        onCommand: (script) => view.runJavaScript(script)
        onTapped: (zone) => {
            if (zone === "center")
                page.toggleChrome()
        }
        onKeyPressed: (key) => {
            if (key === "Escape")
                page.handleEscape()
        }
        onExternalLinkRequested: (url) => App.openExternal(url)
        onHighlightTapped: (id, x, y, w, h) => selectionMenu.showForHighlight(id, x, y, w, h)
        onSelectionChanged: {
            if (session.selection.text)
                selectionMenu.showForSelection()
            else if (selectionMenu.highlightId === "")
                selectionMenu.close()
        }
    }

    function handleEscape() {
        if (page.panelOpen) {
            contents.close(); search.close(); appearance.close(); selectionMenu.close()
            return
        }
        if (Window.window && Window.window.visibility === Window.FullScreen) {
            Window.window.visibility = Window.Windowed
            return
        }
        page.closeRequested()
    }

    // Chromium stops producing frames while the window is hidden/occluded and may show
    // a black page when it comes back until something changes: nudge a repaint.
    function repaintPage() { view.runJavaScript("window.yomu && yomu.repaint && yomu.repaint();") }
    Connections {
        target: page.Window.window
        function onActiveChanged() { if (page.Window.window.active) page.repaintPage() }
        function onVisibilityChanged() { page.repaintPage() }
    }
    Connections {
        target: Qt.application
        function onStateChanged() { if (Qt.application.state === Qt.ApplicationActive) page.repaintPage() }
    }

    WebChannel {
        id: channel
        registeredObjects: [session]
    }

    WebEngineView {
        id: view
        anchors.fill: parent
        anchors.leftMargin: session.sidePadding
        anchors.rightMargin: session.sidePadding
        webChannel: channel
        backgroundColor: page.pageColor
        focus: true
        settings.javascriptEnabled: true
        settings.localContentCanAccessRemoteUrls: false
        settings.localContentCanAccessFileUrls: false
        settings.pluginsEnabled: false
        settings.javascriptCanOpenWindows: false
        settings.javascriptCanAccessClipboard: false
        settings.focusOnNavigationEnabled: true
        settings.errorPageEnabled: false

        onNavigationRequested: (request) => {
            if (request.navigationType === WebEngineNavigationRequest.LinkClickedNavigation) {
                request.action = WebEngineNavigationRequest.IgnoreRequest
                session.openLink(request.url)
            }
        }
        onNewWindowRequested: (request) => session.openLink(request.requestedUrl)
        onContextMenuRequested: (request) => { request.accepted = true }
        onLoadingChanged: (info) => {
            if (info.status === WebEngineView.LoadSucceededStatus || info.status === WebEngineView.LoadFailedStatus) {
                loadingCover.visible = false
                view.forceActiveFocus()
            }
        }
    }

    // Covers the page while a chapter loads (avoids flashing unstyled content).
    Rectangle {
        id: loadingCover
        anchors.fill: parent
        color: page.pageColor
        visible: true
        BusyIndicator {
            anchors.centerIn: parent
            running: parent.visible && session.status !== "error"
            opacity: 0.6
        }
    }

    // Error state
    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        visible: session.status === "error"
        icon.name: "dialog-information"
        icon.color: Kirigami.Theme.textColor
        text: qsTr("Can't open this book")
        explanation: session.errorString
        helpfulAction: Kirigami.Action {
            text: qsTr("Back to Library")
            icon.name: "go-previous"
            icon.color: Kirigami.Theme.textColor
            onTriggered: page.closeRequested()
        }
    }

    // ---------------------------------------------------------------- passive info
    Label {
        anchors.top: parent.top
        anchors.topMargin: 12
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(parent.width * 0.6, implicitWidth)
        text: session.chapterTitle || session.title
        color: page.mutedInk
        font.pointSize: Theme.fontSize * 0.85
        elide: Text.ElideRight
        opacity: page.chromeVisible ? 0 : 0.9
        Behavior on opacity { NumberAnimation { duration: Kirigami.Units.longDuration } }
    }
    Label {
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 10
        anchors.horizontalCenter: parent.horizontalCenter
        text: session.pageCount > 1 ? qsTr("%1 of %2").arg(session.page + 1).arg(session.pageCount) : ""
        color: page.mutedInk
        font.pointSize: Theme.fontSize * 0.85
        opacity: page.chromeVisible ? 0 : 0.9
        Behavior on opacity { NumberAnimation { duration: Kirigami.Units.longDuration } }
    }

    // Bookmark ribbon
    Icon {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.rightMargin: 28
        anchors.topMargin: -4
        visible: session.isBookmarked && !page.chromeVisible
        name: "bookmark-filled"
        size: 30
        color: "#E4473B"
    }

    // ---------------------------------------------------------------- chrome
    Timer {
        id: chromeTimer
        interval: 3200
        running: true
        onTriggered: if (!page.panelOpen && !topHover.hovered && !bottomHover.hovered && !slider.pressed) page.chromeVisible = false
    }

    // Reveal chrome when the pointer approaches the top/bottom edges.
    HoverHandler {
        id: edgeHover
        onPointChanged: {
            const y = point.position.y
            if (y < 70 || y > page.height - 80)
                page.showChrome()
        }
    }

    Rectangle {
        id: topBar
        anchors.left: parent.left
        anchors.right: parent.right
        y: page.chromeVisible ? 0 : -height - 4
        height: 54
        color: page.chromeColor
        Behavior on y { NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic } }
        HoverHandler { id: topHover }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: page.chromeLine }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            spacing: 2

            AbstractButton {
                id: backButton
                hoverEnabled: true
                implicitHeight: 36
                implicitWidth: backRow.implicitWidth + 18
                onClicked: page.closeRequested()
                Accessible.name: qsTr("Library")
                background: Rectangle { radius: 8; color: backButton.hovered ? page.chromeHover : "transparent" }
                contentItem: Item {
                    RowLayout {
                        id: backRow
                        anchors.centerIn: parent
                        spacing: 4
                        Icon { name: "chevron-left"; size: 20; color: page.chromeAccent }
                        Label { text: qsTr("Library"); color: page.chromeAccent; font.weight: Font.DemiBold }
                    }
                }
            }
            IconButton {
                iconName: "list"
                iconColor: page.inkColor
                tip: qsTr("Contents, bookmarks & highlights") + "  (Ctrl+T)"
                onClicked: contents.open()
            }

            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: session.title
                color: page.inkColor
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            IconButton {
                id: aaButton
                iconName: "text-format"
                iconColor: page.inkColor
                tip: qsTr("Themes & text")
                checked: appearance.opened
                activeIconColor: page.chromeAccent
                onClicked: appearance.opened ? appearance.close() : appearance.open()
            }
            IconButton {
                iconName: "search"
                iconColor: page.inkColor
                tip: qsTr("Search in book") + "  (Ctrl+F)"
                onClicked: search.open()
            }
            IconButton {
                iconName: session.isBookmarked ? "bookmark-filled" : "bookmark"
                iconColor: session.isBookmarked ? "#E4473B" : page.inkColor
                tip: session.isBookmarked ? qsTr("Remove bookmark") : qsTr("Bookmark this page") + "  (Ctrl+D)"
                onClicked: session.toggleBookmark()
            }
            IconButton {
                iconName: "fullscreen"
                iconColor: page.inkColor
                tip: qsTr("Full screen") + "  (F11)"
                onClicked: Window.window.visibility = Window.window.visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen
            }
        }
    }

    Rectangle {
        id: bottomBar
        anchors.left: parent.left
        anchors.right: parent.right
        y: page.chromeVisible ? page.height - height : page.height + 4
        height: 64
        color: page.chromeColor
        Behavior on y { NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic } }
        HoverHandler { id: bottomHover }
        Rectangle { width: parent.width; height: 1; color: page.chromeLine }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 18
            anchors.rightMargin: 18
            spacing: 14

            IconButton {
                iconName: "chevron-left"
                iconColor: page.inkColor
                tip: qsTr("Previous chapter")
                enabled: session.currentSpine > 0
                onClicked: session.prevChapter()
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Slider {
                    id: slider
                    Layout.fillWidth: true
                    from: 0
                    to: 1
                    value: pressed ? value : session.percent
                    onPressedChanged: if (!pressed) session.goToPercent(value)
                    background: Item {
                        x: slider.leftPadding
                        y: slider.topPadding + slider.availableHeight / 2 - height / 2
                        implicitWidth: 200
                        implicitHeight: 4
                        width: slider.availableWidth
                        height: 4
                        Rectangle {
                            anchors.fill: parent
                            radius: 2
                            color: Qt.rgba(page.inkColor.r, page.inkColor.g, page.inkColor.b, 0.14)
                        }
                        Rectangle {
                            width: slider.visualPosition * parent.width
                            height: parent.height
                            radius: 2
                            color: Qt.rgba(page.inkColor.r, page.inkColor.g, page.inkColor.b, 0.55)
                        }
                    }
                    handle: Rectangle {
                        x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
                        y: slider.topPadding + slider.availableHeight / 2 - height / 2
                        implicitWidth: slider.pressed ? 18 : 14
                        implicitHeight: implicitWidth
                        radius: width / 2
                        color: page.inkColor
                        border.width: 2
                        border.color: page.chromeColor
                        Behavior on implicitWidth { NumberAnimation { duration: Kirigami.Units.shortDuration } }
                    }
                    ToolTip {
                        parent: slider.handle
                        visible: slider.pressed
                        text: Math.round(slider.value * 100) + "% · " + session.chapterTitleAt(slider.value)
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        text: session.chapterTitle
                        color: page.mutedInk
                        font.pointSize: Theme.fontSize * 0.85
                        elide: Text.ElideRight
                    }
                    Label {
                        text: {
                            const left = session.pageCount - session.page - 1
                            const pages = left > 0 ? qsTr("%n page(s) left in chapter", "", left) : qsTr("Last page in chapter")
                            return pages + "  ·  " + Math.round(session.percent * 100) + "%"
                        }
                        color: page.mutedInk
                        font.pointSize: Theme.fontSize * 0.85
                    }
                }
            }

            IconButton {
                iconName: "chevron-right"
                iconColor: page.inkColor
                tip: qsTr("Next chapter")
                enabled: session.currentSpine < session.spineCount - 1
                onClicked: session.nextChapter()
            }
        }
    }

    // ---------------------------------------------------------------- other device
    // Offered when a sync brings a newer position from another device (Kindle-style).
    Rectangle {
        id: remoteBanner
        readonly property var info: session.remotePosition
        readonly property bool shown: info.device !== undefined
        anchors.horizontalCenter: parent.horizontalCenter
        y: shown ? (page.chromeVisible ? topBar.height + 12 : 14) : -height - 10
        z: 50
        width: Math.min(parent.width - 32, bannerRow.implicitWidth + 28)
        height: bannerRow.implicitHeight + 20
        radius: height / 2
        color: page.chromeColor
        border.width: 1
        border.color: page.chromeLine
        opacity: shown ? 1 : 0
        Behavior on y { NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic } }
        Behavior on opacity { NumberAnimation { duration: Kirigami.Units.longDuration } }

        RowLayout {
            id: bannerRow
            anchors.centerIn: parent
            spacing: 12
            Icon { name: "sync"; size: 18; color: page.chromeAccent }
            ColumnLayout {
                spacing: 0
                Label {
                    text: remoteBanner.shown
                          ? qsTr("You were at %1% on “%2”").arg(Math.round(remoteBanner.info.percent * 100)).arg(remoteBanner.info.device)
                          : ""
                    color: page.inkColor
                    font.weight: Font.DemiBold
                }
                Label {
                    visible: text.length > 0
                    text: remoteBanner.shown && remoteBanner.info.chapter ? remoteBanner.info.chapter : ""
                    color: page.mutedInk
                    font.pointSize: Theme.fontSize * 0.85
                    elide: Text.ElideRight
                    Layout.maximumWidth: 320
                }
            }
            Button {
                text: qsTr("Go There")
                highlighted: true
                onClicked: session.acceptRemotePosition()
            }
            Button {
                text: qsTr("Stay Here")
                onClicked: session.dismissRemotePosition()
            }
        }
    }

    // ---------------------------------------------------------------- panels
    ContentsPanel {
        id: contents
        session: session
        pageColor: page.pageColor
        inkColor: page.inkColor
        mutedInk: page.mutedInk
        darkPage: page.darkPage
        onClosed: view.forceActiveFocus()
    }

    SearchPanel {
        id: search
        session: session
        pageColor: page.chromeColor
        inkColor: page.inkColor
        mutedInk: page.mutedInk
        onClosed: view.forceActiveFocus()
    }

    AppearancePanel {
        id: appearance
        x: page.width - width - 12
        y: topBar.height + 6
        onClosed: view.forceActiveFocus()
    }

    SelectionMenu {
        id: selectionMenu
        session: session
        viewItem: view
        onEditNote: (id) => noteDialog.edit(id)
        onNoteForSelection: noteDialog.createFromSelection()
        onSearchText: (text) => { search.open(); search.query(text) }
        onClosed: view.forceActiveFocus()
    }

    NoteDialog {
        id: noteDialog
        session: session
    }

    // ---------------------------------------------------------------- shortcuts
    Shortcut { sequence: "Ctrl+F"; onActivated: search.open() }
    Shortcut { sequence: "Ctrl+T"; onActivated: contents.open() }
    Shortcut { sequence: "Ctrl+D"; onActivated: session.toggleBookmark() }
    Shortcut { sequences: ["Ctrl++", "Ctrl+="]; onActivated: App.settings.increaseFontSize() }
    Shortcut { sequence: "Ctrl+-"; onActivated: App.settings.decreaseFontSize() }
    Shortcut { sequence: "Ctrl+Shift+N"; onActivated: session.nextChapter() }
    Shortcut { sequence: "Ctrl+Shift+P"; onActivated: session.prevChapter() }
    // Page keys when the web view doesn't have focus (the page script handles them otherwise).
    Shortcut { sequences: ["Right", "PgDown", "Space"]; enabled: !view.activeFocus && !page.panelOpen; onActivated: session.nextPage() }
    Shortcut { sequences: ["Left", "PgUp"]; enabled: !view.activeFocus && !page.panelOpen; onActivated: session.prevPage() }
    Shortcut { sequence: "Escape"; enabled: !view.activeFocus || page.panelOpen; onActivated: page.handleEscape() }

    Component.onCompleted: {
        chromeTimer.restart()
        if (App.debug.panel)
            debugPanelTimer.start()
    }
    Timer {
        id: debugPanelTimer
        interval: 2500
        onTriggered: {
            page.showChrome()
            chromeTimer.stop()
            if (App.debug.panel === "contents") contents.open()
            else if (App.debug.panel === "appearance") appearance.open()
            else if (App.debug.panel === "search") { search.open(); search.query("mùa thu") }
            else if (App.debug.panel === "chrome") {}
        }
    }
    Component.onDestruction: session.close()
}
