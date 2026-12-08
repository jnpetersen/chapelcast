// Milestone 1 test screen: prove camera -> ChapelCast Camera -> Zoom, with audio via VB-CABLE.
// This is a diagnostic screen for the STS/tester, not the volunteer screen (that comes in milestone 2).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChapelCast

ApplicationWindow {
    id: win
    width: 1180
    height: 760
    minimumWidth: 1000
    minimumHeight: 680
    visible: true
    title: "ChapelCast " + app.version + " – Milestone 1 test build"
    color: "#0F1419"

    readonly property color panel: "#1A2129"
    readonly property color border: "#33404D"
    readonly property color text: "#E6EAEE"
    readonly property color muted: "#9AA5B1"
    readonly property color live: "#E5484D"
    readonly property color ok: "#3DD68C"
    readonly property color warn: "#F5A524"

    component StatusRow: RowLayout {
        property string label
        property string value
        property bool good: true
        spacing: 10
        Rectangle { width: 10; height: 10; radius: 5; color: good ? win.ok : win.warn; Layout.alignment: Qt.AlignTop; Layout.topMargin: 5 }
        ColumnLayout {
            spacing: 2
            Layout.fillWidth: true
            Label { text: label; color: win.muted; font.pixelSize: 12 }
            Label { text: value; color: win.text; font.pixelSize: 14; wrapMode: Text.Wrap; Layout.fillWidth: true }
        }
    }

    component BigButton: Button {
        id: bb
        property color fill: win.panel
        property color edge: win.border
        implicitHeight: 64
        font.pixelSize: 20
        font.bold: true
        contentItem: Label { text: bb.text; font: bb.font; color: "white"; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        background: Rectangle { radius: 10; color: bb.down ? Qt.darker(bb.fill, 1.3) : bb.fill; border.color: bb.edge; border.width: 3 }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 24

        ColumnLayout {
            spacing: 12
            Layout.alignment: Qt.AlignTop

            RowLayout {
                spacing: 10
                Rectangle {
                    color: app.cameraLive ? win.live : win.warn
                    radius: 4
                    implicitWidth: liveLabel.implicitWidth + 16
                    implicitHeight: 24
                    Label { id: liveLabel; anchors.centerIn: parent; text: app.cameraLive ? "LIVE · CAMERA" : "STAND-BY SCREEN"; color: "white"; font.bold: true; font.pixelSize: 12 }
                }
                Label { text: "What Zoom sees"; color: win.muted; font.pixelSize: 13; font.bold: true }
            }

            Rectangle {
                implicitWidth: 704
                implicitHeight: 396
                color: "black"
                radius: 8
                border.color: app.cameraLive ? win.live : win.warn
                border.width: 4
                PreviewItem {
                    id: preview
                    anchors.fill: parent
                    anchors.margins: 4
                    Component.onCompleted: app.attachPreview(preview)
                }
            }

            Label { text: "Camera presets (recalled over NDI)"; color: win.muted; font.pixelSize: 13; font.bold: true; Layout.topMargin: 6 }
            GridLayout {
                columns: 9
                columnSpacing: 8
                Repeater {
                    model: 9
                    delegate: BigButton {
                        required property int index
                        text: String(30 + index)
                        implicitWidth: 70
                        implicitHeight: 52
                        font.pixelSize: 17
                        enabled: app.currentSource !== ""
                        onClicked: app.recallPreset(30 + index)
                    }
                }
            }
            Label {
                text: app.ptzSupported ? "This camera reports PTZ support." : "Camera has not reported PTZ support yet (presets are sent anyway)."
                color: win.muted; font.pixelSize: 12
            }
        }

        ColumnLayout {
            spacing: 14
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop

            Label { text: "Camera (NDI source)"; color: win.muted; font.pixelSize: 13; font.bold: true }
            RowLayout {
                spacing: 8
                Layout.fillWidth: true
                ComboBox {
                    id: sourceBox
                    model: app.sources
                    Layout.fillWidth: true
                    implicitHeight: 44
                    displayText: count === 0 ? "Searching for NDI cameras…" : currentText
                }
                BigButton {
                    text: "Connect"
                    implicitHeight: 44
                    implicitWidth: 110
                    font.pixelSize: 16
                    enabled: sourceBox.count > 0
                    onClicked: app.connectSource(sourceBox.currentText)
                }
            }

            BigButton {
                Layout.fillWidth: true
                text: app.muted ? "Muted" : "Mute"
                fill: app.muted ? win.live : win.panel
                edge: app.muted ? "#FF8A8E" : win.border
                onClicked: app.toggleMute()
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 54
                radius: 10
                color: win.panel
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 6
                    Label { text: "Zoom hears"; color: win.muted; font.pixelSize: 12 }
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 12
                        radius: 3
                        color: "#26303A"
                        Rectangle {
                            width: parent.width * Math.min(1, app.audioLevel)
                            height: parent.height
                            radius: 3
                            color: app.audioLevel > 0.9 ? win.live : app.audioLevel > 0.6 ? win.warn : win.ok
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: statusCol.implicitHeight + 24
                radius: 10
                color: win.panel
                ColumnLayout {
                    id: statusCol
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10
                    StatusRow { label: "NDI"; value: app.ndiStatus; good: app.ndiStatus.startsWith("NDI runtime") }
                    StatusRow { label: "Camera"; value: app.cameraStatus; good: app.cameraLive }
                    StatusRow { label: "ChapelCast Camera (virtual webcam)"; value: app.vcamStatus; good: app.vcamStatus === "Ready" }
                    StatusRow { label: "Zoom"; value: app.zoomStatus; good: app.zoomStatus.startsWith("An app") }
                    StatusRow { label: "Microphone (VB-CABLE)"; value: app.audioStatus; good: app.vbCableOk }
                }
            }

            RowLayout {
                spacing: 8
                Button { text: "Restart audio"; onClicked: app.restartAudio() }
                Button { text: "Open log folder"; onClicked: app.openLogFolder() }
            }
        }
    }
}
