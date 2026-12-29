import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Window
import BinderMind.Core

// Window for questions: the conversation and a field for the next question
ApplicationWindow {
    id: window

    // Main window, which opens other windows
    property var host: null
    // The view follows the answer until the user scrolls up
    property bool following: true

    title: qsTr("Ask BinderMind")
    width: Math.min(960, Screen.desktopAvailableWidth)
    height: Math.min(760, Screen.desktopAvailableHeight)
    minimumWidth: 560
    minimumHeight: 420

    Material.theme: Settings.darkMode ? Material.Dark : Material.Light
    Material.accent: Material.Teal
    color: Material.backgroundColor

    // Asks the typed question
    function send() {
        if (Asker.ask(questionField.text)) {
            questionField.clear()
            following = true
        }
    }

    Component.onCompleted: questionField.forceActiveFocus()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // Without a model nothing can be answered
        Rectangle {
            visible: !LocalModels.installed || !LocalModels.supported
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
                          : LocalModels.downloading ? qsTr("The language model is being downloaded: %1 %").arg(Math.floor(LocalModels.progress * 100))
                          : qsTr("Download a language model first. After that, everything works without the internet.")
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                PushButton {
                    text: qsTr("Settings")
                    visible: LocalModels.supported
                    onClicked: window.host.openSettings()
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(parent.width - 60, 520)
                visible: Asker.count === 0
                spacing: 10

                Image {
                    source: "qrc:/qt/qml/BinderMind/resources/icons/BinderMind.svg"
                    sourceSize: Qt.size(72, 72)
                    Layout.alignment: Qt.AlignHCenter
                }

                Label {
                    text: qsTr("Ask anything. BinderMind looks into your documents and notes first and adds what the language model knows.")
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    opacity: 0.8
                    Layout.fillWidth: true
                }
            }

            ListView {
                id: conversation
                anchors.fill: parent
                clip: true
                spacing: 18
                model: Asker
                // Answers of very different height would make the view jump
                cacheBuffer: 20000
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: conversation.contentHeight > conversation.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }

                onContentHeightChanged: if (window.following) Qt.callLater(positionViewAtEnd)
                onMovementEnded: window.following = atYEnd

                delegate: Column {
                    id: entry

                    required property string question
                    required property string answer
                    required property var sources
                    required property string message
                    required property string stats
                    required property int index
                    readonly property bool running: Asker.busy && index === Asker.count - 1

                    width: ListView.view.width - 16
                    spacing: 8

                    Rectangle {
                        anchors.right: parent.right
                        width: Math.min(questionText.implicitWidth + 28, parent.width * 0.8)
                        height: questionText.height + 20
                        radius: 14
                        color: Settings.darkMode ? "#1f4a45" : "#d5efeb"

                        TextEdit {
                            id: questionText
                            x: 14
                            y: 10
                            width: parent.width - 28
                            text: entry.question
                            textFormat: TextEdit.PlainText
                            wrapMode: TextEdit.Wrap
                            readOnly: true
                            selectByMouse: true
                            color: window.Material.foreground
                            selectionColor: window.Material.accentColor
                            font.pixelSize: 14
                        }
                    }

                    TextEdit {
                        width: parent.width
                        visible: entry.answer.length > 0
                        text: entry.answer
                        textFormat: TextEdit.RichText
                        wrapMode: TextEdit.Wrap
                        readOnly: true
                        selectByMouse: true
                        color: window.Material.foreground
                        selectionColor: window.Material.accentColor
                    }

                    // Tokens and time, counted while the model works
                    Label {
                        width: parent.width
                        text: entry.stats
                        textFormat: Text.PlainText
                        wrapMode: Text.WordWrap
                        opacity: 0.7
                        font.pixelSize: 12
                    }

                    RowLayout {
                        visible: entry.running
                        spacing: 10

                        BusyIndicator {
                            running: entry.running
                            Layout.preferredWidth: 26
                            Layout.preferredHeight: 26
                        }

                        Label {
                            text: Asker.status
                            opacity: 0.8
                        }
                    }

                    Label {
                        width: parent.width
                        visible: entry.message.length > 0
                        text: entry.message
                        textFormat: Text.PlainText
                        wrapMode: Text.WordWrap
                        opacity: 0.8
                        font.italic: true
                    }

                    // Sources in the order of their numbers, and the button that copies the answer
                    Flow {
                        width: parent.width
                        spacing: 6
                        visible: !entry.running && entry.answer.length > 0

                        IconButton {
                            glyph: "\uE8C8"
                            hint: qsTr("Copy the answer")
                            implicitWidth: 28
                            implicitHeight: 28
                            onClicked: Asker.copy(entry.index)
                        }

                        Repeater {
                            model: entry.sources

                            delegate: AbstractButton {
                                id: chip

                                required property var modelData
                                required property int index

                                height: 28
                                padding: 0
                                width: Math.min(chipText.implicitWidth, entry.width)
                                scale: down ? 0.94 : 1
                                Accessible.name: chipText.text
                                onClicked: window.host.openSource(modelData)

                                Behavior on scale { NumberAnimation { duration: 200 } }

                                background: Rectangle {
                                    radius: 14
                                    color: window.Material.accentColor
                                    opacity: chip.down ? 0.55 : chip.hovered ? 0.3 : 0.15

                                    Behavior on opacity { NumberAnimation { duration: 200 } }
                                }

                                contentItem: Label {
                                    id: chipText
                                    leftPadding: 10
                                    rightPadding: 10
                                    text: "[" + (chip.index + 1) + "] " + chip.modelData.title + (chip.modelData.place ? ", " + chip.modelData.place : "")
                                    textFormat: Text.PlainText
                                    elide: Text.ElideMiddle
                                    font.pixelSize: 12
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }
                        }
                    }
                }
            }
        }

        RowLayout {
            spacing: 8
            Layout.fillWidth: true

            ScrollView {
                Layout.fillWidth: true
                Layout.maximumHeight: 140

                TextArea {
                    id: questionField
                    objectName: "question"
                    placeholderText: Asker.blocked ? qsTr("Pages are being read. You can ask when that is done.") : qsTr("Your question")
                    textFormat: TextEdit.PlainText
                    wrapMode: TextArea.Wrap
                    selectByMouse: true

                    // Enter asks, Shift+Enter starts a new line
                    Keys.onPressed: function(event) {
                        if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && !(event.modifiers & Qt.ShiftModifier)) {
                            event.accepted = true
                            window.send()
                        }
                    }
                }
            }

            PushButton {
                text: Asker.busy ? qsTr("Stop") : qsTr("Ask")
                highlighted: true
                enabled: Asker.busy || (!Asker.blocked && questionField.text.trim().length > 0 && LocalModels.installed && LocalModels.supported)
                onClicked: Asker.busy ? Asker.stop() : window.send()
            }
        }

        RowLayout {
            spacing: 8
            Layout.fillWidth: true

            Label {
                text: qsTr("Language models make mistakes. Check important answers in the sources.")
                font.pixelSize: 12
                opacity: 0.7
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            PushButton {
                text: qsTr("New conversation")
                flat: true
                enabled: Asker.count > 0
                onClicked: Asker.clear()
            }

            PushButton {
                text: qsTr("Close")
                onClicked: window.close()
            }
        }
    }
}
