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

    readonly property int maxRows: 8
    readonly property int rowHeight: LaneUi.Theme.px(48)

    // Key hints are labelled per platform: on macOS Qt.ControlModifier is
    // ⌘ and Qt.AltModifier is ⌥, so the same Shortcut bindings keep
    // working and only the labels change (decision D4).
    readonly property bool mac: Qt.platform.os === "osx"
    readonly property string hintCopy: mac ? "⌘C" : "^C"
    readonly property string hintAltP: mac ? "⌥P" : "alt+p"
    readonly property string hintAltN: mac ? "⌥N" : "alt+n"
    readonly property string hintAltE: mac ? "⌥E" : "alt+e"
    readonly property string hintAltA: mac ? "⌥A" : "alt+a"
    readonly property string hintAltF: mac ? "⌥F" : "alt+f"
    readonly property string hintAltS: mac ? "⌥S" : "alt+s"
    readonly property string hintAltR: mac ? "⌥R" : "alt+r"
    readonly property string hintAltO: mac ? "⌥O" : "alt+o"
    readonly property string hintAltL: mac ? "⌥L" : "alt+l"
    // The list of every action and its key, shown in place of the destinations.
    property bool showKeys: false
    // The key list cannot shrink, so on a short screen the two extra lines
    // make room for it. They are back as soon as it closes.
    readonly property bool tight: showKeys && height < keys.implicitHeight + LaneUi.Theme.px(300)
    function toggleKeys() {
        showKeys = !showKeys
        filterField.forceActiveFocus()
        // Focus stays on the filter, so say it. announce() is Qt 6.8 and later.
        if (showKeys && filterField.Accessible.announce)
            filterField.Accessible.announce("Actions and shortcuts shown. Tab to reach them, Escape to go back.")
    }
    // Arrows and typing move the selection while focus stays on the filter,
    // so say where it landed. announce() is Qt 6.8 and later.
    function announceSelection() {
        if (!filterField.Accessible.announce || showKeys)
            return
        list.forceLayout()
        const row = list.currentItem
        if (list.count === 0)
            filterField.Accessible.announce("No matching destinations")
        else if (row)
            filterField.Accessible.announce(row.spokenName + ", " + (list.currentIndex + 1) + " of " + list.count)
    }
    function step(delta) {
        if (delta > 0)
            list.incrementCurrentIndex()
        else
            list.decrementCurrentIndex()
        controller.clearPickerNotice()
        announceSelection()
    }

    // A picker that opens under the pointer must keep the suggested row, so
    // nothing is selected until the pointer leaves where it was last counted.
    // Updating that anchor on every event would lose slow, 1px-a-time movement.
    property bool pointerSeen: false
    property point pointerAt
    function pointerMoved(area, index) {
        const at = area.mapToItem(null, area.mouseX, area.mouseY)
        // The slack absorbs rounding while the card is still scaling in.
        if (pointerSeen) {
            if (Math.abs(at.x - pointerAt.x) + Math.abs(at.y - pointerAt.y) <= 1)
                return
            list.currentIndex = index
        }
        pointerSeen = true
        pointerAt = at
    }

    // The address line is a text field while this is set. Everything that would
    // act on the link as it was is disabled meanwhile.
    property bool editing: false

    function startEditing() {
        showKeys = false
        editing = true
        editField.text = controller.editableUrl
        editField.forceActiveFocus()
        editField.selectAll()
    }
    function stopEditing() {
        editing = false
        controller.clearPickerNotice()
        filterField.forceActiveFocus()
    }
    // Hints read better in the system UI font than monospace on macOS.
    readonly property string hintFont: mac ? "" : "monospace"
    // Digits, Ctrl+C, comma and period are bound to the filter field's
    // Keys.onPressed, so their badges and labels must track that focus.
    // A single gate keeps the row badge, the accessible name, and the
    // footer hints honest together.
    readonly property bool fieldHintsActive: filterField.activeFocus && filterField.text.length === 0
    // Ctrl+C is handled by the field before the empty-text early return
    // (Keys.onPressed above), so it stays live while the user types. Its
    // hint gates on focus only, not on the empty field.
    readonly property bool copyHintActive: filterField.activeFocus

    onVisibleChanged: {
        if (visible) {
            width = Screen.width
            height = Screen.height
        }
    }

    // Per click, not per show: a second link can arrive while the picker is
    // already up, and then `visible` does not change.
    Connections {
        target: controller
        function onPickerOpened() {
            root.editing = false
            root.showKeys = false
            root.pointerSeen = false
            filterField.text = ""
            // The suggestion is a flag on a row now, not the pinned head:
            // select it so Enter still opens it even when the user's
            // ordering put something else first.
            list.currentIndex = Math.max(0, controller.pickerModel.suggestedIndex)
            filterField.forceActiveFocus()
        }
    }

    // On macOS and Windows focus loss closes the overlay (closeOnFocusLoss).
    // A click on the dim already cancels; this covers clicks outside the app
    // and Alt+Tab. Not on Linux: transient focus loss on Linux (notification steals, another
    // window claiming focus) must not cancel a mid-selection picker.
    onActiveChanged: {
        if (visible && !active && (mac || Qt.platform.os === "windows") && controller.closeOnFocusLoss && !controller.pickerWasWaiting()) controller.cancelPicker()
    }

    Shortcut { sequence: StandardKey.Quit; enabled: controller.quitShortcutEnabled; onActivated: controller.requestQuit() }

    Shortcut {
        sequence: "Escape"
        // When the filter has text, Esc clears it first instead of
        // dismissing the overlay; a second Esc on an empty filter cancels.
        onActivated: {
            if (root.showKeys) {
                root.toggleKeys()
            } else if (root.editing) {
                root.stopEditing()
            } else if (filterField.text.length > 0) {
                filterField.text = ""
            } else {
                controller.cancelPicker()
            }
        }
    }
    // Zero-target recovery shortcuts: only useful when nothing is
    // discovered, so they stay disabled while a real list is showing or
    // while a filter is typed. (controller.targetCount is not usable as
    // the condition; it counts the built-in action targets and is never 0.)
    Shortcut {
        sequence: "Alt+S"
        enabled: list.count === 0 && filterField.text.length === 0
        onActivated: controller.openSettings()
    }
    Shortcut {
        sequence: "Alt+R"
        enabled: list.count === 0 && filterField.text.length === 0
        onActivated: controller.rediscover()
    }
    // Return and Enter press the button Tab has reached; anywhere else they open
    // the selected row. A shortcut takes the key before the button sees it.
    function confirm() {
        const item = root.activeFocusItem
        if (editing) {
            if (controller.editLink(editField.text))
                stopEditing()
        } else if (item && item.visualFocus && item !== alwaysBox && item !== appBox)
            item.clicked()
        else if (showKeys)
            toggleKeys() // never open a row that is not on screen
        else if (list.count > 0)
            controller.pick(list.currentIndex)
    }
    Shortcut { sequence: "Return"; onActivated: root.confirm() }
    Shortcut { sequence: "Enter"; onActivated: root.confirm() }
    Shortcut { sequence: "Down"; onActivated: root.step(1) }
    Shortcut { sequence: "Up"; onActivated: root.step(-1) }
    Shortcut { sequence: "Alt+L"; onActivated: root.startEditing() }
    Shortcut { sequence: "Alt+A"; onActivated: controller.alwaysForHost = !controller.alwaysForHost }
    Shortcut { sequence: "Alt+F"; enabled: !root.editing; onActivated: controller.alwaysForApp = !controller.alwaysForApp }
    Shortcut {
        sequence: "Alt+N"
        enabled: !root.editing && list.currentIndex >= 0 && list.currentItem !== null
        onActivated: controller.pickNewWindow(list.currentItem.targetId)
    }
    Shortcut {
        sequence: "Alt+P"
        enabled: !root.editing && list.currentIndex >= 0 && list.currentItem !== null
        onActivated: controller.pickPrivate(list.currentItem.targetId)
    }
    Shortcut { sequence: "Alt+E"; enabled: !root.editing; onActivated: controller.emailCurrent() }
    Shortcut {
        sequence: "Alt+O"
        enabled: !root.editing && controller.linkChanges.length > 0 && list.currentItem !== null
        onActivated: controller.pickOriginal(list.currentItem.targetId)
    }

    Rectangle {
        id: dim
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, 0.12)
        opacity: root.visible ? 1 : 0
        Behavior on opacity { enabled: !controller.reduceMotion; NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
        MouseArea {
            anchors.fill: parent
            onClicked: if (controller.closeOnFocusLoss) controller.cancelPicker()
        }
    }

    LaneUi.ThemedShadow {
        id: card
        width: Math.min(LaneUi.Theme.px(440), root.width - 32)
        height: content.implicitHeight + 32
        anchors.centerIn: parent
        radius: 16
        fillColor: Qt.rgba(root.palette.window.r, root.palette.window.g, root.palette.window.b, 0.97)
        // Border drawn by the wrapper's inner rectangle.
        shadowColor: "#000000"
        shadowSize: 32
        shadowYOffset: 10
        shadowAlpha: 0.42
        scale: root.visible ? 1 : 0.98
        opacity: root.visible ? 1 : 0
        Behavior on scale { enabled: !controller.reduceMotion; NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
        Behavior on opacity { enabled: !controller.reduceMotion; NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }

        Accessible.role: Accessible.Dialog
        Accessible.name: "Open link"
        Accessible.description: controller.currentHost.length > 0
                                 ? "Choose where to open " + controller.currentHost
                                 : "Choose where to open this link"

        // Border overlay, since ThemedShadow fills a Rectangle.
        Rectangle {
            anchors.fill: parent
            anchors.margins: 0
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
            spacing: 10

            RowLayout {
                width: parent.width
                spacing: 10
                LaneUi.LaneIcon {
                    iconName: controller.currentSecure ? "lock" : "internet-services"
                    Layout.preferredWidth: 18
                    Layout.preferredHeight: 18
                }
                Column {
                    Layout.fillWidth: true
                    spacing: 1
                    QQC.Label {
                        width: parent.width
                        text: controller.currentHost.length ? controller.currentHost : "Open link"
                        font.pixelSize: LaneUi.Theme.px(15)
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    QQC.Label {
                        width: parent.width
                        visible: !root.editing && controller.showUrl && controller.currentPrettyUrl.length > 0
                        text: controller.currentPrettyUrl
                        opacity: 0.7
                        font.pixelSize: LaneUi.Theme.px(11)
                        elide: Text.ElideMiddle
                    }
                    QQC.TextField {
                        id: editField
                        objectName: "linkEdit"
                        width: parent.width
                        visible: root.editing
                        font.pixelSize: LaneUi.Theme.px(11)

                        Accessible.role: Accessible.EditableText
                        Accessible.name: "Link address"
                        Accessible.description: "Enter applies the edited address, Escape restores it"
                    }
                }
                QQC.AbstractButton {
                    id: editButton
                    objectName: "editLink"
                    Layout.preferredWidth: editLabel.implicitWidth + 8
                    Layout.preferredHeight: LaneUi.Theme.px(18)
                    focusPolicy: Qt.TabFocus
                    visible: !root.editing
                    onClicked: root.startEditing()

                    Accessible.role: Accessible.Button
                    Accessible.name: "Edit link"
                    Accessible.description: "Change the address before opening it, shortcut "
                                            + (root.mac ? "Option L" : "Alt L")

                    background: Rectangle {
                        radius: 4
                        color: "transparent"
                        border.width: editButton.visualFocus ? 2 : 0
                        border.color: root.palette.highlight
                    }
                    contentItem: QQC.Label {
                        id: editLabel
                        text: "Edit"
                        font.pixelSize: LaneUi.Theme.px(11)
                        font.underline: editButton.hovered
                        opacity: 0.7
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                }
            }

            RowLayout {
                width: parent.width
                spacing: 8
                enabled: !root.editing
                visible: controller.linkChanges.length > 0

                QQC.Label {
                    objectName: "linkChanges"
                    Layout.fillWidth: true
                    text: controller.linkChanges
                    font.pixelSize: LaneUi.Theme.px(11)
                    opacity: 0.7
                    wrapMode: Text.WordWrap
                }
                QQC.AbstractButton {
                    id: originalButton
                    objectName: "openOriginal"
                    Layout.preferredWidth: originalLabel.implicitWidth + 8
                    Layout.preferredHeight: LaneUi.Theme.px(18)
                    focusPolicy: Qt.TabFocus
                    enabled: list.currentItem !== null
                    onClicked: controller.pickOriginal(list.currentItem.targetId)

                    Accessible.role: Accessible.Button
                    Accessible.name: "Open original link"
                    Accessible.description: "Open the link as it was clicked in the selected destination, shortcut "
                                            + (root.mac ? "Option O" : "Alt O")

                    background: Rectangle {
                        radius: 4
                        color: "transparent"
                        border.width: originalButton.visualFocus ? 2 : 0
                        border.color: root.palette.highlight
                    }
                    contentItem: QQC.Label {
                        id: originalLabel
                        text: "Open original"
                        font.pixelSize: LaneUi.Theme.px(11)
                        font.underline: originalButton.hovered
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                }
            }

            Rectangle {
                width: parent.width
                height: LaneUi.Theme.px(36)
                radius: 10
                color: Qt.rgba(root.palette.windowText.r, root.palette.windowText.g, root.palette.windowText.b, 0.06)
                QQC.Label {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.leftMargin: 12
                    text: "Filter"
                    opacity: 0.7
                    font.pixelSize: LaneUi.Theme.px(13)
                    visible: filterField.text.length === 0
                }
                QQC.TextField {
                    id: filterField
                    objectName: "pickerFilter"
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    background: Item {}
                    onTextChanged: {
                        root.showKeys = false
                        controller.pickerModel.setFilter(text)
                        // While filtering, select the first surviving row;
                        // when the filter is cleared, put the selection back
                        // on the suggested row so Enter keeps meaning
                        // "open the suggestion" in the common no-filter case.
                        list.currentIndex = text.length === 0
                            ? Math.max(0, controller.pickerModel.suggestedIndex)
                            : 0
                        controller.clearPickerNotice()
                        // Later, so the rows for the new filter exist.
                        Qt.callLater(root.announceSelection)
                    }
                    Keys.onDownPressed: root.step(1)
                    Keys.onUpPressed: root.step(-1)
                    // A focused TextField claims plain character keys (digits,
                    // comma, period) and Ctrl+C at the shortcut-override stage
                    // before a sibling Shortcut{} ever sees them, so those
                    // keys are handled here instead. Moving them to a
                    // window-level Shortcut would make it impossible to type
                    // digits into the filter. Return/Enter/Escape/Up/Down/
                    // Alt+A are not claimed that way and stay as Shortcut{}
                    // above. The cost of this split: when Tab moves focus off
                    // the field (to the Always checkbox or ladder buttons)
                    // digits, comma, period and Ctrl+C stop working until
                    // focus returns. That is accepted rather than "fixed" by
                    // moving the handlers, because the number badges only
                    // advertise while the field is focused and empty anyway.
                    Keys.onPressed: (event) => {
                        if (event.modifiers === Qt.ControlModifier && event.key === Qt.Key_C) {
                            controller.copyCurrent()
                            event.accepted = true
                            return
                        }
                        if (filterField.text.length === 0 && event.text === "?") {
                            root.toggleKeys()
                            event.accepted = true
                            return
                        }
                        // Number-pad digits count as digits; its decimal key is not a ladder key.
                        const digit = event.key >= Qt.Key_1 && event.key <= Qt.Key_9
                        const modifiers = digit ? event.modifiers & ~Qt.KeypadModifier : event.modifiers
                        if (filterField.text.length > 0 || modifiers !== Qt.NoModifier) {
                            return
                        }
                        if (digit) {
                            const row = event.key - Qt.Key_1
                            if (root.showKeys) {
                                root.toggleKeys() // the row is not on screen
                                event.accepted = true
                            } else if (row < root.maxRows) {
                                controller.pick(row)
                                event.accepted = true
                            }
                            return
                        }
                        if (event.key === Qt.Key_Comma) {
                            // At the last rung there is nothing left to
                            // narrow to, but the key is still consumed: with
                            // an empty filter a comma is a ladder key, not
                            // text, and letting it fall through would insert
                            // it into the filter and hide the number badges.
                            if (controller.destinationIndex < controller.destinationLadder.length - 1) {
                                controller.destinationIndex = controller.destinationIndex + 1
                            }
                            event.accepted = true
                        } else if (event.key === Qt.Key_Period) {
                            if (controller.destinationIndex > 0) {
                                controller.destinationIndex = controller.destinationIndex - 1
                            }
                            event.accepted = true
                        }
                    }

                    Accessible.role: Accessible.EditableText
                    Accessible.name: "Filter destinations"
                    Accessible.description: "Type to filter the list of destinations; number keys open a row directly when empty, and question mark lists the actions"
                }
            }

            Item {
                width: parent.width
                height: Math.max(root.showKeys ? keys.implicitHeight : 0, list.count === 0 ? root.rowHeight * 2
                                         // Large text must not push the card off the
                                         // screen; the list scrolls instead.
                                         : Math.min(Math.min(root.maxRows, list.count) * root.rowHeight,
                                                    Math.max(root.rowHeight, root.height - LaneUi.Theme.px(260))))

                Item {
                    id: emptyState
                    anchors.fill: parent
                    visible: list.count === 0 && !root.showKeys

                    // "Zero targets" means the picker list itself is empty
                    // with no filter typed. controller.targetCount is not
                    // usable here: it counts the built-in copy/email action
                    // targets too, so it is never 0 and would leave this
                    // recovery state (and the Alt+S/Alt+R shortcuts) dead.
                    readonly property bool zeroTargets: list.count === 0 && !filtering
                    readonly property bool filtering: filterField.text.length > 0

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 6

                        QQC.Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: emptyState.filtering && !emptyState.zeroTargets
                                  ? "No matching destinations"
                                  : "No destinations found"
                            opacity: 0.7
                            font.pixelSize: LaneUi.Theme.px(13)
                            horizontalAlignment: Text.AlignHCenter
                            Layout.preferredWidth: emptyState.width

                            Accessible.role: Accessible.StaticText
                            Accessible.name: text
                        }

                        // Filter miss: Esc now clears the text before
                        // dismissing, so the hint is accurate.
                        QQC.Label {
                            Layout.alignment: Qt.AlignHCenter
                            visible: emptyState.filtering && !emptyState.zeroTargets
                            text: "esc clear"
                            font.pixelSize: LaneUi.Theme.px(10)
                            font.family: root.hintFont
                            opacity: 0.7
                        }

                        // Zero targets at all: nothing to clear, so point
                        // at the real recovery actions.
                        QQC.Label {
                            Layout.alignment: Qt.AlignHCenter
                            visible: emptyState.zeroTargets
                            text: root.hintAltS + " settings · " + root.hintAltR + " rescan"
                            font.pixelSize: LaneUi.Theme.px(10)
                            font.family: root.hintFont
                            opacity: 0.7

                            Accessible.role: Accessible.StaticText
                            Accessible.name: text
                            Accessible.description: "Open settings with " + root.hintAltS + " or rescan for browsers with " + root.hintAltR
                        }
                    }
                }

                ListView {
                    id: list
                    objectName: "pickerList"
                    anchors.fill: parent
                    enabled: !root.editing
                    opacity: enabled ? 1 : 0.5
                    visible: count > 0 && !root.showKeys
                    model: controller.pickerModel
                    clip: true
                    spacing: 0
                    currentIndex: 0
                    boundsBehavior: Flickable.StopAtBounds
                    highlightMoveDuration: 80
                    // More than fits: without this nothing says rows are hidden.
                    QQC.ScrollBar.vertical: QQC.ScrollBar {
                        policy: list.contentHeight > list.height ? QQC.ScrollBar.AlwaysOn : QQC.ScrollBar.AlwaysOff
                        focusPolicy: Qt.NoFocus
                        Accessible.ignored: true
                    }
                    // The notice clears on keyboard selection change (the
                    // Up/Down shortcut and Keys handlers above) and on filter
                    // text change, not here: the row MouseArea moves
                    // currentIndex on pointer movement, so clearing here would let the
                    // pointer dismiss a notice without the user reading it.

                    Accessible.role: Accessible.List
                    Accessible.name: "Destinations"


                    delegate: Rectangle {
                        id: row
                        required property int index
                        required property string targetId
                        required property string name
                        required property string subtitle
                        required property string iconName
                        required property string shortcut
                        required property bool suggested
                        required property string kind
                        required property string colorName

                        // A second line that only repeats the name says nothing.
                        readonly property string detail: kind === "pwa" ? "App"
                            : kind === "action" ? "Action" : (subtitle === name ? "" : subtitle)
                        // Two browsers can each have a "Personal", so the name says which.
                        readonly property string spokenName: name + (detail.length > 0 ? ", " + detail : "")

                        width: ListView.view.width - (list.contentHeight > list.height ? 10 : 0)
                        height: root.rowHeight
                        radius: 10
                        color: ListView.isCurrentItem
                               ? Qt.rgba(root.palette.highlight.r, root.palette.highlight.g, root.palette.highlight.b, 0.36)
                               : "transparent"

                        Accessible.role: Accessible.ListItem
                        Accessible.name: spokenName + (shortcut.length > 0 && root.fieldHintsActive ? ", shortcut " + shortcut : "")
                        Accessible.description: suggested ? "Suggested" : ""

                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            onEntered: root.pointerMoved(this, index)
                            onPositionChanged: root.pointerMoved(this, index)
                            onClicked: controller.pick(index)
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 10
                            LaneUi.LaneIcon {
                                iconName: row.iconName
                                Layout.preferredWidth: 28
                                Layout.preferredHeight: 28
                            }
                            Rectangle {
                                // Container rows carry a color from the browser's
                                // own container definition; an unmapped color name
                                // (containerColor() returning an invalid QColor)
                                // falls back to a neutral dot rather than black,
                                // and this is never the only way a container row
                                // is told apart (its kind/subtitle text still says
                                // so too).
                                visible: kind === "container"
                                Layout.preferredWidth: 8
                                Layout.preferredHeight: 8
                                radius: 4
                                color: colorName.length > 0
                                       ? colorName
                                       : Qt.rgba(root.palette.windowText.r, root.palette.windowText.g, root.palette.windowText.b, 0.35)
                            }
                            Column {
                                Layout.fillWidth: true
                                spacing: 0
                                QQC.Label {
                                    width: parent.width
                                    text: name
                                    font.pixelSize: LaneUi.Theme.px(13)
                                    font.weight: Font.Medium
                                    elide: Text.ElideRight
                                }
                                QQC.Label {
                                    width: parent.width
                                    visible: text.length > 0
                                    text: row.detail
                                    font.pixelSize: LaneUi.Theme.px(11)
                                    // Full strength on the tinted row: 0.7 there is under 4.5:1.
                                    opacity: row.ListView.isCurrentItem ? 1 : 0.7
                                    elide: Text.ElideRight
                                }
                            }
                            Rectangle {
                                // `suggested` travels with the target (a
                                // matching web app or remembered destination)
                                // wherever the user's ordering placed it, so
                                // the badge can sit mid-list now.
                                visible: suggested
                                Layout.preferredWidth: suggestedLabel.implicitWidth + 12
                                Layout.preferredHeight: LaneUi.Theme.px(16)
                                radius: height / 2
                                color: Qt.rgba(root.palette.highlight.r, root.palette.highlight.g, root.palette.highlight.b, 0.15)
                                QQC.Label {
                                    id: suggestedLabel
                                    anchors.centerIn: parent
                                    text: "Suggested"
                                    font.pixelSize: LaneUi.Theme.px(9)
                                    font.weight: Font.DemiBold
                                }
                            }
                            Rectangle {
                                // Digits only reach the pick row while the filter has
                                // focus (see Keys.onPressed above), so the badge must
                                // disappear with it, not just when text hides it.
                                visible: shortcut.length > 0 && root.fieldHintsActive
                                Layout.preferredWidth: LaneUi.Theme.px(20)
                                Layout.preferredHeight: LaneUi.Theme.px(20)
                                radius: 5
                                color: Qt.rgba(root.palette.windowText.r, root.palette.windowText.g, root.palette.windowText.b, 0.08)
                                QQC.Label {
                                    anchors.centerIn: parent
                                    text: shortcut
                                    font.pixelSize: LaneUi.Theme.px(10)
                                    font.weight: Font.DemiBold
                                }
                            }
                        }
                    }
                }

                // Every action with its key. Each is a button, so the mouse and
                // a screen reader reach the ones with no other control.
                GridLayout {
                    id: keys
                    objectName: "pickerKeys"
                    width: parent.width
                    visible: root.showKeys
                    columns: 2
                    columnSpacing: 8
                    rowSpacing: 2

                    component Action: QQC.AbstractButton {
                        id: action
                        property string key
                        property var run
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1 // equal columns
                        implicitHeight: LaneUi.Theme.px(28)
                        focusPolicy: Qt.TabFocus
                        onClicked: {
                            root.toggleKeys()
                            run()
                        }
                        Accessible.role: Accessible.Button
                        Accessible.name: text
                        Accessible.description: "Shortcut " + key
                        background: Rectangle {
                            radius: 4
                            color: action.hovered ? Qt.rgba(root.palette.windowText.r, root.palette.windowText.g, root.palette.windowText.b, 0.06) : "transparent"
                            border.width: action.visualFocus ? 2 : 0
                            border.color: root.palette.highlight
                        }
                        contentItem: RowLayout {
                            spacing: 6
                            opacity: action.enabled ? 1 : 0.4
                            QQC.Label {
                                Layout.fillWidth: true
                                Layout.leftMargin: 4
                                text: action.text
                                font.pixelSize: LaneUi.Theme.px(11)
                                elide: Text.ElideRight
                            }
                            QQC.Label {
                                Layout.rightMargin: 4
                                text: action.key
                                font.pixelSize: LaneUi.Theme.px(10)
                                font.family: root.hintFont
                                opacity: 0.7
                            }
                        }
                    }

                    Action {
                        objectName: "keyPrivate"
                        text: "Private window"
                        key: root.hintAltP
                        enabled: list.currentItem !== null
                        run: () => controller.pickPrivate(list.currentItem.targetId)
                    }
                    Action {
                        text: "New window"
                        key: root.hintAltN
                        enabled: list.currentItem !== null
                        run: () => controller.pickNewWindow(list.currentItem.targetId)
                    }
                    Action {
                        text: "Always for this site"
                        key: root.hintAltA
                        enabled: controller.alwaysBlocked === ""
                        run: () => controller.alwaysForHost = !controller.alwaysForHost
                    }
                    Action {
                        objectName: "keyApp"
                        visible: controller.senderName.length > 0
                        text: "Always for this app"
                        key: root.hintAltF
                        run: () => controller.alwaysForApp = !controller.alwaysForApp
                    }
                    Action {
                        text: "Copy link"
                        key: root.hintCopy
                        run: () => controller.copyCurrent()
                    }
                    Action {
                        text: "Email link"
                        key: root.hintAltE
                        run: () => controller.emailCurrent()
                    }
                    Action {
                        text: "Edit link"
                        key: root.hintAltL
                        run: () => root.startEditing()
                    }
                    Action {
                        text: "Open original"
                        key: root.hintAltO
                        enabled: controller.linkChanges.length > 0 && list.currentItem !== null
                        run: () => controller.pickOriginal(list.currentItem.targetId)
                    }
                    Action {
                        text: "Widen destination"
                        key: "."
                        enabled: controller.alwaysBlocked === "" && controller.destinationIndex > 0
                        run: () => controller.destinationIndex = controller.destinationIndex - 1
                    }
                    Action {
                        text: "Narrow destination"
                        key: ","
                        enabled: controller.alwaysBlocked === "" && controller.destinationIndex < controller.destinationLadder.length - 1
                        run: () => controller.destinationIndex = controller.destinationIndex + 1
                    }
                    QQC.Label {
                        Layout.columnSpan: 2
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        objectName: "keysNote"
                        readonly property int rows: Math.min(list.count, root.maxRows)
                        text: rows === 0 ? "Type to filter."
                              : rows === 1 ? "Type to filter. 1 or Enter opens the row."
                              : "Type to filter. 1 to " + rows + " open a row, Enter opens the selected one."
                        font.pixelSize: LaneUi.Theme.px(10)
                        wrapMode: Text.WordWrap
                        opacity: 0.7
                    }
                }
            }

            Rectangle {
                width: parent.width
                height: 1
                color: Qt.rgba(root.palette.windowText.r, root.palette.windowText.g, root.palette.windowText.b, 0.08)
            }

            QQC.Label {
                id: privateNotice
                width: parent.width
                visible: controller.pickerNotice.length > 0
                text: controller.pickerNotice
                color: LaneUi.Theme.negativeText(root.palette.window)
                font.pixelSize: LaneUi.Theme.px(11)
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter

                Accessible.role: Accessible.StaticText
                Accessible.name: controller.pickerNotice
            }

            ColumnLayout {
                width: parent.width
                spacing: 6
                enabled: !root.editing

                // Only when a stored "Always" applies to this link.
                RowLayout {
                    Layout.fillWidth: true
                    visible: controller.storedChoice !== "" && !emptyState.zeroTargets && !root.tight

                    QQC.Label {
                        objectName: "storedNote"
                        Layout.fillWidth: true
                        text: "Always opens in " + controller.storedChoice
                        font.pixelSize: LaneUi.Theme.px(11)
                        opacity: 0.7
                        elide: Text.ElideRight
                    }
                    QQC.AbstractButton {
                        id: forgetButton
                        objectName: "forgetChoice"
                        Layout.preferredWidth: forgetLabel.implicitWidth + 8
                        Layout.preferredHeight: LaneUi.Theme.px(18)
                        focusPolicy: Qt.TabFocus
                        onClicked: {
                            controller.forgetChoice()
                            filterField.forceActiveFocus()
                        }

                        Accessible.role: Accessible.Button
                        Accessible.name: "Forget that this always opens in " + controller.storedChoice

                        background: Rectangle {
                            radius: 4
                            color: "transparent"
                            border.width: forgetButton.visualFocus ? 2 : 0
                            border.color: root.palette.highlight
                        }
                        contentItem: QQC.Label {
                            id: forgetLabel
                            text: "Forget"
                            font.pixelSize: LaneUi.Theme.px(11)
                            font.underline: forgetButton.hovered
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    visible: !emptyState.zeroTargets
                    QQC.CheckBox {
                        id: alwaysBox
                        objectName: "alwaysBox"
                        LaneUi.Outline { control: alwaysBox }
                        checked: controller.alwaysForHost
                        enabled: controller.alwaysBlocked === ""
                        onToggled: controller.alwaysForHost = checked
                        text: controller.alwaysBlocked !== "" ? controller.alwaysBlocked
                              : controller.currentDestinationKey.length > 0
                              ? "Always for " + controller.currentDestinationKey : "Always for this site"
                        Accessible.name: enabled && list.currentItem ? text + " in " + list.currentItem.name : text
                        // Without these a screen reader ticks the box and nothing is saved.
                        Accessible.onToggleAction: click()
                        Accessible.onPressAction: click()
                        font.pixelSize: LaneUi.Theme.px(12)
                        Layout.fillWidth: true
                        // Cut in the middle, so both ends of a long address stay.
                        contentItem: QQC.Label {
                            text: alwaysBox.text
                            font: alwaysBox.font
                            leftPadding: alwaysBox.indicator.width + alwaysBox.spacing
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideMiddle
                        }
                    }
                    Row {
                        visible: controller.destinationLadder.length > 1 && controller.alwaysBlocked === ""
                        QQC.ToolButton {
                            id: widenButton
                            flat: true
                            enabled: controller.destinationIndex > 0
                            onClicked: controller.destinationIndex = controller.destinationIndex - 1
                            implicitWidth: implicitHeight
                            implicitHeight: LaneUi.Theme.px(24)
                            contentItem: QQC.Label {
                                text: "‹"
                                font.pixelSize: LaneUi.Theme.px(15)
                                opacity: widenButton.enabled ? 1 : 0.35
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            Accessible.role: Accessible.Button
                            Accessible.name: "Widen destination"
                            QQC.ToolTip.visible: hovered
                            QQC.ToolTip.text: "Widen destination (.)"
                        }
                        QQC.ToolButton {
                            id: narrowButton
                            flat: true
                            enabled: controller.destinationIndex < controller.destinationLadder.length - 1
                            onClicked: controller.destinationIndex = controller.destinationIndex + 1
                            implicitWidth: implicitHeight
                            implicitHeight: LaneUi.Theme.px(24)
                            contentItem: QQC.Label {
                                text: "›"
                                font.pixelSize: LaneUi.Theme.px(15)
                                opacity: narrowButton.enabled ? 1 : 0.35
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            Accessible.role: Accessible.Button
                            Accessible.name: "Narrow destination"
                            QQC.ToolTip.visible: hovered
                            QQC.ToolTip.text: "Narrow destination (,)"
                        }
                    }
                }

                // Only once it is on (Alt+F or the "?" list), so the picker
                // stays at one Always line until it is asked for.
                QQC.CheckBox {
                    id: appBox
                    objectName: "appBox"
                    visible: !emptyState.zeroTargets && controller.alwaysForApp && !root.tight
                    checked: controller.alwaysForApp
                    onToggled: {
                        controller.alwaysForApp = checked
                        filterField.forceActiveFocus() // the line goes away
                    }
                    text: "Always for links from " + controller.senderName
                    Accessible.name: list.currentItem ? text + " in " + list.currentItem.name : text
                    Accessible.onToggleAction: click()
                    Accessible.onPressAction: click()
                    font.pixelSize: LaneUi.Theme.px(12)
                    Layout.fillWidth: true
                    contentItem: QQC.Label {
                        text: appBox.text
                        textFormat: Text.PlainText
                        font: appBox.font
                        leftPadding: appBox.indicator.width + appBox.spacing
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideMiddle
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    QQC.AbstractButton {
                        id: copyHint
                        objectName: "copyHint"
                        Layout.preferredWidth: copyRow.implicitWidth + 8
                        Layout.preferredHeight: LaneUi.Theme.px(18)
                        focusPolicy: Qt.TabFocus
                        onClicked: controller.copyCurrent()

                        Accessible.role: Accessible.Button
                        Accessible.name: "Copy link"
                        Accessible.description: "Copy the current link to the clipboard" + (root.copyHintActive ? (root.mac ? ", shortcut Command C" : ", shortcut Control C") : "")

                        background: Rectangle {
                            radius: 4
                            color: "transparent"
                            border.width: copyHint.visualFocus ? 2 : 0
                            border.color: root.palette.highlight
                        }
                        contentItem: Item {
                            RowLayout {
                                id: copyRow
                                anchors.centerIn: parent
                                spacing: 4
                                opacity: copyHint.hovered || copyHint.visualFocus ? 1 : 0.8
                                LaneUi.LaneIcon {
                                    iconName: "edit-copy"
                                    Layout.preferredWidth: LaneUi.Theme.px(12)
                                    Layout.preferredHeight: LaneUi.Theme.px(12)
                                }
                            }
                        }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        QQC.ToolTip.visible: hovered
                        QQC.ToolTip.text: "Copy link (" + root.hintCopy + ")"
                    }
                    QQC.AbstractButton {
                        id: emailHint
                        objectName: "emailHint"
                        Layout.preferredWidth: emailRow.implicitWidth + 8
                        Layout.preferredHeight: LaneUi.Theme.px(18)
                        focusPolicy: Qt.TabFocus
                        onClicked: controller.emailCurrent()

                        Accessible.role: Accessible.Button
                        Accessible.name: "Email link"
                        Accessible.description: root.mac ? "Open the current link in your mail client, shortcut Option E" : "Open the current link in your mail client, shortcut Alt E"

                        background: Rectangle {
                            radius: 4
                            color: "transparent"
                            border.width: emailHint.visualFocus ? 2 : 0
                            border.color: root.palette.highlight
                        }
                        contentItem: Item {
                            RowLayout {
                                id: emailRow
                                anchors.centerIn: parent
                                spacing: 4
                                opacity: emailHint.hovered || emailHint.visualFocus ? 1 : 0.8
                                LaneUi.LaneIcon {
                                    iconName: "mail-sent"
                                    Layout.preferredWidth: LaneUi.Theme.px(12)
                                    Layout.preferredHeight: LaneUi.Theme.px(12)
                                }
                            }
                        }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        QQC.ToolTip.visible: hovered
                        QQC.ToolTip.text: "Email link (" + root.hintAltE + ")"
                    }
                    Item { Layout.fillWidth: true }
                    QQC.AbstractButton {
                        id: keysButton
                        objectName: "keysButton"
                        visible: !emptyState.zeroTargets
                        implicitWidth: keysLabel.implicitWidth + 8
                        implicitHeight: LaneUi.Theme.px(18)
                        focusPolicy: Qt.TabFocus
                        onClicked: root.toggleKeys()

                        Accessible.role: Accessible.Button
                        Accessible.name: root.showKeys ? "Hide actions and shortcuts" : "All actions and shortcuts"
                        Accessible.description: "Shortcut question mark"

                        background: Rectangle {
                            radius: 4
                            color: "transparent"
                            border.width: keysButton.visualFocus ? 2 : 0
                            border.color: root.palette.highlight
                        }
                        contentItem: QQC.Label {
                            id: keysLabel
                            objectName: "keysHintLabel"
                            // "?" is a filter-field key: only name it while it works.
                            text: (root.fieldHintsActive ? "? " : "") + (root.showKeys ? "hide" : "more")
                            font.pixelSize: LaneUi.Theme.px(10)
                            font.family: root.hintFont
                            opacity: 0.8
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                    }
                    QQC.Label {
                        text: root.showKeys ? "esc back" : "esc close"
                        font.pixelSize: LaneUi.Theme.px(10)
                        font.family: root.hintFont
                        opacity: 0.8
                    }
                }
            }
        }
    }
}
