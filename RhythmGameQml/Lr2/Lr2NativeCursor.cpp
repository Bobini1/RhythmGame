#include "Lr2NativeCursor.h"
#include "themes/AssetWatcher.h"

#include <QCursor>
#include <QDir>
#include <QGuiApplication>
#include <QPixmap>
#include <QQuickWindow>
#include <QUrl>

namespace qml::lr2 {

namespace {

auto
cursorKey(const QString& source, const QRect& sourceRect, const QSize& target)
  -> QString
{
    return QStringLiteral("%1|%2,%3,%4,%5|%6x%7")
      .arg(source)
      .arg(sourceRect.x())
      .arg(sourceRect.y())
      .arg(sourceRect.width())
      .arg(sourceRect.height())
      .arg(target.width())
      .arg(target.height());
}

} // namespace

Lr2NativeCursor::Lr2NativeCursor(QQuickItem* parent)
  : QQuickItem(parent)
{
    setFlag(ItemHasContents, false);
    connect(&themes::AssetWatcher::instance(),
            &themes::AssetWatcher::changed,
            this,
            [this](const QSet<QString>& files) {
                const auto path =
                  QDir::cleanPath(localPathForSource(sourceValue));
                if (!files.contains(path)) {
                    return;
                }
                QImage candidate(path);
                if (!candidate.isNull()) {
                    loadedSource = sourceValue;
                    loadedImage = std::move(candidate);
                    appliedKey.clear();
                    updateCursor();
                }
            });
    connect(
      this, &QQuickItem::windowChanged, this, [this](QQuickWindow* window) {
          clearCursor();
          windowValue = window;
          updateCursor();
      });
}

Lr2NativeCursor::~Lr2NativeCursor()
{
    clearCursor();
}

auto
Lr2NativeCursor::active() const -> bool
{
    return activeValue;
}

void
Lr2NativeCursor::setActive(bool active)
{
    if (activeValue == active) {
        return;
    }
    activeValue = active;
    emit activeChanged();
    updateCursor();
}

auto
Lr2NativeCursor::source() const -> QString
{
    return sourceValue;
}

void
Lr2NativeCursor::setSource(const QString& source)
{
    if (sourceValue == source) {
        return;
    }
    sourceValue = source;
    themes::AssetWatcher::instance().replace(this,
                                             { localPathForSource(source) });
    emit sourceChanged();
    updateCursor();
}

auto
Lr2NativeCursor::sourceRect() const -> QRectF
{
    return sourceRectValue;
}

void
Lr2NativeCursor::setSourceRect(const QRectF& sourceRect)
{
    if (sourceRectValue == sourceRect) {
        return;
    }
    sourceRectValue = sourceRect;
    emit sourceRectChanged();
    updateCursor();
}

auto
Lr2NativeCursor::targetSize() const -> QSizeF
{
    return targetSizeValue;
}

void
Lr2NativeCursor::setTargetSize(const QSizeF& targetSize)
{
    if (targetSizeValue == targetSize) {
        return;
    }
    targetSizeValue = targetSize;
    emit targetSizeChanged();
    updateCursor();
}

void
Lr2NativeCursor::updateCursor()
{
    if (windowValue == nullptr) {
        return;
    }

    if (!activeValue) {
        clearCursor();
        return;
    }

    auto image = cursorImage();
    if (image.isNull() || !targetSizeValue.isValid() ||
        targetSizeValue.isEmpty()) {
        clearCursor();
        return;
    }

    const auto target = QSize{ qMax(1, qRound(targetSizeValue.width())),
                               qMax(1, qRound(targetSizeValue.height())) };
    if (image.size() != target) {
        image =
          image.scaled(target, Qt::IgnoreAspectRatio, Qt::FastTransformation);
    }

    const auto rect = sourceRectValue.toAlignedRect();
    const auto key = cursorKey(sourceValue, rect, target);
    if (appliedKey == key) {
        return;
    }

    const auto pixmap = QPixmap::fromImage(image);
    if (pixmap.isNull()) {
        clearCursor();
        return;
    }

    if (applied) {
        QGuiApplication::changeOverrideCursor(QCursor{ pixmap, 0, 0 });
    } else {
        QGuiApplication::setOverrideCursor(QCursor{ pixmap, 0, 0 });
    }
    applied = true;
    appliedKey = key;
}

void
Lr2NativeCursor::clearCursor()
{
    if (!applied) {
        return;
    }
    QGuiApplication::restoreOverrideCursor();
    applied = false;
    appliedKey.clear();
}

auto
Lr2NativeCursor::cursorImage() -> QImage
{
    if (sourceValue.isEmpty()) {
        loadedSource.clear();
        loadedImage = {};
        return {};
    }

    if (loadedSource != sourceValue) {
        loadedSource = sourceValue;
        loadedImage = QImage{ localPathForSource(sourceValue) };
    }

    if (loadedImage.isNull()) {
        return {};
    }

    auto rect = sourceRectValue.toAlignedRect();
    if (!rect.isValid() || rect.isEmpty()) {
        return loadedImage;
    }

    rect = rect.intersected(loadedImage.rect());
    if (!rect.isValid() || rect.isEmpty()) {
        return {};
    }
    return loadedImage.copy(rect);
}

auto
Lr2NativeCursor::localPathForSource(const QString& source) -> QString
{
    const auto url = QUrl{ source };
    if (url.isLocalFile()) {
        return url.toLocalFile();
    }
    if (url.scheme() == QStringLiteral("qrc")) {
        return QStringLiteral(":") + url.path();
    }
    return source;
}

} // namespace qml::lr2
