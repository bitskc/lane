pragma Singleton
import QtQuick

// Metrics and semantic colors for the app.lane.ui module. No window or
// palette access here: a singleton cannot see either, so call sites use
// their attached `palette` for theme colors and only come here for
// spacing/size constants and the semantic text colors QPalette lacks.
QtObject {
    id: root

    // Font-relative spacing metric (gridUnit-style), matches
    // Plasma's default 8px form grid.
    readonly property int gridUnit: 8
    readonly property int smallSpacing: Math.round(gridUnit / 4)
    readonly property int largeSpacing: gridUnit
    readonly property int verticalPadding: 10
    readonly property int horizontalPadding: 14

    // Old FormCard capped at 30 Kirigami grid units (18px each) = 540px.
    // gridUnit here is the 8px form grid, so state the pixel width.
    readonly property real cardWidth: px(540)
    readonly property real cornerRadius: 6

    // QPalette has no semantic text roles. Each color has a variant for
    // light and for dark backgrounds, at 4.5:1 or better (tst_controls).
    function isDark(background: color): bool {
        return 0.2126 * background.r + 0.7152 * background.g + 0.0722 * background.b < 0.5
    }
    function negativeText(background: color): color { return isDark(background) ? "#ff7a73" : "#b3160f" }
    function neutralText(background: color): color { return isDark(background) ? "#f0b541" : "#7d5200" }

    // Sizes in the picker and hold bar are designed for the platform's
    // standard font size and grow with a larger one. Never smaller.
    readonly property real textScale: Math.max(1, Qt.application.font.pointSize
        / (Qt.platform.os === "osx" ? 13 : Qt.platform.os === "windows" ? 9 : 10))
    function px(size: real): int { return Math.round(size * textScale) }

    // Settings type scale, relative to the system font so it follows the
    // user's size: row titles, descriptions, section headings.
    readonly property real titleSize: Qt.application.font.pointSize * 1.1
    readonly property real smallSize: Qt.application.font.pointSize
    readonly property real headingSize: Qt.application.font.pointSize * 1.2

    readonly property int shortDuration: 150
    readonly property int longDuration: 250

    // Icon sizes matching the Kirigami.Units sizes we used.
    readonly property int iconSizeSmallMedium: 22
    readonly property int iconSizeSmall: 16
    readonly property int iconSizeMedium: 32
}
