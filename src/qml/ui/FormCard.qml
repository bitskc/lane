import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts

// FormCard replacement: a rounded grouped-card container that stacks
// its delegates vertically with no spacing between rows. Call sites
// can pass delegates as direct children; default property appends to
// the internal column like FormCard does.
QQC.Control {
    id: root

    Layout.fillWidth: true
    default property alias contentData: column.data

    readonly property real contentHeight: column.implicitHeight

    horizontalPadding: 0
    verticalPadding: 0
    topPadding: 0
    bottomPadding: 0

    background: Rectangle {
        radius: Theme.cornerRadius
        // Dark: the window color, so text fields (base) still stand out.
        color: Theme.isDark(root.palette.window) ? root.palette.window : root.palette.base
        border.width: 1
        border.color: Qt.rgba(root.palette.windowText.r, root.palette.windowText.g, root.palette.windowText.b, 0.12)
    }

    contentItem: ColumnLayout {
        id: column
        spacing: 0
    }
}
