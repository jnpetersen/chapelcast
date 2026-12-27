import QtQuick
import QtQuick.Controls

// A button in ChapelCast's look. `primary` marks the main action of a window.
Button {
    id: b
    property bool primary: false
    property bool danger: false
    property bool on: false          // for toggles such as Bold
    property color fill: primary ? "#3E7BD6" : on ? "#3E5A7D" : danger ? "#3A1C1F" : "#2B3641"
    implicitHeight: 36
    leftPadding: 14
    rightPadding: 14
    font.pixelSize: 13
    font.bold: primary
    contentItem: Label {
        text: b.text; font: b.font
        color: b.enabled ? "white" : "#6B7785"
        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
    }
    background: Rectangle {
        radius: 6
        color: !b.enabled ? "#1A2129" : b.down ? Qt.darker(b.fill, 1.25) : b.hovered ? Qt.lighter(b.fill, 1.12) : b.fill
        border.width: b.visualFocus ? 2 : b.enabled ? 0 : 1
        border.color: b.visualFocus ? "white" : "#2B3641"
    }
}
