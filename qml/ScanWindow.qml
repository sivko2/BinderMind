import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window
import BinderMind.Core

// Reads pages from a scanner, pictures or PDF files. The user compares the text with the page,
// corrects it and saves it with the pictures of the page as a PDF file that is added to the training.
ApplicationWindow {
    id: window

    // Main window, which opens other windows
    property var host: null
    // The model can read pages
    readonly property bool ready: LocalModels.supported && LocalModels.installed && LocalModels.visionInstalled
    // The user typed a title, so it is not replaced by a suggestion
    property bool titled: false
    // The user draws a frame around a picture
    property bool framing: false
    // The text field is filled by the program
    property bool filling: false

    title: qsTr("Scan pages")
    width: Math.min(1120, Screen.desktopAvailableWidth)
    height: Math.min(760, Screen.desktopAvailableHeight)
    minimumWidth: 820
    minimumHeight: 480

    Material.theme: Settings.darkMode ? Material.Dark : Material.Light
    Material.accent: Material.Teal
    color: Material.backgroundColor

    // Text of the state of a page
    function stateText(state, message) {
        if (message.length > 0)
            return message
        return state === 0 ? qsTr("Not read yet") : state === 1 ? qsTr("Reading...") : state === 2 ? qsTr("Read") : qsTr("Failed")
    }

    // Shows the text of the chosen page
    function showText() {
        filling = true
        textField.text = list.currentItem ? list.currentItem.pageText : ""
        filling = false
    }

    // Suggests a title until the user types one
    function suggestTitle() {
        if (!titled)
            titleField.text = Pages.suggestedTitle
    }

    // Marks a picture on the page and puts it into the text, where the cursor is
    function addPicture(area) {
        var mark = Pages.addPicture(list.currentIndex, area)
        if (mark.length > 0) {
            textField.insert(textField.cursorPosition, "\n" + mark + "\n")
            framing = false
        }
    }

    function save() {
        if (Pages.save(titleField.text)) {
            titled = false
            suggestTitle()
        }
    }

    Component.onCompleted: {
        suggestTitle()
        showText()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        Label {
            text: qsTr("BinderMind reads printed and handwritten pages on this computer. Compare the text with the page, correct it, then save it as a PDF file for the training. Framed pictures are included.")
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }

        // What is missing before pages can be read
        Rectangle {
            visible: !window.ready
            color: Settings.darkMode ? "#4a3a10" : "#fff3cd"
            radius: 8
            implicitHeight: banner.implicitHeight + 16
            Layout.fillWidth: true

            RowLayout {
                id: banner
                anchors.fill: parent
                anchors.margins: 8
                anchors.leftMargin: 14
                spacing: 12

                Label {
                    text: !LocalModels.supported ? qsTr("The processor of this computer cannot run language models (it lacks AVX2).")
                          : LocalModels.checking ? qsTr("Checking the file...")
                          : LocalModels.downloading ? qsTr("Downloading: %1 %").arg(Math.floor(LocalModels.progress * 100))
                          : LocalModels.failed ? LocalModels.status
                          : !LocalModels.canSee ? qsTr("%1 cannot read pages. Choose a Qwen, Gemma 4 or Ministral model in the settings.").arg(LocalModels.name)
                          : !LocalModels.installed ? qsTr("Download a language model first.")
                          : qsTr("To read pages, %1 needs an additional file (%2).").arg(LocalModels.name).arg(LocalModels.visionSize)
                    textFormat: Text.PlainText
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                PushButton {
                    text: LocalModels.visionPartial ? qsTr("Continue") : qsTr("Download")
                    highlighted: true
                    visible: LocalModels.supported && LocalModels.installed && LocalModels.canSee && !LocalModels.downloading
                    onClicked: LocalModels.downloadVision()
                }

                PushButton {
                    text: qsTr("Cancel")
                    visible: LocalModels.downloading
                    onClicked: LocalModels.cancel()
                }

                PushButton {
                    text: qsTr("Settings")
                    visible: LocalModels.supported && !LocalModels.downloading && (!LocalModels.installed || !LocalModels.canSee)
                    onClicked: window.host.openSettings()
                }
            }
        }

        RowLayout {
            spacing: 8
            Layout.fillWidth: true

            PushButton {
                text: qsTr("Use the scanner")
                highlighted: true
                // Later, so the button is drawn as released before the scan window opens
                onClicked: Qt.callLater(function() { Pages.scan(window) })
            }

            PushButton {
                text: qsTr("Add pictures or PDF")
                highlighted: true
                onClicked: fileDialog.open()
            }

            BusyIndicator {
                running: Pages.busy
                visible: running
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
                Layout.leftMargin: 8
            }

            Label {
                text: Pages.status
                textFormat: Text.PlainText
                elide: Text.ElideRight
                opacity: 0.8
                Layout.fillWidth: true
            }

            PushButton {
                objectName: "readPages"
                text: Pages.busy ? qsTr("Stop") : qsTr("Read pages")
                highlighted: true
                enabled: Pages.busy || (window.ready && Pages.unread > 0 && !Asker.busy)
                onClicked: Pages.busy ? Pages.stop() : Pages.read()
            }
        }

        RowLayout {
            spacing: 12
            Layout.fillWidth: true
            Layout.fillHeight: true

            // Pages
            Rectangle {
                color: Settings.darkMode ? "#262626" : "#ffffff"
                radius: 10
                border.width: drop.containsDrag ? 3 : 1
                border.color: drop.containsDrag ? Material.accentColor : Material.dividerColor
                Layout.preferredWidth: 250
                Layout.fillHeight: true

                DropArea {
                    id: drop
                    anchors.fill: parent
                    keys: ["text/uri-list"]
                    onDropped: function(event) {
                        event.accept(Qt.CopyAction)
                        Pages.add(event.urls)
                    }
                }

                Label {
                    anchors.centerIn: parent
                    width: parent.width - 40
                    visible: list.count === 0
                    text: qsTr("No pages yet. Use the scanner, or drop photos (JPEG, PNG, BMP) and scanned PDF files here.")
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    opacity: 0.7
                }

                ListView {
                    id: list
                    anchors.fill: parent
                    anchors.margins: 6
                    clip: true
                    model: Pages
                    ScrollBar.vertical: ScrollBar { policy: list.contentHeight > list.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
                    onCurrentItemChanged: window.showText()

                    delegate: Rectangle {
                        id: entry

                        required property string name
                        required property string picture
                        required property int pageState
                        required property string message
                        required property string pageText
                        required property var pictures
                        required property int index

                        width: ListView.view.width - 14
                        height: 84
                        radius: 6
                        color: ListView.isCurrentItem ? (Settings.darkMode ? "#1f4a45" : "#d5efeb") : "transparent"

                        TapHandler { onTapped: list.currentIndex = entry.index }

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 6
                            spacing: 8

                            Image {
                                source: entry.picture
                                sourceSize: Qt.size(144, 144)
                                asynchronous: true
                                fillMode: Image.PreserveAspectFit
                                Layout.preferredWidth: 56
                                Layout.fillHeight: true
                            }

                            ColumnLayout {
                                spacing: 2
                                Layout.fillWidth: true

                                Label {
                                    text: entry.name
                                    textFormat: Text.PlainText
                                    elide: Text.ElideMiddle
                                    Layout.fillWidth: true
                                }

                                Label {
                                    text: window.stateText(entry.pageState, entry.message)
                                    textFormat: Text.PlainText
                                    wrapMode: Text.WordWrap
                                    maximumLineCount: 3
                                    elide: Text.ElideRight
                                    font.pixelSize: 11
                                    opacity: entry.pageState === 3 ? 1 : 0.7
                                    color: entry.pageState === 3 ? "#e53935" : window.Material.foreground
                                    Layout.fillWidth: true
                                }
                            }
                        }
                    }
                }
            }

            // Picture of the chosen page
            ColumnLayout {
                spacing: 4
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 100

                Rectangle {
                    color: Settings.darkMode ? "#1c1c1c" : "#e9ecec"
                    radius: 10
                    clip: true
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    Flickable {
                        id: view
                        anchors.fill: parent
                        anchors.margins: 6
                        clip: true
                        contentWidth: Math.max(width, picture.width)
                        contentHeight: Math.max(height, picture.height)
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar {}
                        ScrollBar.horizontal: ScrollBar {}

                        Image {
                            id: picture

                            // A click shows the page in the size of its points
                            property bool large: false
                            readonly property real fit: Math.min(view.width / Math.max(1, implicitWidth), view.height / Math.max(1, implicitHeight))

                            anchors.centerIn: parent
                            source: list.currentItem ? list.currentItem.picture : ""
                            sourceSize: Qt.size(1800, 1800)
                            asynchronous: true
                            mipmap: true
                            width: implicitWidth * (large ? Math.max(1, fit) : fit)
                            height: implicitHeight * (large ? Math.max(1, fit) : fit)

                            TapHandler {
                                enabled: !window.framing
                                onTapped: picture.large = !picture.large
                            }

                            HoverHandler { cursorShape: window.framing ? Qt.CrossCursor : Qt.PointingHandCursor }

                            // Pictures that go into the PDF file
                            Repeater {
                                model: list.currentItem ? list.currentItem.pictures : []

                                delegate: Rectangle {
                                    id: frame

                                    required property var modelData

                                    x: modelData.area.x * picture.width
                                    y: modelData.area.y * picture.height
                                    width: modelData.area.width * picture.width
                                    height: modelData.area.height * picture.height
                                    color: "transparent"
                                    border.width: 2
                                    border.color: "#00897b"

                                    Rectangle {
                                        width: Math.max(height, numberText.implicitWidth + 8)
                                        height: 18
                                        color: "#00897b"

                                        Text {
                                            id: numberText
                                            anchors.centerIn: parent
                                            text: frame.modelData.number
                                            color: "white"
                                            font.pixelSize: 11
                                        }
                                    }
                                }
                            }

                            // Draws a new frame
                            MouseArea {
                                id: framer
                                objectName: "framer"

                                property point start
                                property point end

                                anchors.fill: parent
                                enabled: window.framing
                                visible: enabled
                                preventStealing: true
                                onPressed: function(mouse) { start = end = Qt.point(mouse.x, mouse.y) }
                                onPositionChanged: function(mouse) {
                                    end = Qt.point(Math.max(0, Math.min(width, mouse.x)), Math.max(0, Math.min(height, mouse.y)))
                                }
                                onReleased: {
                                    window.addPicture(Qt.rect(Math.min(start.x, end.x) / width, Math.min(start.y, end.y) / height,
                                                              Math.abs(end.x - start.x) / width, Math.abs(end.y - start.y) / height))
                                    start = end = Qt.point(0, 0)
                                }

                                Rectangle {
                                    visible: framer.pressed
                                    x: Math.min(framer.start.x, framer.end.x)
                                    y: Math.min(framer.start.y, framer.end.y)
                                    width: Math.abs(framer.end.x - framer.start.x)
                                    height: Math.abs(framer.end.y - framer.start.y)
                                    color: "#3000897b"
                                    border.width: 2
                                    border.color: "#00897b"
                                }
                            }
                        }
                    }
                }

                RowLayout {
                    spacing: 4
                    enabled: list.currentItem !== null && list.currentItem.pageState !== 1
                    Layout.alignment: Qt.AlignHCenter

                    IconButton {
                        glyph: "\uE7AD"
                        hint: qsTr("Turn the page to the right")
                        onClicked: Pages.turn(list.currentIndex)
                    }

                    IconButton {
                        objectName: "framePicture"
                        glyph: "\uE7A8"
                        hint: window.framing ? qsTr("Stop framing") : qsTr("Frame a picture: drag over it, and it is added to the text at the cursor")
                        glyphColor: window.framing ? window.Material.accentColor : window.Material.foreground
                        onClicked: window.framing = !window.framing
                    }

                    IconButton {
                        glyph: "\uE72C"
                        hint: qsTr("Read this page again; its text is replaced")
                        enabled: window.ready && !Pages.busy && !Asker.busy
                        onClicked: Pages.readAgain(list.currentIndex)
                    }

                    IconButton {
                        glyph: "\uE74D"
                        hint: qsTr("Remove the page from the list")
                        onClicked: {
                            var row = list.currentIndex
                            if (textField.text.trim().length === 0)
                                Pages.remove(row)
                            else
                                confirm.ask(qsTr("Remove this page?"), qsTr("Its text is not saved and will be lost."), function() { Pages.remove(row) })
                        }
                    }
                }
            }

            // Text of the chosen page
            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 100

                TextArea {
                    id: textField
                    objectName: "pageText"
                    placeholderText: qsTr("Text of the page")
                    textFormat: TextEdit.PlainText
                    wrapMode: TextArea.Wrap
                    selectByMouse: true
                    readOnly: list.currentItem === null || list.currentItem.pageState === 1
                    onTextChanged: if (!window.filling && list.currentIndex >= 0) Pages.setText(list.currentIndex, text)
                }
            }
        }

        RowLayout {
            spacing: 8
            Layout.fillWidth: true

            TextField {
                id: titleField
                objectName: "scanTitle"
                placeholderText: qsTr("Title of the document")
                maximumLength: 200
                selectByMouse: true
                Layout.fillWidth: true
                // An empty field is filled with suggestions again
                onTextEdited: window.titled = text.length > 0
            }

            PushButton {
                objectName: "savePages"
                text: qsTr("Save and train")
                highlighted: true
                enabled: !Pages.busy && Pages.written > 0 && titleField.text.trim().length > 0
                onClicked: {
                    if (Pages.unread > 0)
                        confirm.ask(qsTr("Save without all pages?"), qsTr("%1 page(s) are not read yet. They are left out and removed from the list.").arg(Pages.unread), window.save)
                    else
                        window.save()
                }
            }
        }

        RowLayout {
            spacing: 8
            Layout.fillWidth: true

            Label {
                id: notice
                text: qsTr("Models make mistakes, above all with handwriting. Check names and numbers.")
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
                font.pixelSize: 12
                opacity: 0.8
                Layout.fillWidth: true
            }

            PushButton {
                text: qsTr("Open the folder")
                flat: true
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("Shows the saved PDF files")
                onClicked: Pages.openFolder()
            }

            PushButton {
                text: qsTr("Close")
                onClicked: window.close()
            }
        }
    }

    Connections {
        target: Pages
        function onNotice(text) { notice.text = text }
        function onChanged() { window.suggestTitle() }
        function onTextChanged(row) {
            if (row === list.currentIndex)
                Qt.callLater(window.showText)
        }
    }

    ConfirmDialog { id: confirm }

    FileDialog {
        id: fileDialog
        title: qsTr("Add pictures or PDF")
        fileMode: FileDialog.OpenFiles
        nameFilters: Pages.nameFilters
        onAccepted: Pages.add(selectedFiles)
    }
}
