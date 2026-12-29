import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Window
import BinderMind.Core

// Main window of BinderMind with the two big buttons Train and Ask.
// Closing it hides BinderMind in the tray.
ApplicationWindow {
    id: mainWindow

    // Started by Windows at login: only the intro and the tray icon are shown
    property bool trayOnly: false
    // Open windows (one of each), kept referenced so the garbage collector leaves them alone
    property var dialogs: ({})
    // Intro window while it is shown (kept referenced for the same reason)
    property var splashWindow: null

    // Temperatures from here on are highlighted, in degrees Celsius
    readonly property int hotDegrees: 90

    title: AppInfo.fullTitle
    // Size and position are set once in Component.onCompleted (remembered size or 85% of the screen)
    minimumWidth: 720
    minimumHeight: 520
    visible: false

    Material.theme: Settings.darkMode ? Material.Dark : Material.Light
    Material.accent: Material.Teal
    Material.primary: Settings.darkMode ? "#12363a" : "#00695c"

    // Shows the main window from the tray
    function showMain() {
        if (mainWindow.visibility === Window.Minimized)
            mainWindow.showNormal()
        else if (mainWindow.visibility === Window.Hidden && Settings.mainWindowMaximized)
            mainWindow.showMaximized()
        else
            mainWindow.show()
        mainWindow.raise()
        mainWindow.requestActivate()
    }

    // Opens a window once; a second request brings it to the front
    function openWindow(name, file, properties) {
        var existing = dialogs[name]
        if (existing) {
            if (existing.visibility === Window.Minimized)
                existing.showNormal()
            else
                existing.show()
            existing.raise()
            existing.requestActivate()
            return existing
        }
        var component = Qt.createComponent(file)
        if (component.status !== Component.Ready) {
            console.warn("Cannot open", file, component.errorString())
            return null
        }
        var window = component.createObject(null, Object.assign({ transientParent: mainWindow.visible ? mainWindow : null },
                                                                properties || {}))
        dialogs[name] = window
        window.closing.connect(function() {
            dialogs[name] = undefined
            window.destroy()
        })
        window.show()
        window.raise()
        window.requestActivate()
        return window
    }

    function openTrain() { return openWindow("train", "TrainWindow.qml", { host: mainWindow }) }
    function openScan() { return openWindow("scan", "ScanWindow.qml", { host: mainWindow }) }
    function openAsk() { return openWindow("ask", "AskWindow.qml", { host: mainWindow }) }
    function openNote(id) { return openWindow("note", "NoteDialog.qml", { noteId: id, transientParent: dialogs["train"] || null }) }
    function openSource(source) { return openWindow("source", "SourceDialog.qml", { source: source, transientParent: dialogs["ask"] || null }) }
    function openSettings() { return openWindow("settings", "SettingsDialog.qml") }
    function openHelp() { return openWindow("help", "HelpDialog.qml") }
    function openAbout() { return openWindow("about", "AboutDialog.qml") }
    function openExit() { return openWindow("exit", "ExitDialog.qml") }

    // Remembers the size of the main window for the next start-up
    function rememberSize() {
        if (mainWindow.visibility === Window.Windowed)
            Settings.mainWindowSize = Qt.size(mainWindow.width, mainWindow.height)
    }

    // Temperature for the status bar
    function degrees(value) {
        return value < 0 ? "–" : qsTr("%1 °C").arg(value)
    }

    // Tells the tray what is being done
    function showActivity() {
        Tray.setStatus(Pages.busy ? Pages.status : Trainer.training ? Trainer.status
                       : LocalModels.downloading ? qsTr("Downloading: %1 %").arg(Math.floor(LocalModels.progress * 100)) : "")
    }

    onWidthChanged: sizeTimer.restart()
    onHeightChanged: sizeTimer.restart()
    onVisibilityChanged: function(visibility) {
        if (visibility === Window.Maximized)
            Settings.mainWindowMaximized = true
        else if (visibility === Window.Windowed)
            Settings.mainWindowMaximized = false
    }

    // Nobody sees the temperatures while the window is hidden or minimized
    Binding {
        target: Temperatures
        property: "active"
        value: mainWindow.visibility !== Window.Hidden && mainWindow.visibility !== Window.Minimized
    }

    // Stores the size once the user stops resizing
    Timer {
        id: sizeTimer
        interval: 500
        onTriggered: mainWindow.rememberSize()
    }

    onClosing: function(close) {
        close.accepted = false
        mainWindow.rememberSize()
        mainWindow.hide()
    }

    Component.onCompleted: {
        // Remembered size (fitted to the screen) or 85% of the screen, centered
        var saved = Settings.mainWindowSize
        var w = saved.width > 0 ? saved.width : Math.round(Screen.width * 0.85)
        var h = saved.height > 0 ? saved.height : Math.round(Screen.height * 0.85)
        mainWindow.width = Math.max(mainWindow.minimumWidth, Math.min(w, Screen.desktopAvailableWidth))
        mainWindow.height = Math.max(mainWindow.minimumHeight, Math.min(h, Screen.desktopAvailableHeight))
        mainWindow.x = Screen.virtualX + Math.round((Screen.width - mainWindow.width) / 2)
        mainWindow.y = Screen.virtualY + Math.round((Screen.height - mainWindow.height) / 2)

        var component = Qt.createComponent("SplashWindow.qml")
        var splash = component.createObject(null)
        mainWindow.splashWindow = splash
        splash.finished.connect(function() {
            splash.close()
            splash.destroy()
            mainWindow.splashWindow = null
            Tray.show()
            Tray.notify(AppInfo.name, qsTr("BinderMind is running in the system tray."))
            if (!mainWindow.trayOnly)
                mainWindow.showMain()
        })
        splash.show()
    }

    Connections {
        target: Tray
        function onOpenRequested() { mainWindow.showMain() }
        function onTrainRequested() { mainWindow.openTrain() }
        function onAskRequested() { mainWindow.openAsk() }
        function onSettingsRequested() { mainWindow.openSettings() }
        function onHelpRequested() { mainWindow.openHelp() }
        function onAboutRequested() { mainWindow.openAbout() }
        function onExitRequested() { mainWindow.openExit() }
    }

    Connections {
        target: Trainer
        function onChanged() { mainWindow.showActivity() }
        // Names of documents stay out of it, because others may see the screen
        function onFinished() {
            if (!mainWindow.dialogs["train"])
                Tray.notify(AppInfo.name, qsTr("The training is finished."))
        }
    }

    Connections {
        target: Pages
        function onChanged() { mainWindow.showActivity() }
        function onFinished() {
            var window = mainWindow.dialogs["scan"]
            if (!window || !window.active)
                Tray.notify(AppInfo.name, qsTr("Your pages are read. Look through the text and save it."))
        }
    }

    Connections {
        target: LocalModels
        function onChanged() { mainWindow.showActivity() }
        function onModelChanged() {
            if (LocalModels.installed && !mainWindow.dialogs["settings"])
                Tray.notify(AppInfo.name, qsTr("The language model is ready."))
        }
    }

    Connections {
        target: Asker
        function onAnswered() {
            var window = mainWindow.dialogs["ask"]
            if (!window || !window.active)
                Tray.notify(AppInfo.name, qsTr("Your answer is ready."))
        }
    }

    menuBar: MenuBar {
        Menu {
            title: qsTr("&BinderMind")

            Action { text: qsTr("&Train"); shortcut: "Ctrl+T"; onTriggered: mainWindow.openTrain() }
            Action { text: qsTr("Scan &pages"); shortcut: "Ctrl+P"; onTriggered: mainWindow.openScan() }
            Action { text: qsTr("&Ask"); shortcut: "Ctrl+K"; onTriggered: mainWindow.openAsk() }

            MenuSeparator {}

            Action { text: qsTr("&Settings"); shortcut: "Ctrl+,"; onTriggered: mainWindow.openSettings() }

            MenuSeparator {}

            Action { text: qsTr("E&xit"); onTriggered: mainWindow.openExit() }
        }

        Menu {
            title: qsTr("&Help")

            Action { text: qsTr("&Help"); shortcut: "F1"; onTriggered: mainWindow.openHelp() }
            Action { text: qsTr("&About"); onTriggered: mainWindow.openAbout() }
        }
    }

    ColumnLayout {
        anchors.centerIn: parent
        spacing: 28

        Label {
            text: qsTr("What would you like to do?")
            font.pixelSize: 26
            font.weight: Font.Light
            Layout.alignment: Qt.AlignHCenter
        }

        RowLayout {
            id: buttons

            // The buttons grow and shrink with the window
            readonly property real side: Math.max(260, Math.min((mainWindow.width - 140) / 2, mainWindow.height - 280, 460))

            spacing: 36
            Layout.alignment: Qt.AlignHCenter

            ImageButton {
                objectName: "trainButton"
                text: qsTr("Train")
                description: qsTr("Give BinderMind your documents and notes")
                picture: "qrc:/qt/qml/BinderMind/resources/images/train.svg"
                Layout.preferredWidth: buttons.side
                Layout.preferredHeight: buttons.side * 0.94
                onClicked: mainWindow.openTrain()
            }

            ImageButton {
                objectName: "askButton"
                text: qsTr("Ask")
                description: qsTr("Get answers, guidance and step-by-step help")
                picture: "qrc:/qt/qml/BinderMind/resources/images/ask.svg"
                topColor: "#37598a"
                bottomColor: "#1c3157"
                Layout.preferredWidth: buttons.side
                Layout.preferredHeight: buttons.side * 0.94
                onClicked: mainWindow.openAsk()
            }
        }

        // What is missing before the first answer
        RowLayout {
            spacing: 12
            opacity: LocalModels.installed ? 0 : 1
            Layout.alignment: Qt.AlignHCenter

            Label {
                text: LocalModels.downloading ? qsTr("The language model is being downloaded: %1 %").arg(Math.floor(LocalModels.progress * 100))
                                              : qsTr("BinderMind needs a language model before it can answer.")
            }

            PushButton {
                text: qsTr("Choose a model")
                highlighted: true
                visible: !LocalModels.downloading
                enabled: !LocalModels.installed
                onClicked: mainWindow.openSettings()
            }
        }
    }

    footer: ToolBar {
        Material.foreground: "white"
        implicitHeight: 34

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            spacing: 18

            Label {
                text: Trainer.error.length > 0 ? qsTr("The knowledge cannot be used: %1").arg(Trainer.error) : Trainer.status
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.pixelSize: 12
                Layout.fillWidth: true
            }

            Label {
                objectName: "cpuTemperature"
                text: qsTr("CPU: %1").arg(mainWindow.degrees(Temperatures.cpu))
                color: Temperatures.cpu >= mainWindow.hotDegrees ? "#ffcc80" : "white"
                font.pixelSize: 12
                font.bold: Temperatures.cpu >= mainWindow.hotDegrees

                HoverHandler { id: cpuHover }
                ToolTip.visible: cpuHover.hovered
                ToolTip.text: Temperatures.cpu < 0 ? qsTr("This computer does not tell the temperature of the processor.")
                              : Temperatures.cpuIsZone ? qsTr("Temperature near the processor, from a sensor of the computer")
                                                       : qsTr("Temperature of the processor chip")
            }

            Label {
                objectName: "gpuTemperature"
                text: qsTr("GPU: %1").arg(mainWindow.degrees(Temperatures.gpu))
                color: Temperatures.gpu >= mainWindow.hotDegrees ? "#ffcc80" : "white"
                font.pixelSize: 12
                font.bold: Temperatures.gpu >= mainWindow.hotDegrees

                HoverHandler { id: gpuHover }
                ToolTip.visible: gpuHover.hovered
                ToolTip.text: Temperatures.gpu < 0 ? qsTr("The graphics card does not tell its temperature.")
                                                   : qsTr("Temperature of the graphics card")
            }

            Label {
                text: LocalModels.installed ? qsTr("Model: %1").arg(LocalModels.name) : qsTr("No model")
                font.pixelSize: 12
            }

            Image {
                source: "qrc:/qt/qml/BinderMind/resources/images/pronic_apps_logo.png"
                sourceSize.height: 40
                Layout.preferredHeight: 20
                Layout.preferredWidth: 20 * implicitWidth / Math.max(1, implicitHeight)
                fillMode: Image.PreserveAspectFit
                mipmap: true
            }
        }
    }
}
