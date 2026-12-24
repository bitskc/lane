import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import app.lane.ui as LaneUi

LaneUi.ScrollableFormPage {
    title: "Preferences"

    readonly property var policyIds: ["no-rule", "always", "conflict", "never"]
    readonly property var policyLabels: [
        "Ask when Lane does not already know",
        "Ask also when rules disagree",
        "Ask only when rules disagree",
        "Never ask"
    ]

    LaneUi.FormHeader {
        title: "Picker"
    }
    LaneUi.FormCard {
        LaneUi.FormComboBoxDelegate {
            text: "When to ask"
            description: "Rules, remembered sites and web apps open without asking."
            model: policyLabels
            currentIndex: Math.max(0, policyIds.indexOf(controller.pickerPolicy))
            onActivated: controller.pickerPolicy = policyIds[currentIndex]
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormSwitchDelegate {
            text: "Prefer installed web apps"
            description: "Open GitHub, Claude, Outlook and other PWAs automatically when the link belongs to them"
            checked: controller.preferPwa
            onToggled: controller.preferPwa = checked
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormSwitchDelegate {
            text: "Show the full URL in the picker"
            checked: controller.showUrl
            onToggled: controller.showUrl = checked
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormSwitchDelegate {
            text: "Close picker when clicking the dimmed background"
            checked: controller.closeOnFocusLoss
            onToggled: controller.closeOnFocusLoss = checked
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormSwitchDelegate {
            text: "Pause before opening"
            description: "Hold remembered, app, and default opens for a moment so you can undo."
            checked: controller.holdAutoOpen
            onToggled: controller.holdAutoOpen = checked
        }
        LaneUi.FormDelegateSeparator { visible: controller.holdAutoOpen }
        LaneUi.FormSpinBoxDelegate {
            id: holdMsDelegate
            visible: controller.holdAutoOpen
            label: "Pause duration"
            value: controller.holdMs
            from: 400
            to: 5000
            stepSize: 100
            textFromValue: (value) => (value / 1000).toFixed(1) + "s"
            valueFromText: (text) => Math.round(parseFloat(text) * 1000)
            onValueModified: controller.holdMs = value
        }
    }

    LaneUi.FormSectionText {
        visible: controller.canReadShift
        text: "Hold Shift while clicking a link to choose where it opens, even when a rule or a remembered choice would open it."
    }

    LaneUi.FormHeader {
        title: "Links"
    }
    LaneUi.FormCard {
        LaneUi.FormSwitchDelegate {
            text: "Unwrap Outlook / Teams safe links"
            description: "Rules see the real destination. The original wrapper is still opened."
            checked: controller.unwrapO365
            onToggled: controller.unwrapO365 = checked
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormSwitchDelegate {
            text: "Expand short URLs"
            description: "Only known link shorteners are followed. Private and local addresses never are."
            checked: controller.unshorten
            onToggled: controller.unshorten = checked
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormSwitchDelegate {
            text: "Clean links before routing"
            description: "Strip tracking parameters (utm_*, fbclid, gclid) before rules match and before the browser opens the link."
            checked: controller.stripTrackingParams
            onToggled: controller.stripTrackingParams = checked
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormSwitchDelegate {
            text: "Enable per-Activity routing"
            description: "Limit rules to a Plasma Activity and set a fallback for each one. Does nothing without Plasma Activities."
            checked: controller.activityRoutingEnabled
            onToggled: controller.activityRoutingEnabled = checked
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormSwitchDelegate {
            text: "Recent links in the tray menu"
            description: "The last 10 links, kept in memory only. Links opened in a private window are left out. Turning this off clears the list."
            checked: controller.recentLinks
            onToggled: controller.recentLinks = checked
        }
    }

    LaneUi.FormHeader {
        title: "Notifications"
    }
    LaneUi.FormCard {
        LaneUi.FormSwitchDelegate {
            text: "Show a notification after opening"
            checked: controller.toastEnabled
            onToggled: controller.toastEnabled = checked
        }
        LaneUi.FormDelegateSeparator {}
        LaneUi.FormSwitchDelegate {
            text: "Watch for default-browser takeover"
            description: "Alert when another app or a browser update replaces Lane as the default handler, with one click to restore it."
            checked: controller.watchdogEnabled
            onToggled: controller.watchdogEnabled = checked
        }
    }

    LaneUi.FormHeader {
        title: "Backup"
    }
    LaneUi.FormCard {
        LaneUi.FormButtonDelegate {
            text: "Export settings"
            description: "Save your rules, destinations and remembered sites to a file."
            iconName: "document-save"
            onClicked: controller.chooseConfigFile(true)
        }
        LaneUi.FormButtonDelegate {
            text: "Import settings"
            description: "Replace your settings with a Lane file, or add the rules of a Hurl file (%APPDATA%\\Hurl\\UserSettings.json). You see what it brings first."
            iconName: "document-open"
            onClicked: controller.chooseConfigFile(false)
        }
        LaneUi.FormSectionText {
            objectName: "importSummary"
            visible: controller.importSummary !== ""
            text: controller.importSummary
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignLeft
            onVisibleChanged: if (visible) cancelImportButton.forceActiveFocus(Qt.TabFocusReason)
        }
        RowLayout {
            visible: controller.importSummary !== ""
            Layout.alignment: Qt.AlignRight
            Layout.margins: LaneUi.Theme.smallSpacing
            spacing: LaneUi.Theme.smallSpacing
            QQC.Button {
                id: cancelImportButton
                text: "Cancel"
                Accessible.name: "Cancel import"
                Accessible.description: controller.importSummary
                onClicked: controller.cancelImport()
            }
            QQC.Button {
                objectName: "confirmImport"
                text: controller.importAddsRules ? "Add these rules" : "Replace my settings"
                Accessible.description: controller.importSummary
                onClicked: controller.confirmImport()
            }
        }
        LaneUi.FormSectionText {
            objectName: "configMessage"
            visible: controller.configMessage !== ""
            text: controller.configMessage
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            // Accessible.announce needs Qt 6.8.
            onTextChanged: if (text !== "" && typeof Accessible.announce === "function") Accessible.announce(text)
        }
    }
}
