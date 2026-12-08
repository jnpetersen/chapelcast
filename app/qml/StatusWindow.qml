// Status: everything a volunteer doesn't need on a Sunday, for the STS or whoever is fixing things.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

Window {
    id: sw
    width: 720
    height: 760
    minimumWidth: 600
    minimumHeight: 560
    title: "ChapelCast – Status"
    color: "#0F1419"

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
        ColumnLayout { id: inner; anchors.fill: parent; anchors.margins: 12; spacing: 8 }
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
                StatusRow { label: "NDI"; value: app.ndiStatus; good: app.ndiStatus.startsWith("NDI runtime") }
                StatusRow { label: "Camera"; value: app.cameraStatus + (app.currentSource !== "" ? " (" + app.currentSource + ")" : ""); good: app.cameraReceiving }
                StatusRow { label: "Camera control (PTZ)"; value: app.ptzSupported ? "The camera accepts presets" : "Not reported by the camera (presets are sent anyway)"; good: app.ptzSupported }
                StatusRow { label: "ChapelCast Camera"; value: app.vcamStatus; good: app.vcamOk }
                StatusRow { label: "Zoom"; value: app.zoomConnected ? "An app is using ChapelCast Camera" : "No app is using ChapelCast Camera right now"; good: app.zoomConnected }
                StatusRow { label: "Microphone"; value: app.audioStatus; good: app.vbCableOk }
                StatusRow { label: "Sacrament screen"; value: app.sacramentSummary + (app.sacramentWarning !== "" ? " – " + app.sacramentWarning : ""); good: app.sacramentWarning === "" }
                StatusRow { label: "Settings"; value: app.configError !== "" ? app.configError : app.configPath; good: app.configError === "" }
            }

            Heading { text: "Camera (NDI source)" }
            Box {
                RowLayout {
                    spacing: 8
                    Layout.fillWidth: true
                    ComboBox {
                        id: sourceBox
                        model: app.sources
                        Layout.fillWidth: true
                        implicitHeight: 40
                        displayText: count === 0 ? "Searching for NDI cameras…" : currentText
                        Component.onCompleted: currentIndex = Math.max(0, indexOfValue(app.currentSource))
                    }
                    Button {
                        text: "Use this camera"
                        implicitHeight: 40
                        enabled: sourceBox.count > 0
                        onClicked: app.connectSource(sourceBox.currentText)
                    }
                }
                Label {
                    text: "The camera is saved for this building and connected automatically from now on."
                    color: sw.muted; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true
                }
            }

            Heading { text: "Presets" }
            Box {
                Label {
                    text: app.presets.map(function (p, i) { return p.label + " → " + app.presetSendNumber(i) }).join("   ·   ")
                    color: sw.text; font.pixelSize: 13; wrapMode: Text.Wrap; Layout.fillWidth: true
                    // re-evaluate when the offset changes
                    property bool dep: app.presetFromZero
                }
                CheckBox {
                    text: "Camera counts presets from 0 (send one less than the number in the settings)"
                    checked: app.presetFromZero
                    onToggled: app.presetFromZero = checked
                    contentItem: Label { text: parent.text; color: sw.muted; font.pixelSize: 12; leftPadding: parent.indicator.width + 6; verticalAlignment: Text.AlignVCenter; wrapMode: Text.Wrap }
                }
                Label {
                    text: "Labels and preset numbers come from the settings file (later: the stake website)."
                    color: sw.muted; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true
                }
            }

            Heading { text: "Transitions" }
            Box {
                RowLayout {
                    spacing: 8
                    Label { text: "Crossfade (ms)"; color: sw.muted; font.pixelSize: 12 }
                    SpinBox {
                        from: 0; to: 3000; stepSize: 250
                        value: app.fadeMs
                        editable: true
                        implicitWidth: 130
                        onValueModified: app.fadeMs = value
                    }
                    Label { text: "Sacrament audio always fades out over 2 s"; color: sw.muted; font.pixelSize: 12 }
                }
            }

            Heading { text: "Tools" }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                Button { text: "Open settings file"; onClicked: app.openConfigFile() }
                Button { text: "Reload settings"; onClicked: app.reloadConfig() }
                Button { text: "Open media folder"; onClicked: app.openMediaFolder() }
                Button { text: "Open log folder"; onClicked: app.openLogFolder() }
                Button { text: "Restart audio"; onClicked: app.restartAudio() }
            }
            Label {
                text: "ChapelCast " + app.version + "  ·  Logs: " + app.logFolder
                color: "#5C6670"; font.pixelSize: 11; wrapMode: Text.Wrap; Layout.fillWidth: true
                Layout.bottomMargin: 16
            }
        }
    }
}
