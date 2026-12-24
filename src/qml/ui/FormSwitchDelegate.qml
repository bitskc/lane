import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import "."

// FormSwitchDelegate replacement. Property parity: `text`,
// `description`, `checked`, `clickable` (default true = whole row
// toggles). Trailing switch mirrors FormCard's look.
QQC.ItemDelegate {
    id: root

    checkable: true
    property string description: ""

    Layout.fillWidth: true
    horizontalPadding: Theme.horizontalPadding
    verticalPadding: Theme.verticalPadding
    background: FormDelegateBackground { control: root }
    // The row is the control: the switch inside only draws the state.
    Accessible.role: Accessible.CheckBox
    Accessible.checked: checked
    Accessible.description: description
    // Without these Qt flips `checked` itself and nobody hears toggled().
    Accessible.onToggleAction: click()
    Accessible.onPressAction: click()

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
        }

        QQC.Switch {
            id: drawn
            Outline { control: drawn }
            checked: root.checked
            Accessible.ignored: true
            hoverEnabled: false
            focusPolicy: Qt.NoFocus
            Layout.alignment: Qt.AlignVCenter
            onToggled: {
                if (root.checked !== checked) root.toggle()
                root.toggled()
            }
        }
    }
}
