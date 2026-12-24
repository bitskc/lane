import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts

// AbstractFormDelegate replacement: base for custom rows inside a
// FormCard. Provides the row padding and a transparent hover
// background; subclass and override `contentItem`.
QQC.ItemDelegate {
    id: root

    Layout.fillWidth: true
    horizontalPadding: Theme.horizontalPadding
    verticalPadding: Theme.verticalPadding

    background: Rectangle {
        color: root.hovered ? Qt.rgba(root.palette.windowText.r, root.palette.windowText.g, root.palette.windowText.b, 0.05) : "transparent"
        radius: 4
    }
}
