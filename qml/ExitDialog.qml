import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Window
import BinderMind.Core

// Yes / No question before BinderMind exits
Window {
    id: dialog

    title: qsTr("Exit BinderMind")
    width: 420
    // Fits the text
    height: Math.max(220, column.implicitHeight + 40)
    minimumWidth: 420
    minimumHeight: height
    maximumWidth: 420
    maximumHeight: height
    modality: Qt.ApplicationModal
    flags: Qt.Dialog | Qt.WindowTitleHint | Qt.WindowCloseButtonHint

    Material.theme: Settings.darkMode ? Material.Dark : Material.Light
    Material.accent: Material.Teal
    color: Material.backgroundColor

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: 20
        spacing: 10

        RowLayout {
            spacing: 14
            Layout.fillWidth: true

            Image {
                source: "qrc:/qt/qml/BinderMind/resources/icons/BinderMind.svg"
                sourceSize: Qt.size(48, 48)
                Layout.alignment: Qt.AlignTop
            }

            ColumnLayout {
                spacing: 4
                Layout.fillWidth: true

                Label {
                    text: qsTr("Do you really want to exit BinderMind?")
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                Label {
                    visible: Pages.count > 0
                    text: qsTr("There are scanned pages that are not saved. They will be lost.")
                    color: "#e53935"
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                Label {
                    text: qsTr("The conversation is not kept. Training goes on at the next start; a download can be continued in the settings. Your knowledge and the language models stay on this computer.")
                    wrapMode: Text.WordWrap
                    opacity: 0.8
                    Layout.fillWidth: true
                }
            }
        }

        Item { Layout.fillHeight: true }

        RowLayout {
            spacing: 8
            Layout.alignment: Qt.AlignRight

            PushButton {
                text: qsTr("Yes")
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
                onClicked: Qt.quit()
            }

            PushButton {
                text: qsTr("No")
                // Selected by default
                highlighted: true
                focus: true
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
                onClicked: dialog.close()
            }
        }
    }
}
