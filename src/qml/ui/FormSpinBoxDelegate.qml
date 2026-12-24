import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts

// FormSpinBoxDelegate replacement. Property parity: `label`,
// `description`, `from`, `to`, `value`, `stepSize`, `editable`,
// `textFromValue`/`valueFromText`/`validator`, signal
// `valueModified(value)`.
QQC.ItemDelegate {
    id: root

    checkable: false
    // The control inside is the tab stop and the click target, not the row.
    focusPolicy: Qt.NoFocus
    hoverEnabled: false
    background: null
    property alias label: root.text
    property string description: ""
    property var status: null
    property string statusMessage: ""

    property alias from: spinBox.from
    property alias to: spinBox.to
    property alias value: spinBox.value
    property alias stepSize: spinBox.stepSize
    property alias editable: spinBox.editable
    property alias textFromValue: spinBox.textFromValue
    property alias valueFromText: spinBox.valueFromText
    property alias validator: spinBox.validator
    property alias spinBox: spinBox

    signal valueModified(int value)

    Layout.fillWidth: true
    horizontalPadding: Theme.horizontalPadding
    verticalPadding: Theme.verticalPadding

    contentItem: RowLayout {
        spacing: Theme.largeSpacing

        ColumnLayout {
            spacing: 2
            Layout.fillWidth: true

            QQC.Label {
                text: root.label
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

        QQC.SpinBox {
            id: spinBox
            Accessible.name: root.label
            Layout.preferredWidth: Theme.px(160)
            onValueModified: root.valueModified(value)
        }
    }
}
