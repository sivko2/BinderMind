import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

// Big button with a picture, a title and a line of text. Like PushButton it shrinks and is lit up
// by a click, then fades back, so also a very short click can be seen
AbstractButton {
    id: control

    // Picture above the title
    property url picture
    // Line below the title
    property string description: ""
    // Colours of the background, from top to bottom
    property color topColor: "#00897b"
    property color bottomColor: "#00574b"

    // Strength of the click effect (1 = pressed, 0 = none)
    property real flash: 0

    implicitWidth: 360
    implicitHeight: 340
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    scale: 1 - 0.05 * flash
    Accessible.name: text
    Accessible.description: description

    onDownChanged: {
        if (down) {
            fade.stop()
            flash = 1
        } else {
            fade.start()
        }
    }

    NumberAnimation {
        id: fade
        target: control
        property: "flash"
        to: 0
        duration: 300
        easing.type: Easing.OutQuad
    }

    background: Rectangle {
        radius: 24
        border.width: control.visualFocus ? 4 : 0
        border.color: "#ffd54f"
        gradient: Gradient {
            GradientStop { position: 0; color: control.topColor }
            GradientStop { position: 1; color: control.bottomColor }
        }

        // Light under the mouse and after a click
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: "white"
            opacity: Math.max(control.hovered ? 0.08 : 0, 0.3 * control.flash)
        }
    }

    contentItem: Item {
        Image {
            id: image
            anchors.top: parent.top
            anchors.topMargin: 20
            anchors.horizontalCenter: parent.horizontalCenter
            height: parent.height - title.height - line.height - 62
            width: parent.width - 48
            source: control.picture
            sourceSize: Qt.size(width, height)
            fillMode: Image.PreserveAspectFit
        }

        Text {
            id: title
            anchors.bottom: line.top
            anchors.bottomMargin: 4
            width: parent.width
            text: control.text
            color: "white"
            font.pixelSize: 32
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
        }

        Text {
            id: line
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 22
            x: 20
            width: parent.width - 40
            text: control.description
            color: "white"
            opacity: 0.85
            font.pixelSize: 14
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
        }
    }
}
