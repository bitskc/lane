#include "ThemeIconProvider.h"

#include "core/discovery.h"

#include <QFile>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QIcon>
#include <QPainter>
#include <QPixmap>

namespace Lane
{

static QPixmap bundledSymbol(const QString &name, int px, const QColor &color)
{
    const QString path = QStringLiteral(":/icons/symbols/%1.svg").arg(name);
    if (!QFile::exists(path)) {
        return {};
    }
    QPixmap pixmap = QIcon(path).pixmap(px, px);
    if (color.isValid() && !pixmap.isNull()) {
        QPainter painter(&pixmap);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(pixmap.rect(), color);
    }
    return pixmap;
}

ThemeIconProvider::ThemeIconProvider()
    : QQuickImageProvider(QQuickImageProvider::Pixmap)
{
}

QPixmap ThemeIconProvider::requestPixmap(const QString &id, QSize *size, const QSize &requestedSize)
{
    // LaneIcon supplies physical-pixel sourceSize, including display DPR.
    const int px = requestedSize.width() > 0 ? requestedSize.width() : 22;
    const QString name = id.section(QLatin1Char('?'), 0, 0);
    const QColor color(QLatin1Char('#') + id.section(QLatin1Char('?'), 1));
    QIcon icon;
    if (name.startsWith(QLatin1String("bundle:"))) {
        // macOS .app icons: QFileIconProvider on the bundle path, keyed
        // by bundle id so a rename does not break the QML source URL.
        const QString path = macBundlePathForId(name.mid(QStringLiteral("bundle:").size()));
        if (!path.isEmpty()) {
            icon = QFileIconProvider().icon(QFileInfo(path));
        }
    } else if (name.startsWith(QLatin1String("exe:"))) {
        icon = QFileIconProvider().icon(QFileInfo(name.mid(4))); // Windows program
    } else if (!name.isEmpty()) {
        icon = QIcon::fromTheme(name);
    }
    QPixmap pixmap = icon.pixmap(px, px);
    if (pixmap.isNull()) {
        pixmap = bundledSymbol(name, px, color);
    }
    if (pixmap.isNull()) {
        // Lane's own logo sits beside the symbols and keeps its colours.
        pixmap = QIcon(QStringLiteral(":/icons/%1.svg").arg(name)).pixmap(px, px);
    }
    if (pixmap.isNull()) {
        pixmap = QIcon::fromTheme(QStringLiteral("application-x-executable")).pixmap(px, px);
    }
    if (pixmap.isNull()) {
        pixmap = bundledSymbol(QStringLiteral("application-x-executable"), px, color);
    }
    if (size) {
        *size = pixmap.size();
    }
    return pixmap;
}

} // namespace Lane
