// Make a sacrament screen: a photo or a plain colour, with words on top. The picture on the left is
// drawn by the same code as the final 1920x1080 image, so it is exactly what Zoom will show.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import ChapelCast

DarkWindow {
    id: sb
    width: 1240
    height: 800
    minimumWidth: 1000
    minimumHeight: 640
    title: "ChapelCast \u2013 Make a screen"
    visible: false

    signal saved(string id, bool use)

    readonly property color panel: "#1A2129"
    readonly property color muted: "#9AA5B1"
    readonly property color accent: "#F5A524"

    property string itemId: ""       // the screen being edited, "" for a new one
    property var design: ({ layers: [] })
    property int sel: 0
    property string problem: ""
    property bool dirty: false
    property var history: []
    property string lastEdit: ""
    readonly property var cur: design.layers && design.layers[sel] ? design.layers[sel] : null

    function openNew() { start("", app.sacramentText, app.newDesign()) }
    function openFor(item) { start(item.design ? item.id : "", item.design ? item.title : item.title + " with words", app.designFor(item.id)) }
    function start(id, title, d) {
        if (visible && dirty) { show(); raise(); requestActivate(); return }  // don't lose unsaved work
        itemId = id
        nameField.text = title
        design = d
        sel = 0
        history = []
        lastEdit = ""
        problem = ""
        dirty = false
        show(); raise(); requestActivate()
    }

    // ---- editing: every change makes a new design object, so the picture and controls follow ----
    function change(what, fn) {
        if (what !== lastEdit || !coalesce.running) history = history.concat([JSON.stringify(design)]).slice(-60)
        lastEdit = what
        coalesce.restart()
        const d = JSON.parse(JSON.stringify(design))
        fn(d)
        design = d
        dirty = true
    }
    function setD(key, value) { change("d." + key, function (d) { d[key] = value }) }
    function setL(key, value) { if (cur) change("l" + sel + "." + key, function (d) { d.layers[sb.sel][key] = value }) }
    function setLs(values) { if (cur) change("", function (d) { Object.assign(d.layers[sb.sel], values) }) }
    function undo() {
        if (history.length === 0) return
        const h = history.slice()
        design = JSON.parse(h.pop())
        history = h
        lastEdit = ""
        sel = Math.max(0, Math.min(sel, design.layers.length - 1))
    }
    function addText() {
        change("", function (d) {
            const l = app.newLayer("Your words")
            l.y = Math.min(0.9, 0.3 + 0.2 * d.layers.length)
            l.size = 64
            d.layers.push(l)
        })
        sel = design.layers.length - 1
        words.forceActiveFocus(); words.selectAll()
    }
    function save(use) {
        const id = app.saveDesign(itemId, nameField.text, design)
        if (id === "") { problem = "The screen could not be saved. Is the disk full, or the photo gone?"; return }
        itemId = id
        dirty = false
        close()
        saved(id, use)
    }
    function setPhoto(url) {
        const path = app.localPath(url)
        if (!app.canOpenPicture(path)) {
            problem = "That photo can\u2019t be opened. If it is an iPhone HEIC photo, save it as JPG in the Photos app first."
            return
        }
        problem = ""
        change("", function (d) { d.background = path; d.zoom = 1; d.panX = 0.5; d.panY = 0.5 })
    }

    Timer { id: coalesce; interval: 700 }
    Shortcut { sequences: [StandardKey.Undo]; onActivated: sb.undo() }

    onClosing: function (close) {
        if (dirty) { close.accepted = false; discardDialog.open() }
    }
    Dialog {
        id: discardDialog
        anchors.centerIn: parent
        modal: true
        title: "Close without saving?"
        standardButtons: Dialog.Discard | Dialog.Cancel
        Label { text: "Your changes to this screen will be lost." }
        onDiscarded: { sb.dirty = false; discardDialog.close(); sb.close() }
    }

    FileDialog {
        id: photoDialog
        title: "Choose a photo"
        nameFilters: ["Pictures (*.jpg *.jpeg *.png *.bmp *.gif *.webp)", "All files (*)"]
        onAccepted: sb.setPhoto(selectedFile)
    }
    ColorDialog {
        id: colorDialog
        property var apply: null
        onAccepted: if (apply) apply(selectedColor.toString())
        function pick(current, fn) { selectedColor = current; apply = fn; open() }
    }

    // ---- small building blocks ----
    component Heading: Label { font.pixelSize: 14; font.bold: true; Layout.topMargin: 8 }
    component Caption: Label { color: sb.muted; font.pixelSize: 12; Layout.preferredWidth: 78 }
    component Dial: RowLayout {
        id: dial
        property string label
        property real value
        property real from: 0
        property real to: 1
        property string unit: ""
        property real shown: value
        signal moved(real v)
        Layout.fillWidth: true
        Caption { text: dial.label }
        Slider {
            id: slider
            Layout.fillWidth: true
            implicitHeight: 28
            from: dial.from; to: dial.to; value: dial.value
            onMoved: dial.moved(value)
            Accessible.name: dial.label
            handle: Rectangle {
                x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
                y: slider.topPadding + (slider.availableHeight - height) / 2
                width: 18; height: 18; radius: 9
                color: slider.pressed ? "white" : "#C8D0D8"
                border.width: slider.visualFocus ? 3 : 0; border.color: "#3E7BD6"
            }
        }
        Label { text: Math.round(dial.shown) + dial.unit; color: sb.muted; font.pixelSize: 12; Layout.preferredWidth: 42; horizontalAlignment: Text.AlignRight }
    }
    component Swatches: RowLayout {
        id: sw
        property string label
        property string value
        property var colors: ["#ffffff", "#f3e3b3", "#f5c542", "#000000", "#1e2a3a", "#5b2333", "#23422f"]
        signal picked(string c)
        spacing: 5
        Caption { text: sw.label }
        Repeater {
            model: sw.colors
            delegate: Rectangle {
                required property string modelData
                width: 24; height: 24; radius: 12
                color: modelData
                border.width: sw.value.toLowerCase() === modelData ? 3 : 1
                border.color: sw.value.toLowerCase() === modelData ? sb.accent : "#5C6670"
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: sw.picked(parent.modelData) }
            }
        }
        ActionButton { text: "More\u2026"; implicitHeight: 26; leftPadding: 8; rightPadding: 8; onClicked: colorDialog.pick(sw.value, function (c) { sw.picked(c) }) }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ---- picture ----
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 18
            spacing: 12

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                DesignCanvas {
                    id: canvas
                    anchors.centerIn: parent
                    width: Math.min(parent.width, parent.height * 16 / 9)
                    height: width * 9 / 16
                    design: sb.design

                    DropArea { anchors.fill: parent; onDropped: function (d) { if (d.hasUrls && d.urls.length > 0) { d.accept(); sb.setPhoto(d.urls[0]) } } }

                    Rectangle {   // frame around the selected words (not part of the picture)
                        readonly property var r: canvas.layerRects[sb.sel]
                        visible: r !== undefined && sb.cur !== null
                        x: r ? r.x - 8 : 0; y: r ? r.y - 4 : 0
                        width: r ? r.width + 16 : 0; height: r ? r.height + 8 : 0
                        color: "transparent"
                        border.color: sb.accent; border.width: 1
                    }
                    Rectangle { visible: dragArea.snapX; width: 1; height: parent.height; x: parent.width / 2; color: sb.accent }
                    Rectangle { visible: dragArea.snapY; height: 1; width: parent.width; y: parent.height / 2; color: sb.accent }

                    MouseArea {
                        id: dragArea
                        anchors.fill: parent
                        property real dx: 0
                        property real dy: 0
                        property bool dragging: false
                        readonly property bool snapX: dragging && sb.cur !== null && sb.cur.x === 0.5
                        readonly property bool snapY: dragging && sb.cur !== null && sb.cur.y === 0.5
                        cursorShape: Qt.SizeAllCursor
                        onPressed: function (m) {
                            const hit = canvas.layerAt(m.x, m.y)
                            if (hit < 0) return
                            sb.sel = hit
                            dragging = true
                            dx = sb.cur.x - m.x / width
                            dy = sb.cur.y - m.y / height
                        }
                        onPositionChanged: function (m) {
                            if (!dragging) return
                            let x = Math.max(0, Math.min(1, m.x / width + dx))
                            let y = Math.max(0, Math.min(1, m.y / height + dy))
                            if (Math.abs(x - 0.5) < 0.012) x = 0.5   // snap to the middle
                            if (Math.abs(y - 0.5) < 0.015) y = 0.5
                            sb.change("move", function (d) { d.layers[sb.sel].x = x; d.layers[sb.sel].y = y })
                        }
                        onReleased: { dragging = false; sb.lastEdit = "" }
                        onCanceled: dragging = false
                    }
                }
            }

            RowLayout {
                spacing: 8
                Label { text: "Drag the words to move them.  Quick looks:"; color: sb.muted; font.pixelSize: 13 }
                ActionButton { text: "Soft shadow"; enabled: sb.cur !== null; onClicked: sb.setLs({ color: "#ffffff", shadow: true, shadowColor: "#000000", shadowOpacity: 0.8, shadowBlur: 14, shadowDistance: 6, outline: 0, band: false }) }
                ActionButton { text: "Glow"; enabled: sb.cur !== null; onClicked: sb.setLs({ color: "#ffffff", shadow: true, shadowColor: "#000000", shadowOpacity: 1, shadowBlur: 34, shadowDistance: 0, outline: 0, band: false }) }
                ActionButton { text: "Outline"; enabled: sb.cur !== null; onClicked: sb.setLs({ color: "#ffffff", shadow: false, outline: 5, outlineColor: "#000000", band: false }) }
                ActionButton { text: "Band"; enabled: sb.cur !== null; onClicked: sb.setLs({ color: "#ffffff", shadow: false, outline: 0, band: true, bandFull: true, bandColor: "#000000", bandOpacity: 0.6, size: 72, y: 0.8 }) }
                Item { Layout.fillWidth: true }
                ActionButton { text: "Undo"; enabled: sb.history.length > 0; onClicked: sb.undo() }
            }
        }

        // ---- tools ----
        Rectangle {
            Layout.preferredWidth: 380
            Layout.fillHeight: true
            color: sb.panel
            ColumnLayout {
                anchors.fill: parent
                spacing: 0
                ScrollView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    contentWidth: availableWidth
                    clip: true
                    ColumnLayout {
                        x: 16
                        width: parent.width - 32
                        spacing: 7

                        Heading { text: "Background"; Layout.topMargin: 14 }
                        RowLayout {
                            spacing: 8
                            ActionButton { text: sb.design.background ? "Change photo\u2026" : "Choose a photo\u2026"; primary: !sb.design.background; onClicked: photoDialog.open() }
                            ActionButton { text: "No photo"; visible: !!sb.design.background; onClicked: sb.setD("background", "") }
                        }
                        ColumnLayout {
                            visible: !!sb.design.background
                            Layout.fillWidth: true
                            spacing: 4
                            CheckBox { text: "Fill the whole screen"; checked: sb.design.fill !== false; onToggled: sb.setD("fill", checked) }
                            Dial { label: "Zoom"; from: 1; to: 4; value: sb.design.zoom || 1; shown: value * 100; unit: "%"; onMoved: function (v) { sb.setD("zoom", v) } }
                            Dial { label: "Left / right"; value: sb.design.panX === undefined ? 0.5 : sb.design.panX; shown: value * 100; unit: "%"; onMoved: function (v) { sb.setD("panX", v) } }
                            Dial { label: "Up / down"; value: sb.design.panY === undefined ? 0.5 : sb.design.panY; shown: value * 100; unit: "%"; onMoved: function (v) { sb.setD("panY", v) } }
                            Dial { label: "Darken"; to: 0.9; value: sb.design.dim || 0; shown: value * 100; unit: "%"; onMoved: function (v) { sb.setD("dim", v) } }
                        }
                        Swatches {
                            visible: !sb.design.background || sb.design.fill === false
                            label: "Color"; value: sb.design.bgColor || "#1e2a3a"
                            colors: ["#1e2a3a", "#000000", "#23422f", "#5b2333", "#3b3355", "#6b5a3a", "#ffffff"]
                            onPicked: function (c) { sb.setD("bgColor", c) }
                        }

                        Rectangle { Layout.fillWidth: true; Layout.topMargin: 6; implicitHeight: 1; color: "#33404D" }
                        Heading { text: "Words" }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 6
                            Repeater {
                                model: sb.design.layers.length
                                delegate: ActionButton {
                                    required property int index
                                    readonly property string words: sb.design.layers[index] ? String(sb.design.layers[index].text).replace(/\s+/g, " ").trim() : ""
                                    text: words === "" ? "(empty)" : words.length > 16 ? words.slice(0, 15) + "\u2026" : words
                                    on: sb.sel === index
                                    implicitHeight: 30
                                    onClicked: sb.sel = index
                                }
                            }
                            ActionButton { text: "+ Add words"; implicitHeight: 30; enabled: sb.design.layers.length < 8; onClicked: sb.addText() }
                        }

                        ColumnLayout {
                            visible: sb.cur !== null
                            Layout.fillWidth: true
                            spacing: 7
                            readonly property var l: sb.cur || ({})
                            id: textTools

                            TextArea {
                                id: words
                                Layout.fillWidth: true
                                Layout.preferredHeight: 76
                                wrapMode: TextArea.Wrap
                                selectByMouse: true
                                text: textTools.l.text || ""
                                background: Rectangle { radius: 6; color: "#0F1419"; border.color: words.activeFocus ? "#3E7BD6" : "#33404D" }
                                onTextChanged: if (sb.cur && activeFocus && text !== sb.cur.text) sb.setL("text", text)
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Caption { text: "Font" }
                                ComboBox {
                                    Layout.fillWidth: true
                                    implicitHeight: 32
                                    model: Qt.fontFamilies()
                                    currentIndex: model.indexOf(textTools.l.font)
                                    displayText: textTools.l.font || ""
                                    onActivated: function (i) { sb.setL("font", model[i]) }
                                }
                            }
                            Dial { label: "Size"; from: 24; to: 300; value: textTools.l.size || 84; onMoved: function (v) { sb.setL("size", Math.round(v)) } }
                            RowLayout {
                                spacing: 5
                                Caption { text: "Style" }
                                ActionButton { text: "B"; on: !!textTools.l.bold; implicitWidth: 36; onClicked: sb.setL("bold", !textTools.l.bold); Accessible.name: "Bold" }
                                ActionButton { text: "I"; font.italic: true; on: !!textTools.l.italic; implicitWidth: 36; onClicked: sb.setL("italic", !textTools.l.italic); Accessible.name: "Italic" }
                                Item { width: 6 }
                                ActionButton { text: "Left"; on: textTools.l.align === "left"; leftPadding: 8; rightPadding: 8; onClicked: sb.setL("align", "left") }
                                ActionButton { text: "Center"; on: textTools.l.align === "center"; leftPadding: 8; rightPadding: 8; onClicked: sb.setL("align", "center") }
                                ActionButton { text: "Right"; on: textTools.l.align === "right"; leftPadding: 8; rightPadding: 8; onClicked: sb.setL("align", "right") }
                            }
                            Swatches { label: "Color"; value: textTools.l.color || "#ffffff"; onPicked: function (c) { sb.setL("color", c) } }
                            Dial { label: "Line width"; from: 0.1; to: 1; value: textTools.l.width || 0.85; shown: value * 100; unit: "%"; onMoved: function (v) { sb.setL("width", v) } }

                            CheckBox { text: "Drop shadow"; checked: !!textTools.l.shadow; onToggled: sb.setL("shadow", checked) }
                            ColumnLayout {
                                visible: !!textTools.l.shadow
                                Layout.fillWidth: true
                                spacing: 4
                                Dial { label: "Softness"; to: 60; value: textTools.l.shadowBlur || 0; onMoved: function (v) { sb.setL("shadowBlur", v) } }
                                Dial { label: "Distance"; to: 40; value: textTools.l.shadowDistance || 0; onMoved: function (v) { sb.setL("shadowDistance", v) } }
                                Dial { label: "Strength"; value: textTools.l.shadowOpacity || 0; shown: value * 100; unit: "%"; onMoved: function (v) { sb.setL("shadowOpacity", v) } }
                                Swatches { label: "Color"; value: textTools.l.shadowColor || "#000000"; onPicked: function (c) { sb.setL("shadowColor", c) } }
                            }

                            Dial { label: "Outline"; to: 20; value: textTools.l.outline || 0; onMoved: function (v) { sb.setL("outline", v) } }
                            Swatches { visible: (textTools.l.outline || 0) > 0; label: "Color"; value: textTools.l.outlineColor || "#000000"; onPicked: function (c) { sb.setL("outlineColor", c) } }

                            CheckBox { text: "Band behind the words"; checked: !!textTools.l.band; onToggled: sb.setL("band", checked) }
                            ColumnLayout {
                                visible: !!textTools.l.band
                                Layout.fillWidth: true
                                spacing: 4
                                CheckBox { text: "Full width"; checked: textTools.l.bandFull !== false; onToggled: sb.setL("bandFull", checked) }
                                Dial { label: "Strength"; value: textTools.l.bandOpacity === undefined ? 0.6 : textTools.l.bandOpacity; shown: value * 100; unit: "%"; onMoved: function (v) { sb.setL("bandOpacity", v) } }
                                Swatches { label: "Color"; value: textTools.l.bandColor || "#000000"; onPicked: function (c) { sb.setL("bandColor", c) } }
                            }

                            ActionButton {
                                text: "Remove these words"
                                Layout.bottomMargin: 14
                                onClicked: { const i = sb.sel; sb.change("", function (d) { d.layers.splice(i, 1) }); sb.sel = Math.max(0, i - 1) }
                            }
                        }
                    }
                }

                Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: "#33404D" }
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.margins: 14
                    spacing: 8
                    Label { visible: sb.problem !== ""; text: sb.problem; color: "#FF8A8E"; wrapMode: Text.Wrap; Layout.fillWidth: true }
                    TextField { id: nameField; Layout.fillWidth: true; implicitHeight: 34; placeholderText: "Name of this screen"; maximumLength: 80; selectByMouse: true; onTextEdited: sb.dirty = true }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        ActionButton { text: "Cancel"; onClicked: sb.close() }
                        Item { Layout.fillWidth: true }
                        ActionButton { text: "Save"; onClicked: sb.save(false) }
                        ActionButton { text: "Save and use"; primary: true; onClicked: sb.save(true) }
                    }
                }
            }
        }
    }
}
