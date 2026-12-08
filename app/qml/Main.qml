// Milestone 1 test screen: prove camera -> ChapelCast Camera -> Zoom, with audio via VB-CABLE.
// This is a diagnostic screen for the STS/tester, not the volunteer screen (that comes in milestone 2).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import ChapelCast

ApplicationWindow {
    id: win
    width: 1180
    height: 860
    minimumWidth: 1000
    minimumHeight: 800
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
    readonly property color sacrament: "#F5A524"
    readonly property color airColor: app.onAir === "camera" ? live : app.onAir === "sacrament" ? sacrament : "#6B7785"

    component StatusRow: RowLayout {
        property string label
        property string value
        property bool good: true
        spacing: 10
        Rectangle { width: 9; height: 9; radius: 5; color: good ? win.ok : win.warn; Layout.alignment: Qt.AlignTop; Layout.topMargin: 5 }
        Label {
            text: "<span style='color:#9AA5B1'>" + label + ":</span> " + value
            textFormat: Text.StyledText
            color: win.text; font.pixelSize: 13; wrapMode: Text.Wrap; Layout.fillWidth: true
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
                    color: win.airColor
                    radius: 4
                    implicitWidth: liveLabel.implicitWidth + 16
                    implicitHeight: 24
                    Label {
                        id: liveLabel
                        anchors.centerIn: parent
                        text: app.onAir === "camera" ? "LIVE · CAMERA" : app.onAir === "sacrament" ? "LIVE · SACRAMENT" : "STAND-BY SCREEN"
                        color: app.onAir === "sacrament" ? "#1A1206" : "white"
                        font.bold: true
                        font.pixelSize: 12
                    }
                }
                Label { text: "What Zoom sees"; color: win.muted; font.pixelSize: 13; font.bold: true }
            }

            Rectangle {
                implicitWidth: 704
                implicitHeight: 396
                color: "black"
                radius: 8
                border.color: win.airColor
                border.width: 4
                PreviewItem {
                    id: preview
                    anchors.fill: parent
                    anchors.margins: 4
                    Component.onCompleted: app.attachPreview(preview)
                }
            }

            RowLayout {
                spacing: 12
                Layout.topMargin: 4
                BigButton {
                    text: "Camera"
                    implicitWidth: 226
                    implicitHeight: 72
                    font.pixelSize: 24
                    fill: app.requested === "camera" ? "#3A1C1F" : win.panel
                    edge: app.requested === "camera" ? win.live : win.border
                    onClicked: app.goCamera()
                }
                BigButton {
                    text: "Sacrament"
                    implicitWidth: 226
                    implicitHeight: 72
                    font.pixelSize: 24
                    fill: app.requested === "sacrament" ? win.sacrament : win.panel
                    edge: app.requested === "sacrament" ? win.sacrament : win.border
                    onClicked: app.goSacrament()
                }
                BigButton {
                    text: app.muted ? "Muted" : "Mute"
                    implicitWidth: 226
                    implicitHeight: 72
                    font.pixelSize: 24
                    fill: app.muted ? win.live : win.panel
                    edge: app.muted ? "#FF8A8E" : win.border
                    onClicked: app.toggleMute()
                }
            }

            RowLayout {
                spacing: 10
                Layout.topMargin: 6
                Label { text: "Camera presets"; color: win.muted; font.pixelSize: 13; font.bold: true }
                Item { Layout.fillWidth: true }
                Label { text: "First button sends"; color: win.muted; font.pixelSize: 12 }
                SpinBox {
                    from: 0; to: 91
                    value: app.presetFirst
                    editable: true
                    implicitWidth: 110
                    onValueModified: app.presetFirst = value
                }
                CheckBox {
                    text: "Camera counts from 0"
                    checked: app.presetFromZero
                    onToggled: app.presetFromZero = checked
                    contentItem: Label { text: parent.text; color: win.muted; font.pixelSize: 12; leftPadding: parent.indicator.width + 6; verticalAlignment: Text.AlignVCenter }
                }
            }
            GridLayout {
                columns: 9
                columnSpacing: 8
                Repeater {
                    model: 9
                    delegate: BigButton {
                        required property int index
                        text: String(app.presetFirst + index)
                        implicitWidth: 70
                        implicitHeight: 52
                        font.pixelSize: 17
                        enabled: app.currentSource !== ""
                        onClicked: app.recallPresetButton(index)
                        ToolTip.visible: hovered
                        ToolTip.text: "Sends NDI preset " + app.presetNumber(index)
                    }
                }
            }
            Label {
                text: (app.ptzSupported ? "This camera reports PTZ support." : "Camera has not reported PTZ support yet (presets are sent anyway).")
                      + (app.presetFromZero ? "  Buttons send one less than shown." : "")
                color: win.muted; font.pixelSize: 12
            }
        }

        ColumnLayout {
            spacing: 10
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop

            Label {
                readonly property bool onZoom: app.onAir === "camera"
                text: onZoom ? "Camera \u2013 on Zoom now" : "Camera \u2013 NOT on Zoom: check the shot before pressing Camera"
                color: onZoom ? win.muted : win.warn
                font.pixelSize: 13; font.bold: true
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: width * 9 / 16
                color: "black"
                radius: 6
                border.width: 3
                border.color: app.onAir === "camera" ? win.live : win.ok
                PreviewItem {
                    id: cameraPreview
                    anchors.fill: parent
                    anchors.margins: 3
                    Component.onCompleted: app.attachCameraPreview(cameraPreview)
                }
                Label {
                    anchors.centerIn: parent
                    visible: !app.cameraStatus.startsWith("Receiving")
                    text: app.currentSource === "" ? "No camera selected" : "No picture from the camera"
                    color: win.muted; font.pixelSize: 14
                }
            }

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

            Label { text: "Sacrament video (test)"; color: win.muted; font.pixelSize: 13; font.bold: true }
            RowLayout {
                spacing: 8
                Layout.fillWidth: true
                TextField {
                    id: fileField
                    Layout.fillWidth: true
                    implicitHeight: 40
                    text: app.sacramentFile
                    onEditingFinished: if (text !== app.sacramentFile) app.sacramentFile = text
                }
                Button { text: "Choose\u2026"; implicitHeight: 40; onClicked: fileDialog.open() }
            }
            Label { text: app.sacramentStatus; color: win.muted; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true }
            RowLayout {
                spacing: 8
                Label { text: "Crossfade (ms)"; color: win.muted; font.pixelSize: 12 }
                SpinBox {
                    from: 0; to: 3000; stepSize: 250
                    value: app.fadeMs
                    editable: true
                    implicitWidth: 130
                    onValueModified: app.fadeMs = value
                }
                Label { text: "Sacrament audio always fades out over 2 s"; color: win.muted; font.pixelSize: 12 }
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
                    spacing: 6
                    StatusRow { label: "NDI"; value: app.ndiStatus; good: app.ndiStatus.startsWith("NDI runtime") }
                    StatusRow { label: "Camera"; value: app.cameraStatus; good: app.cameraStatus.startsWith("Receiving") }
                    StatusRow { label: "ChapelCast Camera"; value: app.vcamStatus; good: app.vcamStatus === "Ready" }
                    StatusRow { label: "Zoom"; value: app.zoomStatus; good: app.zoomStatus.startsWith("An app") }
                    StatusRow { label: "Microphone"; value: app.audioStatus; good: app.vbCableOk }
                }
            }

            RowLayout {
                spacing: 8
                Button { text: "Restart audio"; onClicked: app.restartAudio() }
                Button { text: "Open log folder"; onClicked: app.openLogFolder() }
            }
        }
    }

    FileDialog {
        id: fileDialog
        title: "Choose the sacrament video"
        nameFilters: ["Videos (*.mp4 *.mov *.m4v *.mkv *.wmv)", "All files (*)"]
        onAccepted: app.setSacramentFileUrl(selectedFile)
    }
}
