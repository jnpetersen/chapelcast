import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A list of devices ({key, name}) that shows and changes the one in use.
ComboBox {
    id: box
    property string current        // key in use
    property string placeholder
    signal chosen(string key)
    Layout.fillWidth: true
    implicitHeight: 36
    textRole: "name"
    valueRole: "key"
    displayText: currentIndex >= 0 ? currentText : placeholder
    function follow() { currentIndex = indexOfValue(current) }
    onCurrentChanged: follow()
    onModelChanged: follow()
    Component.onCompleted: follow()
    onActivated: if (currentValue !== current) chosen(currentValue)
}
