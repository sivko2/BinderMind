import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Window
import BinderMind.Core

// Settings window. Values are stored in HKCU\Software\BinderMind\BinderMind and every
// change is applied to the background functionality immediately.
ApplicationWindow {
    id: dialog

    title: qsTr("Settings")
    width: 580
    height: 520
    minimumWidth: 480
    minimumHeight: 360
    modality: Qt.ApplicationModal
    flags: Qt.Dialog | Qt.WindowTitleHint | Qt.WindowCloseButtonHint

    Material.theme: Settings.darkMode ? Material.Dark : Material.Light
    Material.accent: Material.Teal
    color: Material.backgroundColor

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        ScrollView {
            id: scroll

            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            // The scroll bar gets its own lane on the right (its width plus a gap),
            // so it never lies over the switches or drop boxes
            rightPadding: ScrollBar.vertical.width + 12
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ScrollBar.vertical.policy: ScrollBar.AlwaysOn
            ScrollBar.vertical.interactive: true

            ColumnLayout {
                // Content fills the space left of the scroll bar lane
                width: scroll.availableWidth - 20
                x: 20
                spacing: 6

                Item { implicitHeight: 12; Layout.fillWidth: true }

                Label {
                    text: qsTr("General")
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    color: Material.accentColor
                }

                RowLayout {
                    Layout.fillWidth: true

                    ColumnLayout {
                        spacing: 0
                        Layout.fillWidth: true

                        Label { text: qsTr("Start at login") }

                        Label {
                            text: qsTr("Windows starts BinderMind in the system tray after you log in.")
                            wrapMode: Text.WordWrap
                            opacity: 0.7
                            font.pixelSize: 12
                            Layout.fillWidth: true
                        }
                    }

                    Switch {
                        objectName: "startAtLogin"
                        checked: Settings.startAtLogin
                        Accessible.name: qsTr("Start at login")
                        onToggled: Settings.startAtLogin = checked
                    }
                }

                RowLayout {
                    Layout.fillWidth: true

                    ColumnLayout {
                        spacing: 0
                        Layout.fillWidth: true

                        Label { text: qsTr("Dark mode") }

                        Label {
                            text: qsTr("Easier on the eyes in the evening.")
                            wrapMode: Text.WordWrap
                            opacity: 0.7
                            font.pixelSize: 12
                            Layout.fillWidth: true
                        }
                    }

                    Switch {
                        objectName: "darkMode"
                        checked: Settings.darkMode
                        Accessible.name: qsTr("Dark mode")
                        onToggled: Settings.darkMode = checked
                    }
                }

                Label {
                    text: qsTr("LLM AI model")
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    color: Material.accentColor
                    Layout.topMargin: 14
                }

                Label {
                    text: qsTr("This computer: %1. The recommended models suit it best; the smaller ones are faster and need less memory, but answer less well.").arg(Computer.summary)
                    textFormat: Text.PlainText
                    wrapMode: Text.WordWrap
                    opacity: 0.7
                    font.pixelSize: 12
                    Layout.fillWidth: true
                }

                Label {
                    visible: !LocalModels.supported
                    text: qsTr("The processor of this computer cannot run the models (it lacks AVX2).")
                    color: "#e53935"
                    wrapMode: Text.WordWrap
                    font.pixelSize: 12
                    Layout.fillWidth: true
                }

                RowLayout {
                    Layout.fillWidth: true

                    ColumnLayout {
                        spacing: 0
                        Layout.fillWidth: true

                        Label { text: qsTr("CPU only") }

                        Label {
                            text: qsTr("The model runs on the processor and in the memory of the computer; the graphics card stays free. Answers are usually slower.")
                            wrapMode: Text.WordWrap
                            opacity: 0.7
                            font.pixelSize: 12
                            Layout.fillWidth: true
                        }
                    }

                    Switch {
                        objectName: "cpuOnly"
                        checked: Settings.cpuOnly
                        enabled: LocalModels.supported
                        Accessible.name: qsTr("CPU only")
                        onToggled: Settings.cpuOnly = checked
                    }
                }

                ComboBox {
                    objectName: "model"
                    model: LocalModels.names
                    // A new list must not change the choice
                    onModelChanged: currentIndex = Qt.binding(function() { return LocalModels.current })
                    currentIndex: LocalModels.current
                    enabled: LocalModels.supported && !LocalModels.downloading
                    Accessible.name: qsTr("LLM AI model")
                    onActivated: function(index) { LocalModels.current = index }
                    Layout.fillWidth: true
                }

                Label {
                    text: LocalModels.advice
                    wrapMode: Text.WordWrap
                    font.pixelSize: 12
                    Layout.fillWidth: true
                }

                ProgressBar {
                    visible: LocalModels.downloading || (LocalModels.partial && !LocalModels.installed)
                    value: LocalModels.progress
                    indeterminate: LocalModels.checking
                    Layout.fillWidth: true
                }

                RowLayout {
                    spacing: 8
                    Layout.fillWidth: true

                    Label {
                        text: LocalModels.status.length > 0 ? LocalModels.status
                              : LocalModels.downloading ? qsTr("Downloading: %1 %").arg(Math.floor(LocalModels.progress * 100))
                              : LocalModels.installed ? qsTr("The model is ready.")
                              : LocalModels.partial ? qsTr("Partly downloaded: %1 %").arg(Math.floor(LocalModels.progress * 100))
                              : qsTr("The model is not downloaded yet.")
                        textFormat: Text.PlainText
                        color: LocalModels.failed ? "#e53935" : Material.foreground
                        wrapMode: Text.WordWrap
                        font.pixelSize: 12
                        Layout.fillWidth: true
                    }

                    PushButton {
                        text: LocalModels.partial ? qsTr("Continue") : qsTr("Download")
                        highlighted: true
                        visible: !LocalModels.installed && !LocalModels.downloading
                        enabled: LocalModels.supported
                        onClicked: LocalModels.download()
                    }

                    PushButton {
                        text: qsTr("Cancel")
                        visible: LocalModels.downloading
                        onClicked: LocalModels.cancel()
                    }

                    PushButton {
                        text: qsTr("Delete")
                        visible: !LocalModels.downloading && (LocalModels.installed || LocalModels.partial)
                        onClicked: confirm.ask(qsTr("Delete this model?"),
                                               qsTr("%1 will be deleted from the disk. You can download it again.").arg(LocalModels.name),
                                               function() { LocalModels.remove() })
                    }
                }

                // Additional file that lets the model read scanned pages
                RowLayout {
                    spacing: 8
                    visible: LocalModels.supported && !LocalModels.downloading
                    Layout.fillWidth: true

                    Label {
                        text: !LocalModels.canSee ? qsTr("Scanned pages: this model cannot read them. Qwen, Gemma 4 and Ministral can.")
                              : LocalModels.visionInstalled ? qsTr("Scanned pages: this model can read them.")
                              : qsTr("Scanned pages: to read them, this model needs an additional file (%1).").arg(LocalModels.visionSize)
                        wrapMode: Text.WordWrap
                        font.pixelSize: 12
                        Layout.fillWidth: true
                    }

                    PushButton {
                        objectName: "downloadVision"
                        text: LocalModels.visionPartial ? qsTr("Continue") : qsTr("Download")
                        visible: LocalModels.installed && LocalModels.canSee && !LocalModels.visionInstalled
                        onClicked: LocalModels.downloadVision()
                    }
                }

                Label {
                    text: qsTr("Models are downloaded from Hugging Face, who then see your internet address and which model you chose. Your documents, notes and questions never leave this computer.")
                    wrapMode: Text.WordWrap
                    opacity: 0.7
                    font.pixelSize: 12
                    Layout.fillWidth: true
                }

                Item { implicitHeight: 16; Layout.fillWidth: true }
            }
        }

        Rectangle {
            implicitHeight: 1
            color: Material.dividerColor
            Layout.fillWidth: true
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 12

            Item { Layout.fillWidth: true }

            PushButton {
                text: qsTr("Close")
                highlighted: true
                onClicked: dialog.close()
            }
        }
    }

    ConfirmDialog { id: confirm }
}
