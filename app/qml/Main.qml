// The volunteer screen: what Zoom sees, Camera / Sacrament / Mute, the camera presets, and a camera check
// while the sacrament screen is on. Everything technical lives in the Setup, Settings and Status windows.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChapelCast

DarkWindow {
    id: win
    width: 1280
    height: 800
    minimumWidth: 1120
    minimumHeight: 720
    visible: true
    title: "ChapelCast" + (app.wardName !== "" ? " – " + app.wardName : "")

    readonly property color panel: "#1A2129"
    readonly property color border: "#33404D"
    readonly property color text: "#E6EAEE"
    readonly property color muted: "#9AA5B1"
    readonly property color live: "#E5484D"
    readonly property color ok: "#3DD68C"
    readonly property color warn: "#F5A524"
    readonly property color sacrament: "#F5A524"
    readonly property color airColor: app.onAir === "camera" ? live : app.onAir === "sacrament" ? sacrament : "#6B7785"

    // The most important problem, if any. Shown as a banner over the top bar so nothing below moves.
    readonly property var banner: {
        if (!app.cameraIsLocal && !app.ndiOk)
            return { level: "bad", setup: true, text: "No camera yet. Click here to choose one, or to finish the setup." }
        if (app.requested === "camera" && app.onAir === "standby" && app.currentSource === "")
            return { level: "bad", setup: true, text: "No camera yet. Click here to choose the chapel camera." }
        if (app.requested === "camera" && app.onAir === "standby")
            return { level: "bad", text: "Camera lost – Zoom is showing “We’ll be right back”. " + (app.cameraIsLocal
                       ? "Check the camera’s cable, and that Zoom isn’t using it directly; it will come back by itself."
                       : "Check the camera’s power and network cable; it will come back by itself.") }
        if (!app.soundOk)
            return app.currentSound === ""
                 ? { level: "warn", setup: true, text: "Zoom won’t hear the chapel: no microphone is connected for this camera. Click here to choose one." }
                 : { level: "warn", setup: true, text: "No sound is coming from the microphone. Click here to check it." }
        if (!app.vcamOk)
            return { level: "bad", setup: true, text: "Zoom can’t see ChapelCast yet. Click here to finish the setup." }
        if (!app.vbCableOk)
            return { level: "bad", setup: true, text: "Zoom can’t hear ChapelCast yet. Click here to finish the setup." }
        if (app.setup.cableIsDefaultSpeaker)
            return { level: "warn", setup: true, text: "Windows is using VB-CABLE as its speaker, so Zoom’s own sound would echo into the meeting. Click here to fix it." }
        if (app.configError !== "")
            return { level: "warn", text: app.configError }
        if (app.sacramentWarning !== "")
            return { level: "warn", text: app.sacramentWarning }
        return null
    }

    function showStatus() { statusWindow.present() }

    component BigButton: Button {
        id: bb
        property color fill: win.panel
        property color edge: win.border
        property color label: "white"
        implicitHeight: 76
        font.pixelSize: 24
        font.bold: true
        contentItem: Label {
            text: bb.text; font: bb.font; color: bb.enabled ? bb.label : "#5C6670"
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle { radius: 10; color: bb.down ? Qt.darker(bb.fill, 1.3) : bb.fill; border.color: bb.edge; border.width: 3 }
    }

    component SmallButton: Button {
        id: sb
        implicitHeight: 34
        font.pixelSize: 13
        contentItem: Label { text: sb.text; font: sb.font; color: win.text; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        background: Rectangle { radius: 6; color: sb.down ? "#26303A" : "transparent"; border.color: win.border; border.width: 1 }
    }

    component Dot: RowLayout {
        property string label
        property bool good: true
        spacing: 6
        Rectangle { width: 8; height: 8; radius: 4; color: good ? win.ok : win.live }
        Label { text: label; color: win.muted; font.pixelSize: 12 }
    }

    // ---- top bar (the banner sits on top of it) ----------------------------------------------
    Rectangle {
        id: topBar
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 56
        color: win.panel
        RowLayout {
            id: topBarRow
            anchors.fill: parent
            anchors.leftMargin: 20
            anchors.rightMargin: 14
            spacing: 12
            Label { text: "ChapelCast"; color: win.text; font.pixelSize: 18; font.bold: true }
            Label {
                text: [app.wardName, app.buildingName].filter(function (s) { return s !== "" }).join(" · ")
                color: win.muted; font.pixelSize: 14
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            SmallButton { id: sacramentButton; text: "Sacrament screen…"; onClicked: sacramentPanel.openPanel() }
            SmallButton { text: "Settings"; onClicked: settingsWindow.present() }
            SmallButton { text: "Setup"; onClicked: setupWindow.present() }
            SmallButton { text: "Status"; onClicked: win.showStatus() }
        }
        // Covers the name area only, so the two buttons stay usable.
        Rectangle {
            anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
            width: topBarRow.x + sacramentButton.x - 12
            visible: win.banner !== null
            color: win.banner && win.banner.level === "bad" ? win.live : win.warn
            Label {
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                text: win.banner ? win.banner.text : ""
                color: win.banner && win.banner.level === "bad" ? "white" : "#1A1206"
                font.pixelSize: 15; font.bold: true
                verticalAlignment: Text.AlignVCenter
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: win.banner && win.banner.setup ? setupWindow.present() : win.showStatus()
            }
        }
    }

    // ---- main area ---------------------------------------------------------------------------
    RowLayout {
        anchors { left: parent.left; right: parent.right; top: topBar.bottom; bottom: statusBar.top; margins: 20 }
        spacing: 24

        // What Zoom sees + presets
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 10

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
                        text: app.onAir === "camera" ? "ON ZOOM · CAMERA" : app.onAir === "sacrament" ? "ON ZOOM · SACRAMENT" : "ON ZOOM · BE RIGHT BACK"
                        color: app.onAir === "sacrament" ? "#1A1206" : "white"
                        font.bold: true
                        font.pixelSize: 12
                    }
                }
                Label { text: "What Zoom sees"; color: win.muted; font.pixelSize: 13; font.bold: true }
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Rectangle {
                    // largest 16:9 box that fits
                    width: Math.min(parent.width, parent.height * 16 / 9)
                    height: width * 9 / 16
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
            }

            Label {
                text: "Camera presets"
                color: win.muted; font.pixelSize: 13; font.bold: true
                visible: app.presets.length > 0 && !app.cameraIsLocal
            }
            GridLayout {
                Layout.fillWidth: true
                columns: 5
                columnSpacing: 10
                rowSpacing: 10
                visible: app.presets.length > 0 && !app.cameraIsLocal
                Repeater {
                    model: app.presets
                    delegate: BigButton {
                        required property var modelData
                        required property int index
                        text: modelData.label
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        implicitHeight: 56
                        font.pixelSize: 17
                        enabled: app.currentSource !== ""
                        onClicked: app.recallPreset(index)
                    }
                }
            }
        }

        // Controls + camera check
        ColumnLayout {
            Layout.preferredWidth: 360
            Layout.maximumWidth: 360
            Layout.fillHeight: true
            spacing: 12

            BigButton {
                text: "Camera"
                Layout.fillWidth: true
                fill: app.requested === "camera" ? "#3A1C1F" : win.panel
                edge: app.requested === "camera" ? win.live : win.border
                onClicked: app.goCamera()
            }
            BigButton {
                text: "Sacrament"
                Layout.fillWidth: true
                fill: app.requested === "sacrament" ? win.sacrament : win.panel
                edge: app.requested === "sacrament" ? win.sacrament : win.border
                label: app.requested === "sacrament" ? "#1A1206" : "white"
                onClicked: app.goSacrament()
            }
            BigButton {
                text: app.muted ? "Muted – tap to unmute" : "Mute"
                Layout.fillWidth: true
                font.pixelSize: app.muted ? 20 : 24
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
                    Label { text: app.muted ? "Zoom hears nothing (muted)" : "Zoom hears"; color: app.muted ? win.live : win.muted; font.pixelSize: 12 }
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

            Item { Layout.fillHeight: true; Layout.minimumHeight: 4 }

            // Camera check: only while the camera is not on Zoom, so volunteers can fix the shot first.
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                visible: app.onAir !== "camera"
                Label {
                    text: "Camera check – not on Zoom"
                    color: win.warn; font.pixelSize: 13; font.bold: true
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: width * 9 / 16
                    color: "black"
                    radius: 6
                    border.width: 3
                    border.color: win.ok
                    PreviewItem {
                        id: cameraPreview
                        anchors.fill: parent
                        anchors.margins: 3
                        Component.onCompleted: app.attachCameraPreview(cameraPreview)
                    }
                    Label {
                        anchors.centerIn: parent
                        visible: !app.cameraReceiving
                        text: app.currentSource === "" ? "No camera yet" : "No picture from the camera"
                        color: win.muted; font.pixelSize: 14
                    }
                }
                Label {
                    text: app.cameraIsLocal ? "Check the shot, then press Camera." : "Use the presets to set the shot, then press Camera."
                    color: win.muted; font.pixelSize: 12
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }
        }
    }

    // ---- status bar --------------------------------------------------------------------------
    Rectangle {
        id: statusBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 34
        color: win.panel
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            spacing: 22
            Dot { label: app.cameraReceiving ? "Camera" : "Camera not connected"; good: app.cameraReceiving }
            Dot { label: app.zoomConnected ? "Zoom is using ChapelCast Camera" : "Zoom camera not in use"; good: app.vcamOk && app.zoomConnected }
            Dot { label: "Microphone"; good: app.vbCableOk }
            Label {
                text: "Sacrament screen: " + app.sacramentSummary
                color: win.muted; font.pixelSize: 12
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            Label { text: "v" + app.version; color: "#5C6670"; font.pixelSize: 12 }
        }
        MouseArea { anchors.fill: parent; onClicked: win.showStatus() }
    }

    StatusWindow { id: statusWindow }
    SettingsWindow { id: settingsWindow }
    SetupWindow { id: setupWindow }
    ScreenBuilder { id: screenBuilder; onSaved: function (id, use) { sacramentPanel.screenSaved(id, use) } }
    SacramentPanel { id: sacramentPanel; builder: screenBuilder }

    // First run, or something was uninstalled: open Setup by itself.
    Timer { interval: 800; running: true; onTriggered: if (!app.setup.allOk) setupWindow.present() }
}
