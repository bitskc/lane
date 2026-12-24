import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import app.lane.ui as LaneUi

QQC.ApplicationWindow {
    id: root
    title: "Lane"
    minimumWidth: 880
    minimumHeight: 560
    width: 920
    height: 660
    visible: true
    color: root.palette.window

    Shortcut { sequence: StandardKey.Quit; enabled: controller.quitShortcutEnabled; onActivated: controller.requestQuit() }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.preferredWidth: LaneUi.Theme.px(220)
            Layout.fillHeight: true
            color: Qt.rgba(root.palette.alternateBase.r, root.palette.alternateBase.g, root.palette.alternateBase.b, 0.55)

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 18

                RowLayout {
                    spacing: 10
                    LaneUi.LaneIcon {
                        iconName: "app.lane.Lane"
                        Layout.preferredWidth: 28
                        Layout.preferredHeight: 28
                    }
                    Column {
                        QQC.Label {
                            text: "Lane"
                            font.pixelSize: LaneUi.Theme.px(16)
                            font.weight: Font.DemiBold
                        }
                        QQC.Label {
                            text: "v" + controller.appVersion
                            font.pixelSize: LaneUi.Theme.px(11)
                            opacity: 0.7
                        }
                    }
                }

                LaneUi.SidebarNav {
                    id: nav
                    objectName: "settingsNav"
                    Accessible.role: Accessible.List
                    Accessible.name: "Settings pages"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    // Looking at the browser list ticks that first-run step.
                    onCurrentIndexChanged: if (currentIndex === 1) controller.completeFirstRunStep("browsers")
                    model: ListModel {
                        ListElement { label: "Overview"; iconName: "help-about" }
                        ListElement { label: "Browsers & apps"; iconName: "internet-web-browser" }
                        ListElement { label: "Rules"; iconName: "view-filter" }
                        ListElement { label: "Preferences"; iconName: "settings-configure" }
                    }
                }
            }
        }

        Rectangle {
            implicitWidth: 1
            Layout.fillHeight: true
            color: Qt.rgba(root.palette.windowText.r, root.palette.windowText.g, root.palette.windowText.b, 0.08)
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: nav.currentIndex
            OverviewPage {
                onShowBrowsers: {
                    nav.currentIndex = 1
                    nav.forceActiveFocus(Qt.TabFocusReason)
                }
            }
            TargetsPage {}
            RulesPage {}
            PreferencesPage {}
        }
    }
}
