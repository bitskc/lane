import QtQuick
import QtQuick.Controls as QQC

// A name that can be typed over. Until it is edited, one too long for the
// field ends in an ellipsis and shows in full on hover.
QQC.TextField {
    id: root

    property string name
    signal renamed(string newName)

    text: name
    placeholderTextColor: palette.placeholderText
    font.pointSize: Theme.titleSize
    background: Item {}
    verticalAlignment: TextInput.AlignVCenter
    // The label below draws the name while the field is not being edited.
    color: activeFocus ? palette.text : "transparent"

    // Keeps the hidden text where the label is, so a click lands on the right letter.
    function showStart() { if (!activeFocus) ensureVisible(0) }
    onTextChanged: showStart()
    onWidthChanged: showStart()
    onActiveFocusChanged: showStart()

    onEditingFinished: {
        const typed = text.trim()
        if (typed !== name) renamed(typed)
    }
    Keys.onEscapePressed: {
        text = Qt.binding(() => root.name)
        focus = false
    }

    QQC.ToolTip.text: text
    QQC.ToolTip.visible: hover.hovered && !activeFocus && label.truncated
    QQC.ToolTip.delay: 500

    HoverHandler { id: hover }
    QQC.Label {
        id: label
        objectName: "nameLabel"
        x: root.leftPadding
        width: root.width - root.leftPadding - root.rightPadding
        anchors.verticalCenter: parent.verticalCenter
        visible: !root.activeFocus
        text: root.text
        textFormat: Text.PlainText
        font: root.font
        color: root.palette.text
        elide: Text.ElideRight
        Accessible.ignored: true
    }
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        visible: hover.hovered && !root.activeFocus && !root.readOnly
        color: Qt.rgba(root.palette.windowText.r, root.palette.windowText.g, root.palette.windowText.b, 0.25)
    }
}
