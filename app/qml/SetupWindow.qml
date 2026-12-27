// Setup: gets a new computer ready. Installs what ChapelCast can't include itself, or links to it.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

DarkWindow {
    id: sw
    width: 760
    height: 760
    minimumWidth: 640
    minimumHeight: 520
    title: "ChapelCast \u2013 Setup"
    visible: false

    readonly property color panel: "#1A2129"
    readonly property color muted: "#9AA5B1"
    readonly property color ok: "#3DD68C"
    readonly property color bad: "#E5484D"
    readonly property color warn: "#F5A524"
    readonly property var setup: app.setup

    component Box: Rectangle {
        default property alias content: inner.data
        Layout.fillWidth: true
        implicitHeight: inner.implicitHeight + 28
        radius: 10
        color: sw.panel
        ColumnLayout { id: inner; x: 14; y: 14; width: parent.width - 28; spacing: 6 }
    }
    component Small: Label { color: sw.muted; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true }

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        ColumnLayout {
            x: 20
            width: parent.width - 40
            spacing: 10

            Label { text: "Get this computer ready"; font.pixelSize: 20; font.bold: true; Layout.topMargin: 18 }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: sw.setup.allOk ? "Everything you need is installed." :
                          "ChapelCast needs these. It can install them for you, straight from the people who make them."
                    color: sw.setup.allOk ? sw.ok : sw.muted; font.pixelSize: 13; wrapMode: Text.Wrap; Layout.fillWidth: true
                }
                ActionButton {
                    primary: true
                    text: "Install everything"
                    visible: !sw.setup.allOk
                    enabled: !sw.setup.busy
                    onClicked: sw.setup.installMissing()
                }
            }

            Repeater {
                model: sw.setup.items.length
                delegate: Box {
                    id: box
                    required property int index
                    readonly property var it: sw.setup.items[index]
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Label {
                            text: box.it.ok ? "\u2713" : box.it.state === "failed" ? "!" : "\u25CB"
                            color: box.it.ok ? sw.ok : box.it.state === "failed" ? sw.bad : box.it.needed ? sw.warn : sw.muted
                            font.pixelSize: 20; font.bold: true
                            Layout.preferredWidth: 20; horizontalAlignment: Text.AlignHCenter
                            Layout.alignment: Qt.AlignTop; Layout.topMargin: 4
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignTop
                            spacing: 2
                            Label { text: box.it.name + (box.it.ok ? " \u2013 installed" : ""); font.pixelSize: 15; font.bold: true }
                            Small { text: box.it.why }
                        }
                        ActionButton {
                            text: "Open download page"
                            Layout.alignment: Qt.AlignTop
                            visible: !box.it.ok && box.it.page !== ""
                            onClicked: sw.setup.openPage(box.it.id)
                        }
                        ActionButton {
                            text: box.it.state === "downloading" ? "Stop" : box.it.state === "failed" ? "Try again" : "Install for me"
                            Layout.alignment: Qt.AlignTop
                            visible: !box.it.ok && box.it.state !== "restart"
                            enabled: !sw.setup.busy || box.it.state === "downloading"
                            onClicked: box.it.state === "downloading" ? sw.setup.cancelDownload() : sw.setup.install(box.it.id)
                        }
                    }
                    ProgressBar {
                        visible: box.it.state === "downloading" || box.it.state === "installing"
                        indeterminate: box.it.state === "installing" || box.it.progress <= 0
                        value: box.it.progress
                        Layout.fillWidth: true
                    }
                    Label {
                        visible: box.it.message !== ""
                        text: box.it.message
                        color: box.it.state === "failed" ? sw.bad : box.it.state === "restart" ? sw.warn : "#E6EAEE"
                        font.pixelSize: 13; wrapMode: Text.Wrap; Layout.fillWidth: true
                    }
                    Small { text: box.it.credit }
                }
            }

            Box {
                visible: sw.setup.cableIsDefaultSpeaker
                border.color: sw.warn
                Label { text: "Windows is using VB-CABLE as its speaker"; font.pixelSize: 15; font.bold: true; color: sw.warn }
                Small { text: "Windows sometimes does this after installing it. Zoom\u2019s sound would then go back into the meeting as an echo. Open the sound settings and choose your real speakers under Output." }
                ActionButton { text: "Open sound settings"; onClicked: sw.setup.openSoundSettings() }
            }

            Box {
                Label { text: "Choose the chapel camera"; font.pixelSize: 15; font.bold: true }
                CameraPicker { Layout.fillWidth: true }
            }

            Box {
                Layout.bottomMargin: 20
                Label { text: "Then, in Zoom"; font.pixelSize: 15; font.bold: true }
                Label {
                    text: "1.  Restart Zoom if it was open.\n2.  Video: choose ChapelCast Camera.\n3.  Microphone: choose CABLE Output (VB-Audio Virtual Cable).\n4.  Speaker: choose your real speakers or headphones, never CABLE Input.\n5.  Audio settings: turn on Original sound for musicians."
                    font.pixelSize: 13; lineHeight: 1.25; wrapMode: Text.Wrap; Layout.fillWidth: true
                }
            }
        }
    }
}
