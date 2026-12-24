import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import app.lane.ui as LaneUi

LaneUi.ScrollableFormPage {
    id: page
    title: "Browsers & apps"

    property int rowHeight: 48
    property string customCommandError: ""
    property string searchText: ""
    property bool privateExpanded: false
    property bool customsExpanded: true
    // Select mode on Destinations. selectedIds is reassigned, never mutated,
    // so that bindings on it update.
    property bool selecting: false
    property var selectedIds: []
    property string anchorId: ""

    function matchesSearch(name, discoveredName) {
        if (searchText.trim().length === 0) {
            return true
        }
        const q = searchText.trim().toLowerCase()
        return (name || "").toLowerCase().indexOf(q) !== -1
            || (discoveredName || "").toLowerCase().indexOf(q) !== -1
    }

    function matchCount(listModel) {
        var n = 0
        for (var i = 0; i < listModel.count; i++) {
            var e = listModel.get(i)
            if (matchesSearch(e.name, e.discoveredName)) {
                n++
            }
        }
        return n
    }

    function totalMatchCount() {
        return matchCount(browserModel) + matchCount(allModel) + matchCount(privateModel)
    }

    function isSelected(id) { return selectedIds.indexOf(id) !== -1 }

    function rowMatches(i) {
        const e = allModel.get(i)
        return matchesSearch(e.name, e.discoveredName)
    }

    function rowOf(id) {
        for (let i = 0; i < allModel.count; ++i) {
            if (allModel.get(i).targetId === id) return i
        }
        return -1
    }

    function setSelected(ids, on) {
        const others = selectedIds.filter(id => ids.indexOf(id) === -1)
        selectedIds = on ? others.concat(ids) : others
    }

    // With `range`, selects every shown row from the last one clicked to this one.
    function toggleSelected(id, range) {
        const from = rowOf(anchorId)
        const to = rowOf(id)
        if (range && from >= 0) {
            const ids = []
            for (let i = Math.min(from, to); i <= Math.max(from, to); ++i) {
                if (rowMatches(i)) ids.push(allModel.get(i).targetId)
            }
            setSelected(ids, true)
        } else {
            setSelected([id], !isSelected(id))
        }
        anchorId = id
    }

    function shownIds() {
        const ids = []
        for (let i = 0; i < allModel.count; ++i) {
            if (rowMatches(i)) ids.push(allModel.get(i).targetId)
        }
        return ids
    }

    // Selected rows the filter keeps out of sight. They are still acted on.
    function unshownSelected() {
        const shown = shownIds()
        return selectedIds.filter(id => shown.indexOf(id) === -1).length
    }

    // The selection moves as one block. Up and Down step past the nearest
    // shown row outside it, so with a filter on they still move one visible
    // step; rows that were apart end up together.
    function moveSelection(where) {
        const rows = selectedIds.map(rowOf).sort((a, b) => a - b)
        if (rows.length === 0) return
        const first = rows[0]
        const last = rows[rows.length - 1]
        // Indexes are the position of the block's first row once moved.
        let to = where === "bottom" ? allModel.count : 0
        if (where === "up") {
            to = first
            for (let j = first - 1; j >= 0; --j) {
                if (rowMatches(j)) { to = j; break }
            }
        } else if (where === "down") {
            to = last - rows.length + 1
            for (let j = last + 1; j < allModel.count; ++j) {
                if (rowMatches(j)) { to = j - rows.length + 1; break }
            }
        }
        controller.moveTargets(selectedIds, to)
    }

    // A selected row was dragged to `index`: the whole selection goes there.
    function dropSelection(index) {
        let to = 0
        for (let i = 0; i < index; ++i) {
            if (!isSelected(allModel.get(i).targetId)) ++to
        }
        controller.moveTargets(selectedIds, to)
    }

    function startSelecting() {
        selecting = true
        selectAllBox.forceActiveFocus(Qt.TabFocusReason)
    }

    function stopSelecting() {
        selecting = false
        selectedIds = []
        anchorId = ""
        selectButton.forceActiveFocus(Qt.TabFocusReason)
    }

    Shortcut {
        sequence: "Escape"
        enabled: page.selecting && page.visible
        onActivated: page.stopSelecting()
    }

    LaneUi.RenameQueue {
        id: renameQueue
        onRename: (targetId, newName) => controller.renameTarget(targetId, newName)
    }

    LaneUi.ModelSync { id: modelSync }

    ListModel { id: browserModel }
    ListModel { id: allModel }
    ListModel { id: privateModel }

    Component {
        id: targetDelegate
        Item {
            id: wrapper
            width: allList.width
            height: page.matchesSearch(model.name, model.discoveredName) ? page.rowHeight : 0
            visible: height > 0
            QQC.ItemDelegate {
                id: listItem
                width: wrapper.width
                height: wrapper.height
                horizontalPadding: LaneUi.Theme.horizontalPadding
                verticalPadding: 0
                contentItem: RowLayout {
                    spacing: LaneUi.Theme.largeSpacing
                    LaneUi.DragHandle {
                        // Filtered-out rows stay in allModel at their
                        // original index (only their visual height collapses
                        // to 0), so a drag computed against the full model
                        // while a search filter is active can persist an
                        // order different from what was visually dragged.
                        // Disabling the handle while filtered avoids that
                        // ambiguity outright; clearing search restores it.
                        enabled: page.searchText.trim().length === 0
                        listItem: listItem
                        flickable: page.flickable
                        ownerList: allList
                        objectName: "handle-" + model.targetId
                        blockMove: page.selecting && page.isSelected(model.targetId)
                        onDragStarted: allList.dragId = model.targetId
                        onDragFinished: (id, newIndex) => blockMove
                            ? page.dropSelection(newIndex) : controller.moveTarget(id, newIndex)
                        onBlockStep: delta => page.moveSelection(delta < 0 ? "up" : "down")
                    }
                    QQC.CheckBox {
                        objectName: "select-" + model.targetId
                        visible: page.selecting
                        checked: page.isSelected(model.targetId)
                        Accessible.name: "Select " + model.name
                        onToggled: page.toggleSelected(model.targetId, false)
                        Keys.onSpacePressed: event => page.toggleSelected(
                            model.targetId, event.modifiers & Qt.ShiftModifier)
                        Layout.alignment: Qt.AlignVCenter
                    }
                    LaneUi.LaneIcon {
                        iconName: model.iconName
                        Layout.preferredWidth: 22
                        Layout.preferredHeight: 22
                        Layout.alignment: Qt.AlignVCenter
                    }
                    QQC.TextField {
                        id: renameField
                        text: model.name
                        placeholderText: model.discoveredName
                        function showStart() { if (!activeFocus) ensureVisible(0) }
                        onTextChanged: showStart()
                        onWidthChanged: showStart()
                        onActiveFocusChanged: showStart()
                        font.pointSize: 13
                        Layout.fillWidth: true
                        background: Item {}
                        verticalAlignment: TextInput.AlignVCenter
                        readOnly: page.selecting
                        activeFocusOnTab: !page.selecting
                        onEditingFinished: {
                            var id = model.targetId
                            var nm = text.trim()
                            if (nm !== model.name) {
                                renameQueue.push(id, nm)
                            }
                        }
                        Keys.onEscapePressed: {
                            text = model.name
                            focus = false
                        }
                        HoverHandler { id: renameHover }
                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: 1
                            visible: renameHover.hovered && !renameField.activeFocus && !page.selecting
                            color: Qt.rgba(page.palette.windowText.r, page.palette.windowText.g, page.palette.windowText.b, 0.25)
                        }
                    }
                    // Kind badge keeps a flattened list legible: browsers,
                    // containers, web apps and custom apps share one column
                    // now, so the row still says what it is.
                    QQC.Label {
                        text: model.kind
                        font.pointSize: 12
                        opacity: 0.7
                        horizontalAlignment: Text.AlignLeft
                        Layout.preferredWidth: LaneUi.Theme.px(72)
                        Layout.alignment: Qt.AlignVCenter
                    }
                    QQC.Switch {
                        checked: !model.hidden
                        enabled: !page.selecting
                        Accessible.name: "Show " + model.name
                        onToggled: controller.hideTarget(model.targetId, !checked)
                        Layout.alignment: Qt.AlignVCenter
                    }
                    // The slot is kept on every row so the columns line up.
                    // Select mode gives its room to the names.
                    Item {
                        visible: !page.selecting
                        implicitWidth: removeButton.implicitWidth
                        implicitHeight: removeButton.implicitHeight
                        Layout.alignment: Qt.AlignVCenter
                        QQC.Button {
                            id: removeButton
                            visible: model.kind === "app"
                            text: "Remove"
                            flat: true
                            onClicked: controller.removeCustomTarget(model.targetId)
                        }
                    }
                }
            }
            // In select mode a click anywhere right of the handle selects.
            MouseArea {
                anchors.fill: parent
                anchors.leftMargin: listItem.horizontalPadding + 24 + LaneUi.Theme.largeSpacing
                enabled: page.selecting
                onClicked: event => page.toggleSelected(model.targetId, event.modifiers & Qt.ShiftModifier)
            }
        }
    }

    Component {
        id: privateDelegate
        QQC.ItemDelegate {
            width: privateList.width
            height: page.matchesSearch(model.name, model.discoveredName) ? page.rowHeight : 0
            visible: height > 0
            horizontalPadding: LaneUi.Theme.horizontalPadding
            verticalPadding: 0
            contentItem: RowLayout {
                spacing: LaneUi.Theme.largeSpacing
                Item { Layout.preferredWidth: 22 }
                LaneUi.LaneIcon {
                    iconName: model.iconName
                    Layout.preferredWidth: 22
                    Layout.preferredHeight: 22
                    Layout.alignment: Qt.AlignVCenter
                }
                QQC.TextField {
                    id: renameField
                    text: model.name
                    placeholderText: model.discoveredName
                    function showStart() { if (!activeFocus) ensureVisible(0) }
                    onTextChanged: showStart()
                    onWidthChanged: showStart()
                    onActiveFocusChanged: showStart()
                    font.pointSize: 13
                    Layout.fillWidth: true
                    background: Item {}
                    verticalAlignment: TextInput.AlignVCenter
                    onEditingFinished: {
                        var id = model.targetId
                        var nm = text.trim()
                        if (nm !== model.name) {
                            renameQueue.push(id, nm)
                        }
                    }
                    Keys.onEscapePressed: {
                        text = model.name
                        focus = false
                    }
                    HoverHandler { id: renameHover }
                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 1
                        visible: renameHover.hovered && !renameField.activeFocus
                        color: Qt.rgba(page.palette.windowText.r, page.palette.windowText.g, page.palette.windowText.b, 0.25)
                    }
                }
                QQC.Switch {
                    checked: !model.hidden
                    onToggled: controller.hideTarget(model.targetId, !checked)
                    Layout.alignment: Qt.AlignVCenter
                }
            }
        }
    }

    Component {
        id: browserDelegate
        QQC.ItemDelegate {
            width: browserList.width
            height: page.matchesSearch(model.name, "") ? page.rowHeight : 0
            visible: height > 0
            horizontalPadding: LaneUi.Theme.horizontalPadding
            verticalPadding: 0
            contentItem: RowLayout {
                spacing: LaneUi.Theme.largeSpacing
                LaneUi.LaneIcon {
                    iconName: model.iconName
                    Layout.preferredWidth: 22
                    Layout.preferredHeight: 22
                    Layout.alignment: Qt.AlignVCenter
                }
                ColumnLayout {
                    spacing: 0
                    Layout.fillWidth: true
                    QQC.Label {
                        text: model.name
                        font.pointSize: 13
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    QQC.Label {
                        text: model.hidden ? "Off · " + model.detail : model.detail
                        font.pointSize: 11
                        opacity: 0.7
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }
                QQC.Switch {
                    objectName: "browser-" + model.browserId
                    checked: !model.hidden
                    Accessible.name: "Use " + model.name + ", " + model.detail
                    onToggled: controller.hideBrowser(model.browserId, !checked)
                    Layout.alignment: Qt.AlignVCenter
                }
            }
        }
    }

    function syncModels() {
        modelSync.sync(browserModel, controller.targetModel.browsers(), "browserId")
        modelSync.sync(allModel, controller.targetModel.orderableTargets(), "targetId")
        modelSync.sync(privateModel, controller.targetModel.incognitoTargets(), "targetId")
        selectedIds = selectedIds.filter(id => rowOf(id) >= 0)
    }

    Component.onCompleted: syncModels()
    Connections {
        target: controller
        // Qt.callLater defers the resync off the signal call stack: a
        // drag's onDropped triggers moveTarget() → settingsChanged()
        // synchronously, and removing or moving a row inside that
        // callback would destroy the delegate that is still executing
        // it and eat the moveDisplaced settle animation.
        function onSettingsChanged() { Qt.callLater(syncModels) }
    }

    footer: Rectangle {
        visible: page.selecting
        Layout.fillWidth: true
        implicitHeight: actions.implicitHeight + LaneUi.Theme.largeSpacing * 2
        color: page.palette.window
        Rectangle {
            width: parent.width
            height: 1
            color: Qt.rgba(page.palette.windowText.r, page.palette.windowText.g, page.palette.windowText.b, 0.12)
        }
        Flow {
            id: actions
            x: LaneUi.Theme.largeSpacing
            y: LaneUi.Theme.largeSpacing
            width: parent.width - LaneUi.Theme.largeSpacing * 2
            spacing: LaneUi.Theme.smallSpacing
            readonly property bool any: page.selectedIds.length > 0

            QQC.CheckBox {
                id: selectAllBox
                objectName: "selectAll"
                text: "Select all"
                checked: allModel.count > 0 && page.shownIds().length > 0
                    && page.shownIds().every(id => page.isSelected(id))
                onToggled: page.setSelected(page.shownIds(), checked)
            }
            QQC.Label {
                objectName: "selectedCount"
                height: selectAllBox.height
                verticalAlignment: Text.AlignVCenter
                text: page.selectedIds.length + " selected"
                    + (page.unshownSelected() > 0 ? " (" + page.unshownSelected() + " not shown by the filter)" : "")
            }
            QQC.Button {
                objectName: "showSelected"
                text: "Show"
                enabled: actions.any
                onClicked: controller.hideTargets(page.selectedIds, false)
            }
            QQC.Button {
                objectName: "hideSelected"
                text: "Hide"
                enabled: actions.any
                onClicked: controller.hideTargets(page.selectedIds, true)
            }
            QQC.Button {
                objectName: "moveTop"
                text: "To top"
                Accessible.name: "Move to top"
                enabled: actions.any
                onClicked: page.moveSelection("top")
            }
            QQC.Button {
                objectName: "moveUp"
                text: "Up"
                Accessible.name: "Move up"
                enabled: actions.any
                onClicked: page.moveSelection("up")
            }
            QQC.Button {
                objectName: "moveDown"
                text: "Down"
                Accessible.name: "Move down"
                enabled: actions.any
                onClicked: page.moveSelection("down")
            }
            QQC.Button {
                objectName: "moveBottom"
                text: "To bottom"
                Accessible.name: "Move to bottom"
                enabled: actions.any
                onClicked: page.moveSelection("bottom")
            }
            QQC.Button {
                objectName: "doneSelecting"
                text: "Done"
                highlighted: true
                onClicked: page.stopSelecting()
            }
        }
    }

    LaneUi.FormCard {
        LaneUi.AbstractFormDelegate {
            background: Item {}
            contentItem: QQC.TextField {
                id: searchField
                placeholderText: "Filter browsers, containers, apps…"
                text: page.searchText
                onTextChanged: page.searchText = text
                Accessible.role: Accessible.EditableText
                Accessible.name: "Filter browsers and apps"
            }
        }
    }

    QQC.Label {
        visible: page.searchText.trim().length > 0 && page.totalMatchCount() === 0
        text: "No matches"
        font.pointSize: 12
        opacity: 0.8
        Layout.leftMargin: LaneUi.Theme.largeSpacing
        Layout.rightMargin: LaneUi.Theme.largeSpacing
        Layout.bottomMargin: LaneUi.Theme.smallSpacing

        Accessible.role: Accessible.StaticText
        Accessible.name: "No matches"
    }

    LaneUi.FormHeader {
        title: "Default"
    }
    LaneUi.FormCard {
        LaneUi.FormComboBoxDelegate {
            text: "Fallback target"
            description: "Used when Lane does not ask and no rule matches"
            model: controller.targetNames
            currentIndex: controller.fallbackNotice.length > 0
                ? -1 : Math.max(0, controller.targetIds.indexOf(controller.defaultTargetId))
            onActivated: controller.defaultTargetId = controller.targetIds[currentIndex]
        }
        LaneUi.FormTextDelegate {
            visible: controller.fallbackNotice.length > 0
            text: controller.fallbackNotice
        }
    }

    LaneUi.FormHeader {
        visible: browserModel.count > 0
        title: "Browsers"
    }
    QQC.Label {
        visible: browserModel.count > 0
        text: "Turn a browser off to remove all of its profiles, containers and private windows from Lane."
        font.pointSize: 12
        opacity: 0.8
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
        Layout.leftMargin: LaneUi.Theme.largeSpacing
        Layout.rightMargin: LaneUi.Theme.largeSpacing
        Layout.bottomMargin: LaneUi.Theme.smallSpacing
    }
    LaneUi.FormCard {
        visible: page.matchCount(browserModel) > 0
        ListView {
            id: browserList
            model: browserModel
            interactive: false
            spacing: 0
            Layout.fillWidth: true
            implicitHeight: contentHeight
            delegate: browserDelegate
        }
    }

    LaneUi.FormHeader {
        title: "Destinations (" + page.matchCount(allModel) + ")"
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: LaneUi.Theme.largeSpacing
        Layout.rightMargin: LaneUi.Theme.largeSpacing
        Layout.bottomMargin: LaneUi.Theme.smallSpacing
        spacing: LaneUi.Theme.largeSpacing
        QQC.Label {
            text: page.selecting
                ? "Click rows to select them, Shift+click for a range. Drag a selected row to move them all. Escape to finish."
                : "This is the picker's row order. Drag to rearrange any destination past any other; click a name to rename."
            font.pointSize: 12
            opacity: 0.8
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        QQC.Button {
            id: selectButton
            objectName: "selectButton"
            text: "Select"
            Accessible.name: "Select several destinations"
            enabled: !page.selecting && allModel.count > 0
            onClicked: page.startSelecting()
        }
    }
    LaneUi.FormCard {
        visible: page.matchCount(allModel) > 0 || page.searchText.length > 0
        ListView {
            id: allList
            model: allModel
            interactive: false
            spacing: 0
            Layout.fillWidth: true
            implicitHeight: contentHeight
            moveDisplaced: Transition {
                YAnimator { duration: LaneUi.Theme.longDuration; easing.type: Easing.InOutQuad }
            }
            property string dragId: ""
            delegate: targetDelegate
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: LaneUi.Theme.largeSpacing
        Layout.leftMargin: LaneUi.Theme.largeSpacing
        Layout.rightMargin: LaneUi.Theme.largeSpacing
        spacing: LaneUi.Theme.smallSpacing
        QQC.ToolButton {
            contentItem: Item {
                implicitWidth: LaneUi.Theme.iconSizeSmall
                implicitHeight: LaneUi.Theme.iconSizeSmall
                // LaneIcon, not icon.name: only it falls back to the bundled symbols.
                LaneUi.LaneIcon {
                    anchors.fill: parent
                    iconName: page.privateExpanded ? "arrow-down" : "arrow-right"
                }
            }
            flat: true
            onClicked: page.privateExpanded = !page.privateExpanded

            Accessible.role: Accessible.Button
            Accessible.name: page.privateExpanded ? "Collapse private windows section" : "Expand private windows section"
        }
        QQC.Label {
            Layout.fillWidth: true
            text: "Private windows (" + page.matchCount(privateModel) + ")"
            font.pointSize: 15
            font.weight: Font.DemiBold
        }
    }
    LaneUi.FormCard {
        visible: (page.privateExpanded || page.searchText.length > 0) && page.matchCount(privateModel) > 0
        ListView {
            id: privateList
            model: privateModel
            interactive: false
            spacing: 0
            Layout.fillWidth: true
            implicitHeight: contentHeight
            delegate: privateDelegate
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: LaneUi.Theme.largeSpacing
        Layout.leftMargin: LaneUi.Theme.largeSpacing
        Layout.rightMargin: LaneUi.Theme.largeSpacing
        spacing: LaneUi.Theme.smallSpacing
        QQC.ToolButton {
            contentItem: Item {
                implicitWidth: LaneUi.Theme.iconSizeSmall
                implicitHeight: LaneUi.Theme.iconSizeSmall
                LaneUi.LaneIcon {
                    anchors.fill: parent
                    iconName: page.customsExpanded ? "arrow-down" : "arrow-right"
                }
            }
            flat: true
            onClicked: page.customsExpanded = !page.customsExpanded

            Accessible.role: Accessible.Button
            Accessible.name: page.customsExpanded ? "Collapse custom apps section" : "Expand custom apps section"
        }
        QQC.Label {
            Layout.fillWidth: true
            text: "Custom apps"
            font.pointSize: 15
            font.weight: Font.DemiBold
        }
    }
    LaneUi.FormCard {
        visible: page.customsExpanded || page.searchText.length > 0
        LaneUi.FormTextFieldDelegate {
            id: customName
            label: "Name"
            placeholderText: "Work Slack"
        }
        LaneUi.FormTextFieldDelegate {
            id: customCommand
            label: "Command"
            placeholderText: "firefox -P work $url"
            onTextEdited: page.customCommandError = ""
        }
        LaneUi.FormButtonDelegate {
            text: "Add custom app"
            iconName: "list-add"
            onClicked: {
                const error = controller.addCustomTarget(customName.text, customCommand.text)
                if (error.length > 0) {
                    page.customCommandError = error
                    return
                }
                page.customCommandError = ""
                customName.text = ""
                customCommand.text = ""
            }
        }
        LaneUi.FormTextDelegate {
            visible: page.customCommandError.length > 0
            text: page.customCommandError
            description: ""
        }
    }
}
