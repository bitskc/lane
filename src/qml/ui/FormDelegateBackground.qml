import QtQuick

// Row background inside a FormCard: transparent so the card shows through,
// a tint on hover and a ring for keyboard focus.
Rectangle {
    required property Item control

    color: control.hovered ? Qt.rgba(control.palette.windowText.r, control.palette.windowText.g, control.palette.windowText.b, 0.05) : "transparent"
    radius: Theme.cornerRadius
    border.width: control.visualFocus ? 2 : 0
    border.color: control.palette.highlight
}
