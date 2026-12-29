import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window
import BinderMind.Core

// Training window: the documents and notes BinderMind knows
ApplicationWindow {
    id: window

    // Main window, which opens other windows
    property var host: null

    title: qsTr("Train BinderMind")
    width: Math.min(900, Screen.desktopAvailableWidth)
    height: Math.min(680, Screen.desktopAvailableHeight)
    minimumWidth: 640
    minimumHeight: 420

    Material.theme: Settings.darkMode ? Material.Dark : Material.Light
    Material.accent: Material.Teal
    color: Material.backgroundColor

    // Text of the state of an entry
    function stateText(state, pieces, message) {
        if (state === 0)
            return qsTr("Waiting")
        if (state === 2)
            return message
        return pieces === 1 ? qsTr("Trained, 1 passage") : qsTr("Trained, %1 passages").arg(pieces)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        Label {
            text: qsTr("Add the documents and notes BinderMind should know. They are read on this computer and never leave it.")
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }

        RowLayout {
            spacing: 8
            Layout.fillWidth: true

            PushButton {
                text: qsTr("Add files")
                highlighted: true
                onClicked: fileDialog.open()
            }

            PushButton {
                text: qsTr("Add folder")
                highlighted: true
                onClicked: folderDialog.open()
            }

            PushButton {
                text: qsTr("Write a note")
                highlighted: true
                onClicked: window.host.openNote(0)
            }

            PushButton {
                text: qsTr("Scan pages")
                highlighted: true
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("Reads printed and handwritten pages from a scanner, photos or scanned PDF files")
                onClicked: window.host.openScan()
            }

            Item { Layout.fillWidth: true }

            PushButton {
                text: qsTr("Train again")
                enabled: !Trainer.training && Trainer.count > 0
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("Reads changed files again")
                onClicked: Trainer.trainAgain()
            }
        }

        RowLayout {
            spacing: 12
            Layout.fillWidth: true

            Label {
                text: Trainer.error.length > 0 ? Trainer.error : Trainer.status
                textFormat: Text.PlainText
                color: Trainer.error.length > 0 ? "#e53935" : Material.foreground
                wrapMode: Text.WordWrap
                Layout.fillWidth: !progress.visible
            }

            ProgressBar {
                id: progress
                visible: Trainer.training
                from: 0
                to: Math.max(1, Trainer.count)
                value: Trainer.trained + Trainer.failures
                Layout.fillWidth: true
            }
        }

        Rectangle {
            color: Settings.darkMode ? "#262626" : "#ffffff"
            radius: 10
            border.width: drop.containsDrag ? 3 : 1
            border.color: drop.containsDrag ? Material.accentColor : Material.dividerColor
            Layout.fillWidth: true
            Layout.fillHeight: true

            DropArea {
                id: drop
                anchors.fill: parent
                keys: ["text/uri-list"]
                onDropped: function(event) {
                    // The files stay where they are, also when Explorer offers to move them
                    event.accept(Qt.CopyAction)
                    Trainer.add(event.urls)
                }
            }

            Label {
                anchors.centerIn: parent
                width: parent.width - 80
                visible: list.count === 0
                text: qsTr("Nothing here yet. Drop files or folders here, or use the buttons above.\n\nPDF, Word (docx), OpenDocument (odt), HTML, Markdown, text, CSV, JSON, XML and YAML files can be read.")
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                opacity: 0.7
            }

            ListView {
                id: list
                anchors.fill: parent
                anchors.margins: 6
                clip: true
                model: Trainer
                ScrollBar.vertical: ScrollBar { policy: list.contentHeight > list.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }

                delegate: Rectangle {
                    id: entry

                    required property var itemId
                    required property bool isNote
                    required property string title
                    required property string path
                    required property int trainingState
                    required property string message
                    required property int pieces
                    required property int index

                    width: ListView.view.width - 14
                    height: 56
                    radius: 6
                    color: index % 2 === 0 ? "transparent" : (Settings.darkMode ? "#10ffffff" : "#08000000")

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 4
                        spacing: 10

                        Text {
                            text: entry.isNote ? "\uE70B" : "\uE8A5"
                            font.family: "Segoe Fluent Icons"
                            font.pixelSize: 20
                            color: entry.trainingState === 2 ? "#e53935" : entry.trainingState === 1 ? window.Material.accentColor : window.Material.hintTextColor
                        }

                        ColumnLayout {
                            spacing: 1
                            Layout.fillWidth: true

                            Label {
                                text: entry.title
                                textFormat: Text.PlainText
                                elide: Text.ElideMiddle
                                Layout.fillWidth: true
                            }

                            Label {
                                text: window.stateText(entry.trainingState, entry.pieces, entry.message)
                                      + (entry.isNote || entry.trainingState === 2 ? "" : "  \u2022  " + entry.path)
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                font.pixelSize: 11
                                opacity: entry.trainingState === 2 ? 1 : 0.65
                                color: entry.trainingState === 2 ? "#e53935" : window.Material.foreground
                                Layout.fillWidth: true
                            }
                        }

                        IconButton {
                            visible: entry.isNote
                            glyph: "\uE70F"
                            hint: qsTr("Edit the note")
                            onClicked: window.host.openNote(entry.itemId)
                        }

                        IconButton {
                            glyph: "\uE74D"
                            hint: entry.isNote ? qsTr("Delete the note") : qsTr("Forget the document")
                            onClicked: {
                                var id = entry.itemId
                                confirm.ask(entry.isNote ? qsTr("Delete this note?") : qsTr("Forget this document?"),
                                            entry.isNote ? qsTr("\u201C%1\u201D cannot be brought back.").arg(entry.title)
                                                         : qsTr("BinderMind will not know \u201C%1\u201D any more. The file itself stays.").arg(entry.title),
                                            function() { Trainer.remove(id) })
                            }
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true

            Label {
                id: notice
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
                opacity: 0.8
                Layout.fillWidth: true
            }

            PushButton {
                text: qsTr("Close")
                onClicked: window.close()
            }
        }
    }

    Timer {
        id: noticeTimer
        interval: 6000
        onTriggered: notice.text = ""
    }

    Connections {
        target: Trainer
        function onNotice(text) {
            notice.text = text
            noticeTimer.restart()
        }
    }

    ConfirmDialog { id: confirm }

    FileDialog {
        id: fileDialog
        title: qsTr("Add files")
        fileMode: FileDialog.OpenFiles
        nameFilters: Trainer.nameFilters
        onAccepted: Trainer.add(selectedFiles)
    }

    FolderDialog {
        id: folderDialog
        title: qsTr("Add folder")
        onAccepted: Trainer.add([selectedFolder])
    }
}
