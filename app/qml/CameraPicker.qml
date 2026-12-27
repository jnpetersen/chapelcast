import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Choose the chapel camera: an NDI camera on the network, or one connected to this computer (USB,
// built-in, HDMI capture card), which also needs a microphone. Saved, and used from then on.
ColumnLayout {
    id: cp
    spacing: 6

    component Pick: ComboBox {
        id: box
        property string current        // key in use
        property string placeholder
        signal chosen(string key)
        Layout.fillWidth: true
        implicitHeight: 36
        textRole: "name"
        valueRole: "key"
        displayText: currentIndex >= 0 ? currentText : placeholder
        function follow() { currentIndex = indexOfValue(current) }
        onCurrentChanged: follow()
        onModelChanged: follow()
        Component.onCompleted: follow()
        onActivated: if (currentValue !== current) chosen(currentValue)
    }

    Pick {
        Accessible.name: "Camera"
        model: app.cameras
        current: app.currentCamera
        placeholder: app.currentSource !== "" ? app.currentSource
                   : count > 0 ? "Choose a camera\u2026"
                   : app.ndiOk ? "Looking for cameras\u2026" : "No USB or built-in camera found. NDI cameras need the NDI Runtime."
        enabled: count > 0
        onChosen: function (key) { app.chooseCamera(key) }
    }
    Label {
        text: app.cameraStatus
        color: app.cameraReceiving ? "#3DD68C" : "#9AA5B1"
        font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true
    }

    ColumnLayout {
        visible: app.cameraIsLocal
        spacing: 6
        Layout.fillWidth: true
        Label { text: "Chapel sound comes from"; font.pixelSize: 13; Layout.topMargin: 4 }
        Pick {
            Accessible.name: "Chapel sound"
            model: app.sounds
            current: app.currentSound
            placeholder: "Choose a microphone or sound input\u2026"
            onChosen: function (key) { app.chooseSound(key) }
        }
        Label {
            text: app.soundStatus
            color: app.soundOk ? "#3DD68C" : "#F5A524"
            font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true
        }
    }
}
