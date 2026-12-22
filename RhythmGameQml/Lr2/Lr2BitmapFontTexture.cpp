#include "Lr2BitmapFontTexture.h"

#include "providers/Lr2FontImageProvider.h"
#include "themes/lr2/Lr2FontCache.h"

#include <QQuickWindow>
#include <QPointF>
#include <QSGSimpleTextureNode>
#include <QSGTexture>

#include <algorithm>
#include <cmath>

namespace qml::lr2 {
namespace {

QSize
sceneTextureSizeForItemSize(const QQuickItem& item, const QSizeF& itemSize)
{
    qreal dpr = 1.0;
    if (const auto* window = item.window()) {
        dpr = std::max<qreal>(1.0, window->devicePixelRatio());
    }

    const QPointF origin = item.mapToScene(QPointF(0.0, 0.0));
    const QPointF xUnit = item.mapToScene(QPointF(1.0, 0.0));
    const QPointF yUnit = item.mapToScene(QPointF(0.0, 1.0));
    qreal scaleX =
      std::hypot(xUnit.x() - origin.x(), xUnit.y() - origin.y()) * dpr;
    qreal scaleY =
      std::hypot(yUnit.x() - origin.x(), yUnit.y() - origin.y()) * dpr;
    if (!std::isfinite(scaleX) || scaleX <= 0.0) {
        scaleX = 1.0;
    }
    if (!std::isfinite(scaleY) || scaleY <= 0.0) {
        scaleY = 1.0;
    }

    return QSize(
      std::max(1, static_cast<int>(std::lround(itemSize.width() * scaleX))),
      std::max(1, static_cast<int>(std::lround(itemSize.height() * scaleY))));
}

} // namespace

Lr2BitmapFontTexture::Lr2BitmapFontTexture(QQuickItem* parent)
  : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    connect(&themes::lr2::Lr2FontCache::instance(),
            &themes::lr2::Lr2FontCache::fontChanged,
            this,
            [this](const QString& path) {
                if (fontPathValue == path) {
                    rebuildImage();
                }
            });
}

QString
Lr2BitmapFontTexture::fontPath() const
{
    return fontPathValue;
}

void
Lr2BitmapFontTexture::setFontPath(const QString& value)
{
    if (fontPathValue == value) {
        return;
    }

    fontPathValue = value;
    emit fontPathChanged();
    rebuildImage();
}

QString
Lr2BitmapFontTexture::text() const
{
    return textValue;
}

void
Lr2BitmapFontTexture::setText(const QString& value)
{
    if (textValue == value) {
        return;
    }

    textValue = value;
    emit textChanged();
    if (updateRenderedText()) {
        rebuildImage();
    }
}

QColor
Lr2BitmapFontTexture::textColor() const
{
    return textColorValue;
}

void
Lr2BitmapFontTexture::setTextColor(const QColor& value)
{
    if (textColorValue == value) {
        return;
    }

    textColorValue = value;
    emit textColorChanged();
    imageValue = colorNeedsTint(textColorValue)
                   ? tintedImage(baseImage, textColorValue)
                   : baseImage;
    textureDirty = true;
    update();
}

int
Lr2BitmapFontTexture::textureFilter() const
{
    return textureFilterValue;
}

void
Lr2BitmapFontTexture::setTextureFilter(int value)
{
    if (textureFilterValue == value) {
        return;
    }

    textureFilterValue = value;
    emit textureFilterChanged();
    textureDirty = true;
    update();
}

int
Lr2BitmapFontTexture::alignment() const
{
    return alignmentValue;
}

void
Lr2BitmapFontTexture::setAlignment(int value)
{
    if (alignmentValue == value) {
        return;
    }

    alignmentValue = value;
    emit alignmentChanged();
    update();
}

bool
Lr2BitmapFontTexture::uppercase() const
{
    return uppercaseValue;
}

void
Lr2BitmapFontTexture::setUppercase(bool value)
{
    if (uppercaseValue == value) {
        return;
    }

    uppercaseValue = value;
    emit uppercaseChanged();
    if (updateRenderedText()) {
        rebuildImage();
    }
}

bool
Lr2BitmapFontTexture::isActive() const
{
    return activeValue;
}

void
Lr2BitmapFontTexture::setActive(bool value)
{
    if (activeValue == value) {
        return;
    }

    activeValue = value;
    emit activeChanged();
    if (updateRenderedText()) {
        rebuildImage();
    }
}

qreal
Lr2BitmapFontTexture::naturalWidth() const
{
    return naturalSize.width();
}

qreal
Lr2BitmapFontTexture::naturalHeight() const
{
    return naturalSize.height();
}

qreal
Lr2BitmapFontTexture::textureHeight() const
{
    return baseImage.height();
}

QSGNode*
Lr2BitmapFontTexture::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*)
{
    const QRectF targetRect = renderRect();
    if ((window() == nullptr) || imageValue.isNull() || targetRect.isEmpty()) {
        delete oldNode;
        textureDirty = false;
        return nullptr;
    }

    auto* node = static_cast<QSGSimpleTextureNode*>(oldNode);
    const auto filtering =
      textureFilterValue == 0 ? QSGTexture::Nearest : QSGTexture::Linear;
    if ((node == nullptr) || textureDirty) {
        delete node;
        node = new QSGSimpleTextureNode;
        const QSize targetSize =
          sceneTextureSizeForItemSize(*this, targetRect.size());
        QImage textureImage =
          qml::providers::Lr2FontImageProvider::scaledTextImage(
            fontPathValue,
            renderedTextValue,
            targetSize,
            filtering == QSGTexture::Linear);
        if (textureImage.isNull()) {
            textureImage = imageValue.scaled(targetSize,
                                             Qt::IgnoreAspectRatio,
                                             filtering == QSGTexture::Linear
                                               ? Qt::SmoothTransformation
                                               : Qt::FastTransformation);
        } else if (colorNeedsTint(textColorValue)) {
            textureImage = tintedImage(textureImage, textColorValue);
        }
        auto* texture = window()->createTextureFromImage(textureImage);
        if (texture != nullptr) {
            texture->setHorizontalWrapMode(QSGTexture::ClampToEdge);
            texture->setVerticalWrapMode(QSGTexture::ClampToEdge);
        }
        node->setTexture(texture);
        node->setOwnsTexture(true);
        textureDirty = false;
    }

    if (auto* texture = node->texture()) {
        texture->setFiltering(filtering);
    }
    node->setFiltering(filtering);
    node->setRect(targetRect);
    return node;
}

void
Lr2BitmapFontTexture::geometryChange(const QRectF& newGeometry,
                                     const QRectF& oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        textureDirty = true;
        update();
    }
}

QRectF
Lr2BitmapFontTexture::renderRect() const
{
    if (fontPathValue.isEmpty() || renderedTextValue.isEmpty() ||
        width() <= 0.0 || height() <= 0.0 || naturalSize.width() <= 0.0 ||
        naturalSize.height() <= 0.0 || baseImage.height() <= 0) {
        return {};
    }

    const qreal scaleY = height() / naturalSize.height();
    const qreal fitScaleX =
      naturalSize.width() > width() ? width() / naturalSize.width() : 1.0;
    const qreal drawnWidth = naturalSize.width() * scaleY * fitScaleX;
    const qreal drawnHeight = baseImage.height() * scaleY;
    qreal x = 0.0;
    if (alignmentValue == 1) {
        x = (width() - drawnWidth) / 2.0;
    } else if (alignmentValue == 2) {
        x = width() - drawnWidth;
    }
    return QRectF(x, 0.0, drawnWidth, drawnHeight);
}

bool
Lr2BitmapFontTexture::updateRenderedText()
{
    const QString nextText =
      !activeValue ? QString()
                   : (uppercaseValue ? textValue.toUpper() : textValue);
    if (renderedTextValue == nextText) {
        return false;
    }

    renderedTextValue = nextText;
    return true;
}

void
Lr2BitmapFontTexture::rebuildImage()
{
    const QSizeF oldNaturalSize = naturalSize;
    const int oldTextureHeight = baseImage.height();

    if (fontPathValue.isEmpty() || renderedTextValue.isEmpty()) {
        baseImage = {};
        imageValue = {};
        naturalSize = {};
    } else {
        const auto rendered =
          qml::providers::Lr2FontImageProvider::renderedText(fontPathValue,
                                                             renderedTextValue);
        baseImage = rendered.image;
        naturalSize = rendered.naturalSize;
        imageValue = colorNeedsTint(textColorValue)
                       ? tintedImage(baseImage, textColorValue)
                       : baseImage;
    }

    textureDirty = true;

    if (naturalSize != oldNaturalSize ||
        baseImage.height() != oldTextureHeight) {
        emit naturalSizeChanged();
    }

    update();
}

bool
Lr2BitmapFontTexture::colorNeedsTint(const QColor& color)
{
    return std::abs(static_cast<double>(color.redF()) - 1.0) > 0.001 ||
           std::abs(static_cast<double>(color.greenF()) - 1.0) > 0.001 ||
           std::abs(static_cast<double>(color.blueF()) - 1.0) > 0.001;
}

QImage
Lr2BitmapFontTexture::tintedImage(const QImage& image, const QColor& color)
{
    if (image.isNull()) {
        return {};
    }

    QImage tinted = image.convertToFormat(QImage::Format_ARGB32);
    const double redScale =
      std::clamp(static_cast<double>(color.redF()), 0.0, 1.0);
    const double greenScale =
      std::clamp(static_cast<double>(color.greenF()), 0.0, 1.0);
    const double blueScale =
      std::clamp(static_cast<double>(color.blueF()), 0.0, 1.0);

    for (int y = 0; y < tinted.height(); ++y) {
        auto* line = reinterpret_cast<QRgb*>(tinted.scanLine(y));
        for (int x = 0; x < tinted.width(); ++x) {
            const QRgb pixel = line[x];
            const int alpha = qAlpha(pixel);
            if (alpha == 0) {
                continue;
            }

            line[x] = qRgba(
              std::clamp(
                static_cast<int>(std::lround(qRed(pixel) * redScale)), 0, 255),
              std::clamp(
                static_cast<int>(std::lround(qGreen(pixel) * greenScale)),
                0,
                255),
              std::clamp(
                static_cast<int>(std::lround(qBlue(pixel) * blueScale)),
                0,
                255),
              alpha);
        }
    }

    return tinted;
}
} // namespace qml::lr2
