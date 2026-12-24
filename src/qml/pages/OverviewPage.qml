import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import QtQuick.Window
import app.lane.ui as LaneUi

LaneUi.ScrollableFormPage {
    id: page

    signal showBrowsers()

    readonly property bool checklist: controller.firstRunChecklist
    // The handler answer arrives late, so the last tick can come from anywhere.
    readonly property bool allStepsDone: checklist && controller.isDefaultBrowser && controller.autostart
        && controller.firstRunSteps.indexOf("browsers") >= 0 && controller.firstRunSteps.indexOf("picker") >= 0
    onAllStepsDoneChanged: if (allStepsDone) controller.endFirstRunChecklist()
    Component.onCompleted: if (allStepsDone) controller.endFirstRunChecklist()

    readonly property string defaultBrowserText: {
        if (controller.isDefaultBrowser)
            return "Lane is handling http and https links. mailto and PDF stay with their own apps."
        var text = "Nothing changes until you press the button."
        if (controller.defaultHandlerStatus === "partial")
            text = "Lane handles only part of your links. The button fixes both http and https."
        else if (controller.defaultHandlerStatus === "declined")
            text = "The last change request was declined or dismissed. Try again when you are ready."
        else if (controller.defaultHandlerStatus === "other-copy")
            text = "A different copy of Lane is the handler. This copy can claim it."
        if (controller.defaultHandlerName !== "")
            text = "Links open in " + controller.defaultHandlerName + " now. " + text
        if (Qt.platform.os === "windows")
            text += " The button opens Windows Settings; choose Lane there for both HTTP and HTTPS."
        return text
    }
    readonly property string autostartText: controller.autostartMessage !== ""
        ? controller.autostartMessage : "Keeps the picker instant."

    // One row: a tick or step number, what it is, and the button that does it.
    component Step: RowLayout {
        id: step
        property string mark
        property bool done: false
        property string title
        property string description
        property string action
        property bool primary: false
        property bool repeatable: false
        property string buttonName
        signal activated()

        Layout.fillWidth: true
        Layout.leftMargin: LaneUi.Theme.horizontalPadding
        Layout.rightMargin: LaneUi.Theme.horizontalPadding
        Layout.topMargin: LaneUi.Theme.verticalPadding
        Layout.bottomMargin: LaneUi.Theme.verticalPadding
        spacing: LaneUi.Theme.largeSpacing

        Rectangle {
            id: badge
            Layout.preferredWidth: LaneUi.Theme.px(26)
            Layout.preferredHeight: LaneUi.Theme.px(26)
            radius: width / 2
            color: step.done ? palette.highlight : "transparent"
            // Black or white, whichever reads on the accent colour.
            readonly property color onHighlight: LaneUi.Theme.isDark(palette.highlight) ? "white" : "black"
            border.width: step.done ? 0 : 1
            border.color: palette.windowText
            QQC.Label {
                anchors.centerIn: parent
                Accessible.ignored: true
                text: step.done ? "\u2713" : step.mark
                color: step.done ? parent.onHighlight : palette.windowText
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Accessible.role: Accessible.StaticText
            Accessible.name: step.title + (step.done ? ", done. " : ", not done. ") + step.description
            QQC.Label {
                Layout.fillWidth: true
                text: step.title
                wrapMode: Text.Wrap
                font.pointSize: LaneUi.Theme.titleSize
                Accessible.ignored: true
            }
            QQC.Label {
                Layout.fillWidth: true
                text: step.description
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font.pointSize: LaneUi.Theme.smallSize
                opacity: 0.75
                Accessible.ignored: true
            }
        }
        QQC.Button {
            objectName: step.buttonName
            visible: !step.done || step.repeatable
            text: step.action
            // Filled with the accent: Fusion draws "highlighted" as a thin
            // outline, which does not read as the main action.
            palette.button: step.primary ? step.palette.highlight : step.palette.button
            palette.buttonText: step.primary ? badge.onHighlight : step.palette.buttonText
            // A step that just got ticked takes its button away; keep the
            // keyboard somewhere useful.
            onVisibleChanged: if (!visible && activeFocus) nextItemInFocusChain().forceActiveFocus(Qt.TabFocusReason)
            onClicked: step.activated()
            Keys.onReturnPressed: clicked()
            Keys.onEnterPressed: clicked()
        }
    }

    LaneUi.FormHeader {
        visible: page.checklist
        title: "Get started"
    }
    LaneUi.FormCard {
        visible: page.checklist
        Step {
            mark: "1"
            title: "Make Lane your default browser"
            description: page.defaultBrowserText
            done: controller.isDefaultBrowser
            action: "Use Lane as default browser"
            primary: true
            buttonName: "firstRunDefault"
            onActivated: controller.makeDefaultBrowser()
        }
        LaneUi.FormDelegateSeparator {}
        Step {
            mark: "2"
            title: "Start Lane when you log in"
            description: page.autostartText
            done: controller.autostart
            action: "Start at login"
            buttonName: "firstRunAutostart"
            onActivated: controller.autostart = true
        }
        LaneUi.FormDelegateSeparator {}
        Step {
            mark: "3"
            title: "Turn off browsers you do not use"
            description: (controller.targetCount === 1 ? "1 destination found."
                          : controller.targetCount + " browsers, profiles and apps found.") + " Each browser has a switch."
            done: controller.firstRunSteps.indexOf("browsers") >= 0
            action: "Choose browsers"
            repeatable: true
            buttonName: "firstRunBrowsers"
            onActivated: page.showBrowsers()
        }
        LaneUi.FormDelegateSeparator {}
        Step {
            mark: "4"
            title: "Try the picker"
            description: "Opens it for example.com. Press Esc to close it without opening anything."
            done: controller.firstRunSteps.indexOf("picker") >= 0
            action: "Try the picker"
            repeatable: true
            buttonName: "firstRunPicker"
            onActivated: {
                controller.completeFirstRunStep("picker")
                controller.openUrl("https://example.com", true)
            }
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormButtonDelegate {
            objectName: "firstRunSkip"
            text: "Skip setup"
            description: "Hides this list for good. Everything here stays available in Settings."
            onClicked: controller.endFirstRunChecklist()
        }
    }

    LaneUi.FormCard {
        visible: controller.notificationsDenied
        LaneUi.FormTextDelegate {
            text: "Notifications are off"
            description: "macOS denied Lane notification permission, so launch and takeover toasts are dropped. Re-enable in System Settings > Notifications."
        }
    }

    LaneUi.FormHeader {
        visible: !page.checklist
        title: "Default browser"
    }
    LaneUi.FormCard {
        visible: !page.checklist
        Step {
            mark: "!"
            title: controller.isDefaultBrowser ? "Lane is your default browser" : "Lane is not your default browser"
            description: page.defaultBrowserText
            done: controller.isDefaultBrowser
            action: "Use Lane as default browser"
            primary: true
            buttonName: "makeDefault"
            onActivated: controller.makeDefaultBrowser()
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormSwitchDelegate {
            text: "Start Lane when I log in"
            description: page.autostartText
            checked: controller.autostart
            onToggled: controller.autostart = checked
        }
    }

    LaneUi.FormHeader {
        title: "This machine"
    }
    LaneUi.FormCard {
        LaneUi.FormTextDelegate {
            text: "Discovered"
            description: controller.targetCount === 1 ? "1 destination"
                         : controller.targetCount + " browsers, profiles and apps"
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormButtonDelegate {
            text: "Rediscover"
            Accessible.name: "Rediscover browsers"
            iconName: "view-refresh"
            onClicked: controller.rediscover()
        }
        LaneUi.FormDelegateSeparator { visible: !page.checklist }
        LaneUi.FormButtonDelegate {
            visible: !page.checklist
            text: "Try the picker"
            iconName: "window"
            onClicked: controller.openUrl("https://example.com", true)
        }
    }

    LaneUi.FormHeader {
        title: "Information"
    }
    LaneUi.FormCard {
        LaneUi.FormTextDelegate {
            text: "Version"
            description: "v" + controller.appVersion
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormTextDelegate {
            text: "License"
            description: "PolyForm Noncommercial 1.0.0. Free for personal and hobby use. Commercial use needs a separate license."
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormButtonDelegate {
            text: "Read the license"
            iconName: "text-html"
            onClicked: controller.openExternalUrl("https://polyformproject.org/licenses/noncommercial/1.0.0/")
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormButtonDelegate {
            text: "Project page on GitHub"
            description: controller.projectUrl
            iconName: "internet-services"
            onClicked: controller.openExternalUrl(controller.projectUrl)
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormTextDelegate {
            text: "Updates"
            description: {
                switch (controller.updateCheckState) {
                case "checking":
                    return "Checking for updates…"
                case "up-to-date":
                    return "Lane v" + controller.appVersion + " is up to date.\n" + controller.updateLastChecked
                case "update-available":
                    return "Lane v" + controller.updateLatestVersion + " is available. You have v" + controller.appVersion + ".\n" + controller.updateLastChecked
                case "failed":
                    return controller.updateErrorMessage + "\n" + controller.updateLastChecked
                default:
                    return "Not checked yet."
                }
            }
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormButtonDelegate {
            text: controller.updateCheckState === "checking" ? "Checking…" : "Check for updates"
            iconName: "view-refresh"
            enabled: controller.updateCheckState !== "checking"
            onClicked: controller.checkForUpdates()
        }
        LaneUi.FormDelegateSeparator { visible: controller.updateCheckState === "update-available" }
        LaneUi.FormButtonDelegate {
            visible: controller.updateCheckState === "update-available"
            text: "Open release page"
            iconName: "download"
            onClicked: controller.openExternalUrl(controller.updateReleaseUrl)
        }
    }
}
