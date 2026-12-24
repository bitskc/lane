import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts

// FormRadioDelegate replacement. Property parity: `text`,
// `description`, `checked`, `autoExclusive`.
QQC.RadioButton {
    id: root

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
