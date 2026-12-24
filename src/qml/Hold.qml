import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import QtQuick.Window
import app.lane.ui as LaneUi

Window {
    id: root
    color: "transparent"
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    visible: false
    title: "Lane"
    width: Screen.width
    height: Screen.height

    readonly property real progress: controller.holdProgress

    // Same hint-font rule as Picker: monospace labels read worse than the
    // system UI font on macOS.
    readonly property bool mac: Qt.platform.os === "osx"
    readonly property string hintFont: mac ? "" : "monospace"

    Shortcut { sequence: "Escape"; onActivated: controller.cancelHold() }
    Shortcut { sequence: "Space"; onActivated: controller.cancelHold() }
    // Also the "Expanding link" card (controller.expanding): there is nothing
    // to confirm yet, and cancelling asks where to open the short link.
    Shortcut { sequence: "Return"; onActivated: controller.confirmHold() }
    Shortcut { sequence: "Enter"; onActivated: controller.confirmHold() }
    Shortcut { sequence: StandardKey.Quit; enabled: controller.quitShortcutEnabled; onActivated: controller.requestQuit() }

    Rectangle {
        id: dim
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, 0.08)
        opacity: root.visible ? 1 : 0
        Behavior on opacity { enabled: !controller.reduceMotion; NumberAnimation { duration: 100; easing.type: Easing.OutCubic } }
        MouseArea {
            anchors.fill: parent
            onClicked: controller.cancelHold()
        }
    }

    LaneUi.ThemedShadow {
        id: card
        width: Math.min(LaneUi.Theme.px(360), root.width - 32)
        height: content.implicitHeight + 32
        anchors.centerIn: parent
        radius: 16
        fillColor: Qt.rgba(root.palette.window.r, root.palette.window.g, root.palette.window.b, 0.97)
        shadowColor: "#000000"
        shadowSize: 32
        shadowYOffset: 10
        shadowAlpha: 0.42
        scale: root.visible ? 1 : 0.96
        opacity: root.visible ? 1 : 0
        Behavior on scale { enabled: !controller.reduceMotion; NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
        Behavior on opacity { enabled: !controller.reduceMotion; NumberAnimation { duration: 100; easing.type: Easing.OutCubic } }

        Accessible.role: Accessible.AlertMessage
        Accessible.name: headline.text
        Accessible.description: controller.expanding
                                ? "Press Escape or Space to pick where to open the short link instead"
                                : "Press Enter to open now, or Escape or Space to pick a different destination instead"

        Rectangle {
            anchors.fill: parent
            radius: 16
            color: "transparent"
            border.width: 1
            border.color: Qt.rgba(root.palette.windowText.r, root.palette.windowText.g, root.palette.windowText.b, 0.08)
        }

        Column {
            id: content
            width: parent.width - 32
            x: 16
            y: 16
            spacing: 12

            RowLayout {
                width: parent.width
                spacing: 10
                LaneUi.LaneIcon {
                    iconName: "launch"
                    Layout.preferredWidth: 22
                    Layout.preferredHeight: 22
                }
                Column {
                    Layout.fillWidth: true
                    spacing: 1
                    QQC.Label {
                        id: headline
                        width: parent.width
                        text: controller.expanding ? "Expanding link" : "Opening in " + controller.holdTargetName
                        font.pixelSize: LaneUi.Theme.px(15)
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    QQC.Label {
                        width: parent.width
                        text: controller.expanding ? controller.expandingHost
                              : controller.holdDestinationKey.length > 0 ? controller.holdDestinationKey : controller.currentPrettyUrl
                        opacity: 0.7
                        font.pixelSize: LaneUi.Theme.px(11)
                        elide: Text.ElideMiddle
                        visible: text.length > 0
                    }
                }
            }

            QQC.ProgressBar {
                id: bar
                width: parent.width
                from: 0
                to: 1
                value: root.progress
                indeterminate: controller.expanding
                visible: !(controller.expanding && controller.reduceMotion)
                Accessible.name: controller.expanding ? "Expanding link" : "Time until the link opens"
            }

            Rectangle {
                width: parent.width
                height: 1
                color: Qt.rgba(root.palette.windowText.r, root.palette.windowText.g, root.palette.windowText.b, 0.08)
            }

            RowLayout {
                width: parent.width
                spacing: 6
                QQC.Label {
                    visible: !controller.expanding
                    text: "enter"
                    font.pixelSize: LaneUi.Theme.px(10)
                    font.family: root.hintFont
                    opacity: 0.7
                }
                QQC.Label {
                    visible: !controller.expanding
                    text: "now"
                    font.pixelSize: LaneUi.Theme.px(10)
                    opacity: 0.7
                }
                Item { Layout.fillWidth: true }
                QQC.Label {
                    text: "esc / space"
                    font.pixelSize: LaneUi.Theme.px(10)
                    font.family: root.hintFont
                    opacity: 0.7
                }
                QQC.Label {
                    text: "pick instead"
                    font.pixelSize: LaneUi.Theme.px(10)
                    opacity: 0.7
                }
            }
        }
    }
}
