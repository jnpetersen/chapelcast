// "Sacrament screen": the ward chooses one of the stake's videos, or which of the stake's images to show
// (and in what order). Saved for the whole ward; synced with the stake website from milestone 4.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

Window {
    id: sp
    width: 760
    height: 680
    minimumWidth: 620
    minimumHeight: 520
    title: "ChapelCast – Sacrament screen"
    color: "#0F1419"

    readonly property color panel: "#1A2129"
    readonly property color border: "#33404D"
    readonly property color text: "#E6EAEE"
    readonly property color muted: "#9AA5B1"
    readonly property color accent: "#F5A524"
    readonly property color bad: "#E5484D"

    property string mode: "images"   // "images" | "video"
    property string videoId: ""
    property bool dirty: false

    ListModel { id: images }

    // Copy the current choice into the editor and show the window.
    function openPanel() {
        mode = app.choiceType
        images.clear()
        const lib = app.libraryImages
        for (let i = 0; i < lib.length; ++i)
            images.append({ imgId: lib[i].id, file: lib[i].file, url: lib[i].url.toString(), present: lib[i].present,
                            hasText: lib[i].hasText, selected: lib[i].selected })
        videoId = ""
        const vids = app.libraryVideos
        for (let j = 0; j < vids.length; ++j)
            if (vids[j].selected) videoId = vids[j].id
        if (videoId === "" && vids.length > 0) videoId = vids[0].id
        dirty = false
        show(); raise(); requestActivate()
    }

    function selectedCount() {
        let n = 0
        for (let i = 0; i < images.count; ++i) if (images.get(i).selected) ++n
        return n
    }

    function save() {
        if (mode === "video") {
            app.chooseVideo(videoId)
        } else {
            const ids = []
            for (let i = 0; i < images.count; ++i) if (images.get(i).selected) ids.push(images.get(i).imgId)
            // all selected in library order = "all" (so new stake images are included automatically)
            app.chooseImages(ids.length === images.count && isLibraryOrder() ? [] : ids)
        }
        dirty = false
    }

    // True when the list is still in the stake's own order.
    function isLibraryOrder() {
        const order = app.libraryImageOrder
        for (let i = 0; i < images.count; ++i) if (images.get(i).imgId !== order[i]) return false
        return true
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 12

        Label {
            text: "What Zoom shows during the sacrament"
            color: sp.text; font.pixelSize: 18; font.bold: true
        }
        Label {
            text: "Your stake provides these. Your choice is saved for the whole ward."
            color: sp.muted; font.pixelSize: 13
        }

        RowLayout {
            spacing: 16
            RadioButton {
                text: "Pictures (slideshow, no sound)"
                checked: sp.mode === "images"
                onToggled: if (checked) { sp.mode = "images"; sp.dirty = true }
                contentItem: Label { text: parent.text; color: sp.text; font.pixelSize: 14; leftPadding: parent.indicator.width + 6; verticalAlignment: Text.AlignVCenter }
            }
            RadioButton {
                text: "A video (loops)"
                checked: sp.mode === "video"
                enabled: app.libraryVideos.length > 0
                onToggled: if (checked) { sp.mode = "video"; sp.dirty = true }
                contentItem: Label { text: parent.text; color: parent.enabled ? sp.text : "#5C6670"; font.pixelSize: 14; leftPadding: parent.indicator.width + 6; verticalAlignment: Text.AlignVCenter }
            }
        }

        // ---- pictures ----
        Label {
            visible: sp.mode === "images"
            text: images.count === 0 ? "Your stake hasn’t provided any pictures yet." :
                  "Tick the pictures to show and use the arrows to set the order. " + sp.selectedCount() + " of " + images.count + " selected."
            color: sp.muted; font.pixelSize: 13; wrapMode: Text.Wrap; Layout.fillWidth: true
        }
        ListView {
            id: imageList
            visible: sp.mode === "images"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 6
            model: images
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                required property int index
                required property string imgId
                required property string file
                required property string url
                required property bool present
                required property bool hasText
                required property bool selected
                width: imageList.width - 12
                height: 84
                radius: 8
                color: sp.panel
                border.color: selected ? sp.accent : sp.border
                border.width: selected ? 2 : 1
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 12
                    CheckBox {
                        checked: selected
                        onToggled: { images.setProperty(index, "selected", checked); sp.dirty = true }
                    }
                    Rectangle {
                        implicitWidth: 120; implicitHeight: 68
                        color: "black"
                        Image {
                            anchors.fill: parent
                            source: present ? url : ""
                            sourceSize.width: 240
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                        }
                        Label { anchors.centerIn: parent; visible: !present; text: "missing"; color: sp.bad; font.pixelSize: 12 }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: file; color: sp.text; font.pixelSize: 14; elide: Text.ElideMiddle; Layout.fillWidth: true }
                        Label {
                            text: !present ? "Not downloaded yet – it will be skipped" :
                                  hasText ? "Has its own words" : "“" + app.sacramentText + "” added at the bottom"
                            color: present ? sp.muted : sp.bad; font.pixelSize: 12
                        }
                    }
                    Button {
                        text: "▲"; implicitWidth: 40; enabled: index > 0
                        onClicked: { images.move(index, index - 1, 1); sp.dirty = true }
                    }
                    Button {
                        text: "▼"; implicitWidth: 40; enabled: index < images.count - 1
                        onClicked: { images.move(index, index + 1, 1); sp.dirty = true }
                    }
                }
            }
        }

        // ---- video ----
        Label {
            visible: sp.mode === "video"
            text: "Choose the video. It plays with its own sound and loops until you press Camera."
            color: sp.muted; font.pixelSize: 13; wrapMode: Text.Wrap; Layout.fillWidth: true
        }
        ListView {
            id: videoList
            visible: sp.mode === "video"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 6
            model: app.libraryVideos
            delegate: Rectangle {
                required property var modelData
                width: videoList.width
                height: 56
                radius: 8
                color: sp.panel
                border.color: sp.videoId === modelData.id ? sp.accent : sp.border
                border.width: sp.videoId === modelData.id ? 2 : 1
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 10
                    RadioButton {
                        checked: sp.videoId === modelData.id
                        onToggled: if (checked) { sp.videoId = modelData.id; sp.dirty = true }
                    }
                    Label { text: modelData.title; color: sp.text; font.pixelSize: 14; elide: Text.ElideRight; Layout.fillWidth: true }
                    Label {
                        text: !modelData.present ? "Not in the media folder yet" : !modelData.matches ? "Different file than the stake’s" : "Ready"
                        color: modelData.matches ? "#3DD68C" : sp.bad; font.pixelSize: 12
                    }
                }
            }
        }

        Label {
            text: "If the video is missing, ChapelCast shows the pictures instead."
            visible: sp.mode === "video"
            color: sp.muted; font.pixelSize: 12
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Button { text: "Open media folder"; onClicked: app.openMediaFolder() }
            Item { Layout.fillWidth: true }
            Button { text: "Close"; onClicked: sp.close() }
            Button {
                text: "Save"
                enabled: sp.dirty && (sp.mode === "video" ? sp.videoId !== "" : sp.selectedCount() > 0)
                highlighted: true
                onClicked: sp.save()
            }
        }
    }
}
