import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Window
import BinderMind.Core

// Writes or changes a note
ApplicationWindow {
    id: dialog

    // Number of the note, 0 for a new one
    property var noteId: 0
    // Something was typed and not saved
    property bool modified: false

    title: noteId > 0 ? qsTr("Edit note") : qsTr("New note")
    width: 640
    height: 520
    minimumWidth: 420
    minimumHeight: 340
    modality: Qt.ApplicationModal
    flags: Qt.Dialog | Qt.WindowTitleHint | Qt.WindowCloseButtonHint

    Material.theme: Settings.darkMode ? Material.Dark : Material.Light
    Material.accent: Material.Teal
    color: Material.backgroundColor

    Component.onCompleted: {
        if (noteId > 0) {
            var note = Trainer.note(noteId)
            titleField.text = note.title
            bodyField.text = note.body
        }
        modified = false
        titleField.forceActiveFocus()
    }

    onClosing: function(close) {
        if (modified) {
            close.accepted = false
            confirm.ask(qsTr("Discard the changes?"), qsTr("What you typed is not saved."), function() {
                dialog.modified = false
                dialog.close()
            })
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        TextField {
            id: titleField
            objectName: "noteTitle"
            placeholderText: qsTr("Title")
            maximumLength: 200
            selectByMouse: true
            Layout.fillWidth: true
            onTextChanged: dialog.modified = true
        }

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true

            TextArea {
                id: bodyField
                objectName: "noteBody"
                placeholderText: qsTr("What should BinderMind know?")
                textFormat: TextEdit.PlainText
                wrapMode: TextArea.Wrap
                selectByMouse: true
                onTextChanged: dialog.modified = true
            }
        }

        RowLayout {
            spacing: 8
            Layout.alignment: Qt.AlignRight

            PushButton {
                text: qsTr("Save")
                highlighted: true
                enabled: titleField.text.trim().length > 0 && bodyField.text.trim().length > 0
                onClicked: {
                    Trainer.saveNote(dialog.noteId, titleField.text, bodyField.text)
                    dialog.modified = false
                    dialog.close()
                }
            }

            PushButton {
                text: qsTr("Cancel")
                onClicked: dialog.close()
            }
        }
    }

    ConfirmDialog {
        id: confirm
        width: 360
    }
}
