import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Window
import BinderMind.Core

// Shows a passage of the knowledge that was used for an answer
Window {
    id: dialog

    // Passage: title, place, text and path
    property var source: ({})

    title: qsTr("Source")
    width: 620
    height: 460
    minimumWidth: 420
    minimumHeight: 300
    modality: Qt.ApplicationModal
    flags: Qt.Dialog | Qt.WindowTitleHint | Qt.WindowCloseButtonHint

    Material.theme: Settings.darkMode ? Material.Dark : Material.Light
    Material.accent: Material.Teal
    color: Material.backgroundColor

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 10

        Label {
            text: dialog.source.title + (dialog.source.place ? ", " + dialog.source.place : "")
            textFormat: Text.PlainText
            font.pixelSize: 16
            font.weight: Font.DemiBold
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        ScrollView {
            id: scroll
            contentWidth: availableWidth
            Layout.fillWidth: true
            Layout.fillHeight: true

            TextArea {
                width: scroll.availableWidth
                text: dialog.source.text
                textFormat: TextEdit.PlainText
                readOnly: true
                selectByMouse: true
                wrapMode: TextArea.Wrap
            }
        }

        RowLayout {
            spacing: 8
            Layout.fillWidth: true

            Label {
                id: problem
                color: "#e53935"
                Layout.fillWidth: true
            }

            PushButton {
                text: qsTr("Open the file")
                visible: dialog.source.path.length > 0
                onClicked: problem.text = Asker.openSource(dialog.source.path) ? "" : qsTr("The file cannot be opened.")
            }

            PushButton {
                text: qsTr("Close")
                highlighted: true
                onClicked: dialog.close()
            }
        }
    }
}
