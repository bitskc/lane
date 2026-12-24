import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts

// FormComboBoxDelegate replacement. Property parity: `text`,
// `description`, `model`, `currentIndex`, `currentValue`, `editable`,
// `status`/`statusMessage` (accepted but not rendered beyond a hint),
// signal `activated(index)`.
QQC.ItemDelegate {
    id: root

    checkable: false
    // The control inside is the tab stop and the click target, not the row.
    focusPolicy: Qt.NoFocus
    hoverEnabled: false
    background: null
    property string description: ""
    // What a screen reader calls the control; say more where `text` is not enough.
    property string accessibleName: text
    property var status: null
    property string statusMessage: ""

    property alias model: comboBox.model
    property alias currentIndex: comboBox.currentIndex
    property alias currentText: comboBox.currentText
    // Set this to name a value that is not in the model.
    property alias displayText: comboBox.displayText
    property alias currentValue: comboBox.currentValue
    property alias editText: comboBox.editText
    property alias editable: comboBox.editable
    property alias textRole: comboBox.textRole
    property alias valueRole: comboBox.valueRole
    property alias count: comboBox.count
    property alias comboBox: comboBox

    signal activated(int index)

    Layout.fillWidth: true
    horizontalPadding: Theme.horizontalPadding
    verticalPadding: Theme.verticalPadding

    contentItem: RowLayout {
        spacing: Theme.largeSpacing

        ColumnLayout {
            spacing: 2
            Layout.fillWidth: true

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
            QQC.Label {
                visible: root.statusMessage !== ""
                text: root.statusMessage
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: root.status === 0 ? root.palette.link
                    : root.status === 2 ? Theme.negativeText(root.palette.window) : root.palette.windowText
                font.pointSize: Theme.smallSize
            }
        }

        QQC.ComboBox {
            id: comboBox
            Accessible.name: root.accessibleName
            Accessible.description: root.description
            Layout.preferredWidth: Theme.px(260)
            // Fusion keeps the box short of a large system font and cuts the text.
            Layout.preferredHeight: Theme.px(26)
            onActivated: (index) => root.activated(index)
        }
    }
}
