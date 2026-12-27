// "Sacrament screen": pick anything to show during the sacrament. One or more pictures (a slideshow
// in the order they were clicked) or one video. Add files from this computer, or make a screen.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

DarkWindow {
    id: sp
    width: 980
    height: 720
    minimumWidth: 720
    minimumHeight: 520
    title: "ChapelCast \u2013 Sacrament screen"
    visible: false

    readonly property color panel: "#1A2129"
    readonly property color muted: "#9AA5B1"
    readonly property color accent: "#F5A524"
    readonly property color bad: "#E5484D"

    required property var builder
    property var picked: []        // ids, in order
    property string problem: ""
    readonly property bool changed: JSON.stringify(picked) !== JSON.stringify(app.chosen)

    function openPanel() {
        if (!visible) { picked = app.chosen.slice(); problem = "" }
        show(); raise(); requestActivate()
    }
    function find(id) { return app.library.find(function (m) { return m.id === id }) }
    function toggle(item) {
        if (picked.indexOf(item.id) >= 0) { picked = picked.filter(function (i) { return i !== item.id }); return }
        if (item.video) { picked = [item.id]; return }
        // a picture replaces a video, and joins other pictures
        picked = picked.filter(function (i) { const m = sp.find(i); return m && !m.video }).concat([item.id])
    }
    function use() {
        problem = app.useItems(picked) ? "" : "The choice could not be saved. " + app.configError
        if (problem === "") close()
    }
    // From the screen builder.
    function screenSaved(id, useNow) {
        if (useNow) {
            picked = [id]
            problem = app.useItems(picked) ? "" : "The choice could not be saved."
        }
        openPanel()
    }

    Connections {
        target: app
        function onFilesAdded(ids, problems) {
            sp.problem = problems
            // Preselect what was just added: that's nearly always why it was added.
            for (const id of ids) { const m = sp.find(id); if (m && sp.picked.indexOf(id) < 0) sp.toggle(m) }
        }
        function onConfigChanged() {
            const still = sp.picked.filter(function (i) { return sp.find(i) !== undefined })
            if (still.length !== sp.picked.length) sp.picked = still
        }
    }

    FileDialog {
        id: fileDialog
        title: "Choose pictures or a video"
        fileMode: FileDialog.OpenFiles
        nameFilters: ["Pictures and videos (*.jpg *.jpeg *.png *.bmp *.gif *.webp *.mp4 *.m4v *.mov *.mkv *.wmv *.avi *.webm)", "All files (*)"]
        onAccepted: app.addFiles(selectedFiles)
    }

    Dialog {
        id: removeDialog
        property var item: null
        anchors.centerIn: parent
        modal: true
        title: "Remove from ChapelCast?"
        standardButtons: Dialog.Yes | Dialog.Cancel
        Label { text: removeDialog.item ? "\u201c" + removeDialog.item.title + "\u201d goes to the Recycle Bin. The original you added it from is not touched." : ""; wrapMode: Text.Wrap; width: 360 }
        onAccepted: if (!app.removeItem(item.id)) sp.problem = "\u201c" + item.title + "\u201d could not be removed. Is it open somewhere?"
    }
    Dialog {
        id: renameDialog
        property var item: null
        anchors.centerIn: parent
        modal: true
        title: "Rename"
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: { nameField.text = item.title; nameField.selectAll(); nameField.forceActiveFocus() }
        TextField { id: nameField; width: 360; maximumLength: 80; onAccepted: renameDialog.accept() }
        onAccepted: app.renameItem(item.id, nameField.text)
    }

    DropArea {
        id: drop
        anchors.fill: parent
        onDropped: function (d) { if (d.hasUrls) { d.accept(); app.addFiles(d.urls) } }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Label { text: "What Zoom shows during the sacrament"; font.pixelSize: 18; font.bold: true }
                Label {
                    text: "Click one picture or video. Click several pictures to show them in turn."
                    color: sp.muted; font.pixelSize: 13; wrapMode: Text.Wrap; Layout.fillWidth: true
                }
            }
            ActionButton { text: app.importing ? "Copying\u2026" : "Add pictures or a video\u2026"; enabled: !app.importing; onClicked: fileDialog.open() }
            ActionButton { text: "Make a screen\u2026"; onClicked: sp.builder.openNew() }
        }

        Rectangle {
            visible: sp.problem !== ""
            Layout.fillWidth: true
            implicitHeight: problemLabel.implicitHeight + 20
            radius: 8; color: "#3A1C1F"
            Label { id: problemLabel; anchors.fill: parent; anchors.margins: 10; text: sp.problem; wrapMode: Text.Wrap }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 10
            color: "#0B0F13"
            border.width: drop.containsDrag ? 3 : 1
            border.color: drop.containsDrag ? sp.accent : "#26303A"

            Label {
                anchors.centerIn: parent
                visible: app.library.length === 0
                horizontalAlignment: Text.AlignHCenter
                text: "Nothing here yet.\n\nAdd a picture or video, drag one in from a folder,\nor make a screen from a photo and your own words.\n\nUntil then, Zoom gets a plain \u201c" + app.sacramentText + "\u201d screen."
                color: sp.muted; font.pixelSize: 14
            }

            GridView {
                id: grid
                anchors.fill: parent
                anchors.margins: 10
                clip: true
                readonly property int columns: Math.max(2, Math.floor(width / 230))
                cellWidth: Math.floor(width / columns)
                cellHeight: Math.round((cellWidth - 12) * 9 / 16) + 60
                ScrollBar.vertical: ScrollBar {}
                model: app.library.length   // by position, so the list keeps its place when something changes
                delegate: Item {
                    id: cell
                    required property int index
                    readonly property var m: app.library[index] || ({ id: "", title: "", url: "", video: false, present: true, hasText: true, design: false })
                    readonly property int order: sp.picked.indexOf(m.id)
                    width: grid.cellWidth
                    height: grid.cellHeight

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 6
                        radius: 8
                        color: sp.panel
                        border.width: cell.order >= 0 ? 3 : 1
                        border.color: cell.order >= 0 ? sp.accent : "#33404D"

                        Accessible.role: Accessible.CheckBox
                        Accessible.name: cell.m.title
                        Accessible.checked: cell.order >= 0
                        activeFocusOnTab: true
                        Keys.onSpacePressed: sp.toggle(cell.m)

                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: sp.toggle(cell.m) }

                        Rectangle {
                            id: thumb
                            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 5 }
                            height: width * 9 / 16
                            color: "black"
                            Image {
                                anchors.fill: parent
                                visible: !cell.m.video
                                source: cell.m.present && !cell.m.video ? cell.m.url : ""
                                sourceSize.width: 480
                                fillMode: Image.PreserveAspectFit
                                asynchronous: true
                                autoTransform: true
                            }
                            Rectangle {   // the words band, as it will appear
                                visible: !cell.m.video && !cell.m.hasText && cell.m.present
                                anchors { left: parent.left; right: parent.right }
                                y: parent.height * 790 / 1080; height: parent.height * 150 / 1080
                                color: "#96000000"
                                Label { anchors.centerIn: parent; text: app.sacramentText; color: "white"; font.bold: true; font.pixelSize: Math.max(6, thumb.height * 64 / 1080) }
                            }
                            Label { anchors.centerIn: parent; visible: cell.m.video && cell.m.present; text: "\u25B6"; font.pixelSize: 40; color: "#C8D0D8" }
                            Label { anchors.centerIn: parent; visible: !cell.m.present; text: "File is missing"; color: sp.bad }
                        }
                        Rectangle {
                            visible: cell.order >= 0
                            x: 10; y: 10; width: 28; height: 28; radius: 14
                            color: sp.accent
                            Label { anchors.centerIn: parent; text: sp.picked.length > 1 ? cell.order + 1 : "\u2713"; color: "#1A1206"; font.bold: true; font.pixelSize: 15 }
                        }
                        RowLayout {
                            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 10; rightMargin: 4; bottomMargin: 6 }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Label { text: cell.m.title; font.pixelSize: 13; elide: Text.ElideRight; Layout.fillWidth: true }
                                Label { text: cell.m.video ? "Video, with its own sound" : cell.m.design ? "Made here" : "Picture"; color: sp.muted; font.pixelSize: 11 }
                            }
                            ActionButton {
                                text: "\u22EF"
                                Accessible.name: "More for " + cell.m.title
                                implicitWidth: 36
                                onClicked: menu.popup()
                                Menu {
                                    id: menu
                                    modal: true   // a click outside only closes the menu
                                    dim: false
                                    width: 330
                                    MenuItem {
                                        text: cell.m.design ? "Edit this screen\u2026" : "Add words to it\u2026"
                                        visible: !cell.m.video; height: visible ? implicitHeight : 0
                                        onTriggered: sp.builder.openFor(cell.m)
                                    }
                                    MenuItem {
                                        text: "Show the \u201c" + app.sacramentText + "\u201d band"
                                        visible: !cell.m.video && !cell.m.design; height: visible ? implicitHeight : 0
                                        checkable: true
                                        checked: !cell.m.hasText
                                        onTriggered: app.setHasText(cell.m.id, !cell.m.hasText)
                                    }
                                    MenuItem { text: "Rename\u2026"; onTriggered: { renameDialog.item = cell.m; renameDialog.open() } }
                                    MenuItem { text: "Remove\u2026"; onTriggered: { removeDialog.item = cell.m; removeDialog.open() } }
                                }
                            }
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Label {
                Layout.fillWidth: true
                elide: Text.ElideRight
                color: app.onAir === "sacrament" ? sp.accent : sp.muted
                font.pixelSize: 13
                text: (app.onAir === "sacrament" ? "On Zoom right now: changes show at once.  " : "")
                      + (sp.picked.length === 0 ? "Nothing selected: Zoom gets the plain \u201c" + app.sacramentText + "\u201d screen."
                       : sp.picked.length === 1 ? "1 selected." : sp.picked.length + " pictures, " + app.slideSeconds + " seconds each.")
            }
            ActionButton { text: "Select none"; visible: sp.picked.length > 0; onClicked: sp.picked = [] }
            ActionButton { text: "Open folder"; onClicked: app.openMediaFolder() }
            ActionButton { text: "Cancel"; onClicked: sp.close() }
            ActionButton { text: "Use this"; primary: true; enabled: sp.changed; onClicked: sp.use() }
        }
    }
}
