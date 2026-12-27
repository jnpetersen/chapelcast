// A new version of ChapelCast: what's in it, and one button to install it.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

DarkWindow {
    id: uw
    width: 560
    height: 480
    minimumWidth: 460
    minimumHeight: 360
    title: "ChapelCast \u2013 Update"
    visible: false

    readonly property var up: app.updates
    readonly property bool working: up.state === "downloading" || up.state === "installing"

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 12

        Label { text: "ChapelCast " + uw.up.version + " is available"; font.pixelSize: 20; font.bold: true }
        Label {
            text: "You have " + app.version + ". Your settings, pictures and videos are kept."
            color: "#9AA5B1"; font.pixelSize: 13; wrapMode: Text.Wrap; Layout.fillWidth: true
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 10
            color: "#1A2129"
            ScrollView {
                anchors.fill: parent
                anchors.margins: 12
                contentWidth: availableWidth
                Label {
                    width: parent.width
                    text: uw.up.notes !== "" ? uw.up.notes : "No description was given for this version."
                    textFormat: Text.MarkdownText
                    wrapMode: Text.Wrap
                    font.pixelSize: 13
                    onLinkActivated: function (link) { if (link.startsWith("https://")) Qt.openUrlExternally(link) }
                }
            }
        }
        ProgressBar {
            visible: uw.working
            indeterminate: uw.up.state === "installing"
            value: uw.up.progress
            Layout.fillWidth: true
        }
        Label {
            text: uw.up.message !== "" ? uw.up.message
                : uw.up.blocked ? "Zoom is using ChapelCast. Update after the meeting."
                : "Updating takes about a minute. ChapelCast closes and opens again by itself. Close Zoom first."
            color: uw.up.state === "failed" ? "#FF8A8E" : uw.up.blocked ? "#F5A524" : "#E6EAEE"
            font.pixelSize: 13; wrapMode: Text.Wrap; Layout.fillWidth: true
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            ActionButton { text: "Open download page"; onClicked: uw.up.openReleasePage() }
            Item { Layout.fillWidth: true }
            ActionButton {
                text: uw.up.state === "downloading" ? "Stop" : "Later"
                enabled: uw.up.state !== "installing"
                onClicked: uw.up.state === "downloading" ? uw.up.cancel() : uw.close()
            }
            ActionButton {
                text: uw.up.state === "failed" ? "Try again" : "Update now"
                primary: true
                enabled: !uw.working && !uw.up.blocked
                onClicked: uw.up.update()
            }
        }
    }
}
