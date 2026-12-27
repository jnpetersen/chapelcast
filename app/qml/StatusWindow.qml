// Status: what is working and what isn't, for whoever is fixing things.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

DarkWindow {
    id: sw
    visible: false
    width: 720
    height: 480
    minimumWidth: 600
    minimumHeight: 400
    title: "ChapelCast – Status"

    readonly property color panel: "#1A2129"
    readonly property color text: "#E6EAEE"
    readonly property color muted: "#9AA5B1"
    readonly property color ok: "#3DD68C"
    readonly property color bad: "#E5484D"

    component StatusRow: RowLayout {
        property string label
        property string value
        property bool good: true
        spacing: 10
        Layout.fillWidth: true
        Rectangle { width: 9; height: 9; radius: 5; color: good ? sw.ok : sw.bad; Layout.alignment: Qt.AlignTop; Layout.topMargin: 5 }
        Label {
            text: "<span style='color:#9AA5B1'>" + label + ":</span> " + value
            textFormat: Text.StyledText
            color: sw.text; font.pixelSize: 13; wrapMode: Text.Wrap; Layout.fillWidth: true
        }
    }
    component Heading: Label { color: sw.muted; font.pixelSize: 13; font.bold: true; Layout.topMargin: 8 }
    component Box: Rectangle {
        default property alias content: inner.data
        Layout.fillWidth: true
        implicitHeight: inner.implicitHeight + 24
        radius: 10
        color: sw.panel
        ColumnLayout { id: inner; x: 12; y: 12; width: parent.width - 24; spacing: 8 }
    }

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        ColumnLayout {
            x: 20
            width: parent.width - 40
            spacing: 8

            Heading { text: "Status"; Layout.topMargin: 16 }
            Box {
                StatusRow { visible: !app.cameraIsLocal; label: "NDI"; value: app.ndiStatus; good: app.ndiStatus.startsWith("NDI runtime") }
                StatusRow { label: "Camera"; value: app.cameraStatus + (app.currentSource !== "" ? " (" + app.currentSource + ")" : ""); good: app.cameraReceiving }
                StatusRow { visible: app.cameraIsLocal; label: "Chapel sound"; value: app.soundStatus; good: app.soundOk }
                StatusRow { visible: !app.cameraIsLocal; label: "Camera control (PTZ)"; value: app.ptzSupported ? "The camera accepts presets" : "Not reported by the camera (presets are sent anyway)"; good: app.ptzSupported }
                StatusRow { label: "ChapelCast Camera"; value: app.vcamStatus; good: app.vcamOk }
                StatusRow { label: "Zoom"; value: app.zoomConnected ? "An app is using ChapelCast Camera" : "No app is using ChapelCast Camera right now"; good: app.zoomConnected }
                StatusRow { label: "Microphone"; value: app.audioStatus; good: app.vbCableOk }
                StatusRow { label: "Sacrament screen"; value: app.sacramentSummary + (app.sacramentWarning !== "" ? " – " + app.sacramentWarning : ""); good: app.sacramentWarning === "" }
                StatusRow { label: "Settings"; value: app.configError !== "" ? app.configError : app.configPath; good: app.configError === "" }
            }

            Heading { text: "Tools" }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                ActionButton { text: "Open media folder"; onClicked: app.openMediaFolder() }
                ActionButton { text: "Open log folder"; onClicked: app.openLogFolder() }
                ActionButton { text: "Restart audio"; onClicked: app.restartAudio() }
            }
            Label {
                text: "ChapelCast " + app.version + "  ·  Logs: " + app.logFolder
                color: "#5C6670"; font.pixelSize: 11; wrapMode: Text.Wrap; Layout.fillWidth: true
                Layout.bottomMargin: 16
            }
        }
    }
}
