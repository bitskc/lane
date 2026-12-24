import QtQuick

// Fusion draws an unticked box or an off switch with a darker shade of the window
// colour, which is invisible on a dark theme. This keeps its edge at 3:1 or better.
Rectangle {
    required property Item control
    parent: control.indicator
    anchors.fill: parent
    visible: !control.checked && !control.visualFocus
    radius: 2
    color: "transparent"
    border.color: Qt.rgba(control.palette.windowText.r, control.palette.windowText.g, control.palette.windowText.b, 0.6)
}
