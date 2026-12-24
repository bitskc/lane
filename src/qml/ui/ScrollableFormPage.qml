import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import QtQuick.Window

// FormCardPage replacement: scrollable single-card column centered at
// a max width. Keeps FormCardPage's two key behaviors: pages taller
// than the window scroll, and a focused delegate scrolls into view.
QQC.Control {
    id: root

    // Kirigami.Page parity: pages declare a title for the sidebar/header.
    property string title
    default property alias pageContent: column.data
    // Items that stay put below the scrolling page.
    property alias footer: footerColumn.data
    property real contentWidth: Theme.cardWidth

    // FormCardPage parity: report contentHeight so hosts can size.
    readonly property real pageContentHeight: column.implicitHeight

    background: null
    readonly property alias flickable: internalFlickable
    contentItem: ColumnLayout {
      spacing: 0

      Flickable {
        id: internalFlickable

        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        contentWidth: width
        contentHeight: column.implicitHeight + Theme.largeSpacing * 2

        QQC.ScrollIndicator.vertical: QQC.ScrollIndicator {}

        function scrollFocusedIntoView() {
            const window = root.Window.window;
            const focused = window ? window.activeFocusItem : null;
            if (!focused) return;
            let ancestor = focused;
            while (ancestor && ancestor !== column) ancestor = ancestor.parent;
            if (ancestor !== column) return;
            const viewTop = internalFlickable.contentY;
            const viewBottom = viewTop + internalFlickable.height;
            const itemTop = focused.mapToItem(internalFlickable.contentItem, 0, 0).y;
            const itemBottom = itemTop + focused.height;
            if (itemTop < viewTop) {
                internalFlickable.contentY = Math.max(0, itemTop - Theme.largeSpacing);
            } else if (itemBottom > viewBottom) {
                internalFlickable.contentY = Math.min(Math.max(0, internalFlickable.contentHeight - internalFlickable.height),
                                                     itemBottom - internalFlickable.height + Theme.largeSpacing);
            }
        }

        // Track focus movement across delegate children via the
        // root window's activeFocusItem replacement.
        Connections {
            target: root.Window.window
            function onActiveFocusItemChanged() {
                Qt.callLater(internalFlickable.scrollFocusedIntoView);
            }
        }

        ColumnLayout {
            id: column

            // One width, centered: capped at contentWidth, never wider
            // than the viewport minus a gutter on each side.
            readonly property real usable: Math.max(0, Math.min(root.contentWidth, internalFlickable.width - Theme.largeSpacing * 2))
            width: usable
            x: (internalFlickable.width - usable) / 2
            y: Theme.largeSpacing
            spacing: Theme.largeSpacing
        }
      }

      ColumnLayout {
        id: footerColumn
        Layout.fillWidth: true
        Layout.fillHeight: false
        spacing: 0
      }
    }
}
