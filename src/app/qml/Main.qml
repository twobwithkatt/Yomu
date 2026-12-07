import QtQuick
import QtQuick.Controls
import QtQuick.Window
import QtQuick.Dialogs
import Yomu
import Yomu.Core

ApplicationWindow {
    id: window
    width: 1280
    height: 840
    minimumWidth: 760
    minimumHeight: 540
    visible: true
    title: stack.depth > 1 && stack.currentItem && stack.currentItem.bookTitle
           ? stack.currentItem.bookTitle + " — Yomu" : "Yomu"
    color: Theme.window

    palette.window: Theme.window
    palette.windowText: Theme.text
    palette.base: Theme.surface
    palette.alternateBase: Theme.surfaceAlt
    palette.text: Theme.text
    palette.button: Theme.surfaceAlt
    palette.buttonText: Theme.text
    palette.highlight: Theme.accent
    palette.highlightedText: "#FFFFFF"
    palette.placeholderText: Theme.tertiaryText
    palette.toolTipBase: Theme.elevated
    palette.toolTipText: Theme.text
    palette.light: Theme.dark ? "#48484A" : "#FFFFFF"
    palette.midlight: Theme.dark ? "#3A3A3C" : "#F2F2F5"
    palette.mid: Theme.dark ? "#2C2C2E" : "#D1D1D6"
    palette.dark: Theme.dark ? "#1C1C1E" : "#A1A1A6"
    palette.shadow: "#000000"
    palette.link: Theme.accent

    property string pendingOpenKey

    function openBook(key) {
        const info = App.library.model.getByKey(key)
        if (!info.key)
            return
        if (!info.downloaded) {
            pendingOpenKey = key
            App.library.download(key)
            return
        }
        stack.push(readerComponent, { bookKey: key })
    }

    function importBooks() { importDialog.open() }

    Connections {
        target: App.library
        function onBookDownloaded(key) {
            if (key === window.pendingOpenKey) {
                window.pendingOpenKey = ""
                if (stack.depth === 1)
                    window.openBook(key)
            }
        }
        function onBookImported(key, title) { toast.show(qsTr("Added “%1”").arg(title), false) }
    }

    Connections {
        target: App
        function onNotify(message, isError) { toast.show(message, isError) }
    }

    StackView {
        id: stack
        anchors.fill: parent
        initialItem: MainView {
            onOpenBook: (key) => window.openBook(key)
            onImportBooks: window.importBooks()
        }

        pushEnter: Transition {
            ParallelAnimation {
                NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.animationNormal }
                NumberAnimation { property: "scale"; from: 0.97; to: 1; duration: Theme.animationNormal; easing.type: Easing.OutCubic }
            }
        }
        pushExit: Transition {
            NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Theme.animationNormal }
        }
        popEnter: Transition {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.animationNormal }
        }
        popExit: Transition {
            ParallelAnimation {
                NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Theme.animationNormal }
                NumberAnimation { property: "scale"; from: 1; to: 0.97; duration: Theme.animationNormal }
            }
        }
    }

    Component {
        id: readerComponent
        ReaderPage {
            onCloseRequested: stack.pop()
        }
    }

    FileDialog {
        id: importDialog
        title: qsTr("Import EPUB files")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("EPUB books (*.epub)")]
        onAccepted: App.library.importUrls(selectedFiles)
    }

    // Drag & drop .epub files anywhere on the window.
    DropArea {
        anchors.fill: parent
        keys: ["text/uri-list"]
        enabled: stack.depth === 1
        onEntered: (drag) => dropHint.visible = drag.hasUrls
        onExited: dropHint.visible = false
        onDropped: (drop) => {
            dropHint.visible = false
            if (drop.hasUrls)
                App.library.importUrls(drop.urls)
        }
    }

    Rectangle {
        id: dropHint
        visible: false
        anchors.fill: parent
        anchors.margins: 12
        radius: Theme.radiusLarge
        color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.10)
        border.width: 2
        border.color: Theme.accent
        z: 900
        Column {
            anchors.centerIn: parent
            spacing: 10
            Icon { anchors.horizontalCenter: parent.horizontalCenter; name: "import"; size: 48; color: Theme.accent }
            Label {
                text: qsTr("Drop EPUB files to add them to your library")
                color: Theme.accent
                font.pointSize: Theme.fontSize * 1.3
                font.weight: Font.DemiBold
            }
        }
    }

    Toast { id: toast }

    // Screenshot / debugging helpers (YOMU_DEBUG_SECTION, YOMU_DEBUG_OPEN).
    Timer {
        interval: 300
        running: App.debug.openIndex >= 0
        onTriggered: {
            const proxyKey = App.library.model.get(App.debug.openIndex).key
            if (proxyKey)
                window.openBook(proxyKey)
        }
    }

    Shortcut {
        sequences: [StandardKey.Quit]
        onActivated: Qt.quit()
    }
    Shortcut {
        sequence: "F11"
        onActivated: window.visibility = window.visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen
    }
}
