import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Choose the chapel's NDI camera. Saved, and connected automatically from then on.
ColumnLayout {
    id: cp
    spacing: 6
    RowLayout {
        spacing: 8
        Layout.fillWidth: true
        ComboBox {
            id: box
            Layout.fillWidth: true
            implicitHeight: 36
            model: app.sources
            displayText: count > 0 ? currentText
                       : app.ndiOk ? "Looking for cameras on the network\u2026" : "Install the NDI Runtime first"
            function follow() { const i = app.sources.indexOf(app.currentSource); if (i >= 0) currentIndex = i }
            onModelChanged: follow()
            Component.onCompleted: follow()
        }
        ActionButton {
            text: "Use this camera"
            enabled: box.count > 0 && box.currentText !== app.currentSource
            onClicked: app.connectSource(box.currentText)
        }
    }
    Label {
        text: app.cameraStatus
        color: app.cameraReceiving ? "#3DD68C" : "#9AA5B1"
        font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true
    }
}
