import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts

// FormTextDelegate replacement: read-only row. Property parity:
// `text`, `description`. Stays enabled so text renders at full
// contrast; it just never reacts to hover or clicks.
QQC.ItemDelegate {
    id: root

    checkable: false
    hoverEnabled: false
    focusPolicy: Qt.NoFocus
    down: false
    background: null

    property string description: ""

    Layout.fillWidth: true
    horizontalPadding: Theme.horizontalPadding
    verticalPadding: Theme.verticalPadding

    contentItem: ColumnLayout {
        spacing: 2

        QQC.Label {
            text: root.text
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pointSize: Theme.titleSize
        }
        QQC.Label {
            visible: root.description !== ""
            text: root.description
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            opacity: 0.7
            font.pointSize: Theme.smallSize
        }
    }

}
