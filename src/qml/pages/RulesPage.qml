import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import app.lane.ui as LaneUi

LaneUi.ScrollableFormPage {
    id: page
    title: "Rules"

    readonly property var scopes: ["domain", "path", "any"]
    readonly property var scopeLabels: ["Domain", "Path", "Entire URL"]
    // First entry clears a rule's Activity scope; the rest come from the
    // running activities service (empty on non-Plasma desktops).
    readonly property var activityIds: [""].concat(controller.availableActivities.map(function(a) { return a.id }))
    readonly property var activityLabels: ["Any activity"].concat(controller.availableActivities.map(function(a) { return a.name }))
    property var danglingHosts: []
    // Bumped on every settingsChanged so targetMissing (below) — which
    // calls controller.targetExists(), a method, not a NOTIFYable
    // property — re-evaluates. A QML binding only tracks property reads;
    // without this it would freeze at whatever targetExists() returned
    // when the delegate was created, going stale the moment a custom
    // target is removed without a full RulesPage reload.
    property int settingsRevision: 0
    property int rulesRevision: 0
    // Both revisions are read so the result follows rule and settings edits.
    readonly property string linkResult: page.settingsRevision >= 0 && page.rulesRevision >= 0
        && controller.currentActivityId !== null ? controller.testLink(testField.text) : ""
    // Screen readers hear the result once typing pauses, not on every key.
    onLinkResultChanged: announceResult.restart()

    function refreshDangling() {
        danglingHosts = controller.danglingRememberedHosts()
    }

    Component.onCompleted: refreshDangling()
    Timer {
        id: announceResult
        interval: 700
        // Accessible.announce needs Qt 6.8.
        onTriggered: if (page.linkResult !== "" && typeof linkResultText.Accessible.announce === "function")
            linkResultText.Accessible.announce(page.linkResult)
    }
    Connections {
        target: controller.ruleModel
        function onRulesChanged() { page.rulesRevision++ }
    }
    Connections {
        target: controller
        function onSettingsChanged() {
            page.refreshDangling()
            page.settingsRevision++
        }
    }

    LaneUi.FormHeader {
        title: "Test a link"
    }
    LaneUi.FormCard {
        LaneUi.FormTextFieldDelegate {
            id: testField
            objectName: "testLinkField"
            label: "Link"
            accessibleName: "Link to test"
            description: "See where a link would go. Nothing is opened."
            placeholderText: "Paste a link"
        }
        LaneUi.FormSectionText {
            id: linkResultText
            objectName: "testLinkResult"
            visible: text !== ""
            horizontalAlignment: Text.AlignLeft
            text: page.linkResult
            textFormat: Text.PlainText
        }
    }

    LaneUi.FormHeader {
        title: "Rules"
    }
    LaneUi.FormSectionText {
        horizontalAlignment: Text.AlignLeft
        text: "Lane checks rules from top to bottom and uses the first one that matches, before remembered destinations and web apps."
            + (controller.activityRoutingEnabled ? " A rule for the current Activity comes before rules for any Activity." : "")
            + (controller.pickerPolicy === "conflict" || controller.pickerPolicy === "always"
               ? " Your picker setting asks you when matching rules point to different places." : "")
    }
    LaneUi.FormCard {
        Repeater {
            id: ruleRepeater
            model: controller.ruleModel
            delegate: ColumnLayout {
                id: rule
                objectName: "ruleRow"
                property bool expanded: false
                required property int index
                required property string pattern
                required property string scope
                required property string targetId
                required property bool ruleEnabled
                required property string activity
                required property bool isRegex
                required property string location
                readonly property int ruleIndex: index
                readonly property bool targetMissing: page.settingsRevision >= 0 && !controller.targetExists(targetId)
                readonly property bool targetHidden: page.settingsRevision >= 0 && controller.targetHidden(targetId)
                // 0 is "Any activity"; -1 is a value no running Activity has.
                readonly property int activityChoice: {
                    const _a = controller.availableActivities // re-evaluate when the list changes
                    if (activity.trim() === "") return 0
                    const i = controller.activityIndex(activity)
                    return i < 0 ? -1 : i + 1
                }
                readonly property string targetName: targetMissing ? "a missing destination"
                    : page.settingsRevision >= 0 ? controller.displayNameFor(targetId) : ""
                // Names the rule in controls that are read on their own.
                readonly property string spokenName: "rule " + (ruleIndex + 1)
                    + (pattern.trim() === "" ? "" : ", " + pattern)
                readonly property string summary: (ruleIndex + 1) + ". "
                    + (pattern.trim() === "" ? "Nothing to match yet"
                       : location === "process" ? "Links from " + pattern : pattern)
                    + " opens in " + targetName + (ruleEnabled ? "" : " (off)")
                function edit() {
                    expanded = true
                    patternField.textField.forceActiveFocus(Qt.TabFocusReason)
                }
                // The delegate moves with its rule, so focus stays on the button
                // unless it just became disabled at the top or bottom.
                function move(by, pressed, other) {
                    controller.ruleModel.move(ruleIndex, ruleIndex + by)
                    const next = pressed.enabled ? pressed : other
                    next.forceActiveFocus(Qt.TabFocusReason)
                }
                // Set when a rule above always matches first.
                readonly property var shadow: page.settingsRevision >= 0 && page.rulesRevision >= 0
                    ? controller.ruleShadow(ruleIndex) : ({})
                spacing: 0
                Layout.fillWidth: true

                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: LaneUi.Theme.horizontalPadding
                    Layout.rightMargin: LaneUi.Theme.horizontalPadding
                    Layout.topMargin: LaneUi.Theme.smallSpacing
                    Layout.bottomMargin: LaneUi.Theme.smallSpacing
                    spacing: LaneUi.Theme.smallSpacing
                    QQC.Label {
                        Layout.fillWidth: true
                        text: rule.summary
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font.pointSize: LaneUi.Theme.titleSize
                        TapHandler { onTapped: rule.expanded = !rule.expanded }
                    }
                    // Quiet buttons: the rule is the content, not its controls.
                    QQC.ToolButton {
                        id: editButton
                        objectName: "ruleEdit"
                        text: rule.expanded ? "Done" : "Edit"
                        background: LaneUi.FormDelegateBackground { control: editButton }
                        Accessible.name: (rule.expanded ? "Done editing " : "Edit ") + rule.spokenName
                        onClicked: rule.expanded = !rule.expanded
                    }
                    QQC.ToolButton {
                        id: upButton
                        objectName: "ruleUp"
                        text: "\u2191"
                        implicitWidth: implicitHeight
                        background: LaneUi.FormDelegateBackground { control: upButton }
                        Accessible.name: "Move up " + rule.spokenName
                        QQC.ToolTip.visible: hovered
                        QQC.ToolTip.text: "Move up"
                        enabled: rule.ruleIndex > 0
                        onClicked: rule.move(-1, upButton, downButton)
                    }
                    QQC.ToolButton {
                        id: downButton
                        objectName: "ruleDown"
                        text: "\u2193"
                        implicitWidth: implicitHeight
                        background: LaneUi.FormDelegateBackground { control: downButton }
                        Accessible.name: "Move down " + rule.spokenName
                        QQC.ToolTip.visible: hovered
                        QQC.ToolTip.text: "Move down"
                        enabled: rule.ruleIndex < ruleRepeater.count - 1
                        onClicked: rule.move(1, downButton, upButton)
                    }
                }
                RowLayout {
                    visible: targetMissing || targetHidden
                    Layout.fillWidth: true
                    Layout.leftMargin: LaneUi.Theme.horizontalPadding
                    Layout.rightMargin: LaneUi.Theme.horizontalPadding
                    Layout.bottomMargin: LaneUi.Theme.smallSpacing
                    spacing: LaneUi.Theme.smallSpacing
                    LaneUi.LaneIcon {
                        iconName: "data-warning"
                        Layout.alignment: Qt.AlignTop
                        Layout.preferredWidth: LaneUi.Theme.px(16)
                        Layout.preferredHeight: LaneUi.Theme.px(16)
                    }
                    QQC.Label {
                        Layout.fillWidth: true
                        text: targetHidden
                              ? "This rule's destination is hidden, so the rule never matches. Show it again in Browsers & apps or pick another one."
                              : "This rule's destination no longer exists. Pick a new one or remove the rule; it will never match until you do. Saved as " + targetId + "."
                        color: LaneUi.Theme.neutralText(page.palette.window)
                        font.pointSize: LaneUi.Theme.smallSize
                        wrapMode: Text.WordWrap
                    }
                }
                QQC.Label {
                    objectName: "ruleBadRegex"
                    visible: isRegex && pattern.trim() !== "" && !controller.regexUsable(pattern)
                    Layout.fillWidth: true
                    Layout.leftMargin: LaneUi.Theme.horizontalPadding
                    Layout.rightMargin: LaneUi.Theme.horizontalPadding
                    Layout.bottomMargin: LaneUi.Theme.smallSpacing
                    text: "This regular expression is not valid (or is over 128 characters), so the rule never matches."
                    color: LaneUi.Theme.neutralText(page.palette.window)
                    font.pointSize: LaneUi.Theme.smallSize
                    wrapMode: Text.WordWrap
                }
                RowLayout {
                    visible: rule.shadow.by !== undefined
                    Layout.fillWidth: true
                    Layout.leftMargin: LaneUi.Theme.horizontalPadding
                    Layout.rightMargin: LaneUi.Theme.horizontalPadding
                    Layout.bottomMargin: LaneUi.Theme.smallSpacing
                    spacing: LaneUi.Theme.smallSpacing
                    QQC.Label {
                        objectName: "ruleShadowed"
                        Layout.fillWidth: true
                        text: rule.shadow.by === undefined ? ""
                              : "Rule " + (rule.shadow.by + 1) + " already matches everything this rule does."
                        color: LaneUi.Theme.neutralText(page.palette.window)
                        font.pointSize: LaneUi.Theme.smallSize
                        wrapMode: Text.WordWrap
                    }
                    QQC.ToolButton {
                        id: moveAboveButton
                        objectName: "ruleMoveAbove"
                        // Moving a rule with the same destination would change nothing.
                        visible: rule.shadow.differs === true
                        text: rule.shadow.by === undefined ? "" : "Move above rule " + (rule.shadow.by + 1)
                        background: LaneUi.FormDelegateBackground { control: moveAboveButton }
                        Accessible.name: text + ", " + rule.spokenName
                        onClicked: {
                            controller.ruleModel.move(rule.ruleIndex, rule.shadow.by)
                            editButton.forceActiveFocus(Qt.TabFocusReason)
                        }
                    }
                }
                ColumnLayout {
                    visible: rule.expanded
                    Layout.fillWidth: true
                    spacing: 0

                    LaneUi.FormTextFieldDelegate {
                        id: patternField
                        objectName: "rulePattern"
                        label: location === "process" ? "When the link comes from" : "When the link matches"
                        accessibleName: label + ", " + rule.spokenName
                        placeholderText: location === "process" ? "For example slack.exe" : "For example github.com"
                        text: pattern
                        onEditingFinished: controller.ruleModel.setPattern(ruleIndex, text)
                    }
                    LaneUi.FormSectionText {
                        visible: location === "title" || (location === "process" && !controller.canReadSender)
                        text: "This rule looks at the program or window a link came from. Lane cannot see that on this system, so the rule never applies."
                    }
                    LaneUi.FormComboBoxDelegate {
                        objectName: "ruleLocation"
                        visible: controller.canReadSender && location !== "title"
                        text: "Match"
                        accessibleName: text + ", " + rule.spokenName
                        model: ["The link", "The app it came from"]
                        currentIndex: location === "process" ? 1 : 0
                        onActivated: controller.ruleModel.setLocation(ruleIndex, currentIndex === 1 ? "process" : "url")
                    }
                    LaneUi.FormComboBoxDelegate {
                        visible: location === "url"
                        text: "Look at"
                        accessibleName: text + ", " + rule.spokenName
                        model: page.scopeLabels
                        currentIndex: Math.max(0, page.scopes.indexOf(scope))
                        onActivated: controller.ruleModel.setScope(ruleIndex, page.scopes[currentIndex])
                    }
                    LaneUi.FormComboBoxDelegate {
                        visible: controller.activityRoutingEnabled
                        text: "Only in Activity"
                        accessibleName: text + ", " + rule.spokenName
                        description: "Restricts this rule to one Plasma Activity. With no Activity selected it applies everywhere."
                        model: page.activityLabels
                        currentIndex: activityChoice
                        displayText: activityChoice < 0 ? "Unknown activity (" + activity + ")" : page.activityLabels[activityChoice]
                        onActivated: controller.ruleModel.setActivity(ruleIndex, page.activityIds[currentIndex])
                    }
                    LaneUi.FormComboBoxDelegate {
                        text: "Open in"
                        accessibleName: text + ", " + rule.spokenName
                        model: controller.targetNames
                        currentIndex: controller.targetIds.indexOf(controller.keptTargetId(targetId))
                        displayText: targetMissing ? "Not installed" : targetHidden ? controller.displayNameFor(targetId) : currentText
                        onActivated: controller.ruleModel.setTargetId(ruleIndex, controller.targetIds[currentIndex])
                    }
                    LaneUi.FormSwitchDelegate {
                        text: "Regular expression"
                        Accessible.name: text + ", " + rule.spokenName
                        description: location === "process" ? "Must match the whole app name"
                                                            : "Must match the whole domain, path, or URL"
                        checked: isRegex
                        onToggled: controller.ruleModel.setRegex(ruleIndex, checked)
                    }
                    LaneUi.FormSwitchDelegate {
                        objectName: "ruleEnabled"
                        text: "Enabled"
                        Accessible.name: text + ", " + rule.spokenName
                        checked: ruleEnabled
                        onToggled: controller.ruleModel.setEnabledAt(ruleIndex, checked)
                    }
                    LaneUi.FormButtonDelegate {
                        text: "Remove rule"
                        Accessible.name: "Remove " + rule.spokenName
                        iconName: "list-remove"
                        onClicked: controller.ruleModel.removeAt(ruleIndex)
                    }
                }
                LaneUi.FormDelegateSeparator {}
            }
        }
        LaneUi.FormButtonDelegate {
            objectName: "addRule"
            text: "Add rule"
            iconName: "list-add"
            onClicked: {
                controller.ruleModel.addRule("", controller.defaultTargetId)
                ruleRepeater.itemAt(ruleRepeater.count - 1).edit()
            }
        }
    }

    LaneUi.FormHeader {
        title: "Per-Activity fallbacks"
        visible: controller.activityRoutingEnabled && controller.availableActivities.length > 0
    }
    LaneUi.FormCard {
        visible: controller.activityRoutingEnabled && controller.availableActivities.length > 0
        LaneUi.FormTextDelegate {
            text: "Used instead of the overall fallback target while one of these Activities is active and no rule or remembered destination matches."
            description: " "
        }
        Repeater {
            model: controller.availableActivities
            delegate: LaneUi.FormComboBoxDelegate {
                required property var modelData
                text: modelData.name
                accessibleName: "Fallback while in " + modelData.name
                // Index 0 is "Use default" (empty = fall through to
                // defaultTargetId, router.cpp's own fallback order).
                model: ["Use default"].concat(controller.targetNames)
                currentIndex: {
                    const _r = page.settingsRevision // force re-eval on settingsChanged
                    const id = controller.activityDefaultTarget(modelData.id)
                    return id.length === 0 ? 0 : Math.max(0, controller.targetIds.indexOf(id) + 1)
                }
                onActivated: controller.setActivityDefaultTarget(modelData.id,
                    currentIndex === 0 ? "" : controller.targetIds[currentIndex - 1])
            }
        }
    }

    LaneUi.FormHeader {
        title: "Remembered destinations"
    }
    LaneUi.FormCard {
        LaneUi.FormTextDelegate {
            visible: controller.rememberedHosts.length === 0
            text: "None yet"
            description: "Use Always for this destination in the picker."
        }
        Repeater {
            model: controller.rememberedHosts
            delegate: RowLayout {
                required property string modelData
                readonly property string targetId: page.settingsRevision >= 0 ? controller.rememberedTarget(modelData) : ""
                readonly property bool targetMissing: page.settingsRevision >= 0 && !controller.targetExists(targetId)
                readonly property bool targetHidden: page.settingsRevision >= 0 && controller.targetHidden(targetId)
                Layout.fillWidth: true

                LaneUi.FormComboBoxDelegate {
                    objectName: "rememberedRow"
                    Layout.fillWidth: true
                    text: modelData
                    accessibleName: "Opens " + modelData + " in"
                    description: targetMissing ? "Destination no longer exists (" + targetId + ")"
                        : targetHidden ? "Hidden, so not used until you show it again" : ""
                    model: controller.targetNames
                    currentIndex: controller.targetIds.indexOf(controller.keptTargetId(targetId))
                    displayText: targetMissing ? "Not installed" : targetHidden ? controller.displayNameFor(targetId) : currentText
                    onActivated: controller.setRememberedTarget(modelData, controller.targetIds[currentIndex])
                }
                QQC.ToolButton {
                    text: "Forget"
                    Layout.rightMargin: LaneUi.Theme.largeSpacing
                    Accessible.name: "Forget " + modelData
                    onClicked: controller.forgetHost(modelData)
                }
            }
        }
        LaneUi.FormButtonDelegate {
            visible: page.danglingHosts.length > 0
            text: "Clear " + page.danglingHosts.length + " broken " + (page.danglingHosts.length === 1 ? "entry" : "entries")
            description: "Removes remembered destinations pointing at a target that is no longer installed."
            iconName: "edit-clear-history"
            Accessible.name: "Clear " + page.danglingHosts.length + " broken remembered "
                + (page.danglingHosts.length === 1 ? "entry" : "entries")
            onClicked: {
                controller.clearDeadRemembered()
                page.refreshDangling()
            }
        }
    }
}
