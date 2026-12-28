// Settings: names, camera, presets and wording. Everything is stored on this computer.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

DarkWindow {
    id: win
    width: 700
    height: 780
    minimumWidth: 600
    minimumHeight: 520
    title: "ChapelCast \u2013 Settings"
    visible: false

    readonly property color muted: "#9AA5B1"
    property bool failed: false

    // Presets belong to one NDI camera. Edits are kept per camera until Save, also when the camera is changed here.
    ListModel { id: presets }
    property string editing: ""   // NDI name of the camera whose presets are listed
    property var edits: ({})
    property bool fromZero: false
    property bool always: false
    property bool canMove: false
    readonly property string presetCamera: app.presetCamera
    onPresetCameraChanged: if (visible) { stash(); showPresets() }

    function stash() {
        if (editing === "") return
        const list = []
        for (let i = 0; i < presets.count; ++i) list.push({ label: presets.get(i).label, number: presets.get(i).number })
        edits[editing] = { presets: list, fromZero: fromZero, always: always }
    }
    function showPresets() {
        editing = app.presetCamera
        presets.clear()
        if (editing === "") return
        const saved = app.cameraSetup(editing)
        const s = edits[editing] || saved
        for (const p of s.presets) presets.append({ label: p.label, number: p.number })
        fromZero = s.fromZero
        always = s.always
        canMove = saved.canMove
    }
    Connections {
        target: app
        function onPresetsChanged() { if (win.editing !== "") win.canMove = app.cameraSetup(win.editing).canMove }
    }

    function present() {
        if (!visible) load()
        show(); raise(); requestActivate()
    }
    function presentZoom() { present(); zoomLink.forceActiveFocus() }
    function load() {
        wardName.text = app.wardName
        buildingName.text = app.buildingName
        zoomLink.text = app.zoomLink
        sacramentText.text = app.sacramentText
        standbyText.text = app.standbyText
        slideSeconds.value = app.slideSeconds
        fade.value = app.fadeMs
        edits = {}
        editing = ""
        showPresets()
        failed = false
    }
    function save() {
        stash()
        failed = !app.saveSettings({ wardName: wardName.text, buildingName: buildingName.text, zoomLink: zoomLink.text,
                                     sacramentText: sacramentText.text, standbyText: standbyText.text,
                                     slideSeconds: slideSeconds.value, fadeMs: fade.value, cameras: edits })
        if (!failed) close()
    }

    component Heading: Label { font.pixelSize: 15; font.bold: true; Layout.topMargin: 10 }
    component Small: Label { color: win.muted; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true }
    component Field: TextField { Layout.fillWidth: true; implicitHeight: 36; selectByMouse: true }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            clip: true
            ColumnLayout {
                x: 20
                width: parent.width - 40
                spacing: 8

                Rectangle {
                    visible: app.configError !== ""
                    Layout.fillWidth: true; Layout.topMargin: 16
                    implicitHeight: errCol.implicitHeight + 24
                    radius: 10; color: "#3A2E16"
                    ColumnLayout {
                        id: errCol
                        anchors.fill: parent; anchors.margins: 12
                        Label { text: app.configError; wrapMode: Text.Wrap; Layout.fillWidth: true }
                        ActionButton { text: "Start a fresh settings file (keeps a backup)"; onClicked: { app.resetBrokenSettings(); win.load() } }
                    }
                }

                Heading { text: "Shown at the top of ChapelCast"; Layout.topMargin: 16 }
                GridLayout {
                    columns: 2
                    columnSpacing: 12
                    Layout.fillWidth: true
                    Label { text: "Ward"; color: win.muted }
                    Field { id: wardName; placeholderText: "Optional" }
                    Label { text: "Building"; color: win.muted }
                    Field { id: buildingName; placeholderText: "Optional" }
                }

                Heading { text: "Zoom webinar" }
                Small {
                    text: "Use a Zoom webinar, scheduled as a recurring webinar with no end date (in Zoom: Recurring webinar, Recurrence: No Fixed Time). The link then stays the same every week, so you only need to save it here once."
                }
                Field {
                    id: zoomLink
                    readonly property bool valid: text.trim() === "" || app.findZoomLink(text) !== ""
                    Accessible.name: "Zoom webinar link"
                    placeholderText: "Paste the webinar link, for example https://zoom.us/j/…"
                }
                Small {
                    text: zoomLink.valid ? "Start Zoom opens this link. To start the webinar, Zoom must be signed in as its host on this computer."
                                         : "That isn\u2019t a Zoom link. Copy it from the webinar\u2019s page on zoom.us, or from the invitation."
                    color: zoomLink.valid ? win.muted : "#FF8A8E"
                }

                Heading { text: "Chapel camera" }
                CameraPicker { Layout.fillWidth: true }

                Heading { text: "Listening on this computer" }
                Small { text: "Where the Listen button plays the chapel sound. It never changes what Zoom hears." }
                DevicePick {
                    Accessible.name: "Listen on"
                    model: app.speakers
                    current: app.currentSpeaker
                    placeholder: "The chosen device isn’t connected"
                    onChosen: function (key) { app.chooseSpeaker(key) }
                }

                Heading { visible: win.editing !== ""; text: "Preset buttons for this camera" }
                Small {
                    visible: win.editing !== ""
                    text: win.editing + " has its own buttons; other cameras keep theirs. Give each a name and the preset number stored in the camera. Up to 9."
                }
                Small {
                    visible: win.editing !== "" && !win.canMove
                    color: "#F5A524"
                    text: "This camera hasn\u2019t said that it can move, so its buttons are hidden. If you know it can, tick \u201cAlways show\u201d."
                }
                Repeater {
                    model: presets
                    delegate: RowLayout {
                        id: row
                        required property int index
                        required property string label
                        required property int number
                        Layout.fillWidth: true
                        spacing: 8
                        Field {
                            text: row.label
                            maximumLength: 24
                            onTextEdited: presets.setProperty(row.index, "label", text)
                        }
                        SpinBox {
                            from: 0; to: 99; editable: true; implicitWidth: 120; implicitHeight: 36
                            value: row.number
                            onValueModified: presets.setProperty(row.index, "number", value)
                        }
                        ActionButton { text: "\u25B2"; enabled: row.index > 0; onClicked: presets.move(row.index, row.index - 1, 1) }
                        ActionButton { text: "\u25BC"; enabled: row.index < presets.count - 1; onClicked: presets.move(row.index, row.index + 1, 1) }
                        ActionButton { text: "Remove"; onClicked: presets.remove(row.index) }
                    }
                }
                ActionButton {
                    visible: win.editing !== ""
                    text: "Add a preset"
                    enabled: presets.count < 9
                    onClicked: presets.append({ label: "Preset " + (presets.count + 1),
                                                number: presets.count > 0 ? Math.min(99, presets.get(presets.count - 1).number + 1) : 1 })
                }
                CheckBox {
                    visible: win.editing !== ""
                    text: "This camera counts presets from 0 (every button is one off)"
                    checked: win.fromZero
                    onToggled: win.fromZero = checked
                }
                CheckBox {
                    visible: win.editing !== "" && (!win.canMove || win.always)
                    text: "Always show the preset buttons for this camera"
                    checked: win.always
                    onToggled: win.always = checked
                }

                Heading { text: "Words" }
                GridLayout {
                    columns: 2
                    columnSpacing: 12
                    Layout.fillWidth: true
                    Label { text: "On sacrament pictures"; color: win.muted }
                    Field { id: sacramentText }
                    Label { text: "When the camera is lost"; color: win.muted }
                    Field { id: standbyText }
                }

                Heading { text: "Timing" }
                GridLayout {
                    columns: 2
                    columnSpacing: 12
                    Label { text: "Seconds per picture"; color: win.muted }
                    SpinBox { id: slideSeconds; from: 3; to: 600; editable: true; implicitHeight: 36 }
                    Label { text: "Crossfade (milliseconds)"; color: win.muted }
                    SpinBox { id: fade; from: 0; to: 3000; stepSize: 250; editable: true; implicitHeight: 36 }
                }

                Heading { text: "New versions" }
                CheckBox {
                    text: "Tell me when there is a new version (asks GitHub; nothing installs by itself)"
                    checked: app.updates.automatic
                    onToggled: app.updates.automatic = checked
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 16
                    spacing: 10
                    ActionButton {
                        text: app.updates.available ? "See the new version" : "Check now"
                        enabled: app.updates.state !== "checking"
                        onClicked: app.updates.available ? updateWindow.present() : app.updates.check()
                    }
                    Small {
                        text: "You have " + app.version + ". " + (app.updates.available ? "Version " + app.updates.version + " is available."
                              : app.updates.state === "checking" ? "Checking…" : app.updates.message)
                    }
                }
            }
        }

        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: "#33404D" }
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 14
            spacing: 8
            Label { text: win.failed ? "The settings could not be saved." : ""; color: "#E5484D"; Layout.fillWidth: true }
            ActionButton { text: "Cancel"; onClicked: win.close() }
            ActionButton { text: "Save"; primary: true; enabled: app.configError === "" && zoomLink.valid; onClicked: win.save() }
        }
    }
}
