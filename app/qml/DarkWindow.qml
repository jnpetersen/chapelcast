import QtQuick
import QtQuick.Controls

// Every ChapelCast window: one dark look for all standard controls.
ApplicationWindow {
    color: "#0F1419"
    palette {
        window: "#0F1419"; windowText: "#E6EAEE"
        base: "#0B0F13"; alternateBase: "#1A2129"; text: "#E6EAEE"
        button: "#2B3641"; buttonText: "#E6EAEE"; brightText: "white"
        placeholderText: "#7A8692"
        light: "#33404D"; midlight: "#3A4754"; mid: "#465564"; dark: "#9AA5B1"; shadow: "black"
        highlight: "#3E7BD6"; highlightedText: "white"
        toolTipBase: "#1A2129"; toolTipText: "#E6EAEE"
        link: "#7FB2FF"
    }
    function present() { show(); raise(); requestActivate() }
}
