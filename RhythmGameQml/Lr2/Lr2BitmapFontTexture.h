#pragma once

#include <QColor>
#include <QImage>
#include <QQuickItem>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace qml::lr2 {
class Lr2BitmapFontTexture : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(
      QString fontPath READ fontPath WRITE setFontPath NOTIFY fontPathChanged)
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
    Q_PROPERTY(QColor textColor READ textColor WRITE setTextColor NOTIFY
                 textColorChanged)
    Q_PROPERTY(int textureFilter READ textureFilter WRITE setTextureFilter
                 NOTIFY textureFilterChanged)
    Q_PROPERTY(
      int alignment READ alignment WRITE setAlignment NOTIFY alignmentChanged)
    Q_PROPERTY(
      bool uppercase READ uppercase WRITE setUppercase NOTIFY uppercaseChanged)
    Q_PROPERTY(bool active READ isActive WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(qreal naturalWidth READ naturalWidth NOTIFY naturalSizeChanged)
    Q_PROPERTY(qreal naturalHeight READ naturalHeight NOTIFY naturalSizeChanged)
    Q_PROPERTY(qreal textureHeight READ textureHeight NOTIFY naturalSizeChanged)

  public:
    explicit Lr2BitmapFontTexture(QQuickItem* parent = nullptr);

    QString fontPath() const;
    void setFontPath(const QString& value);

    QString text() const;
    void setText(const QString& value);

    QColor textColor() const;
    void setTextColor(const QColor& value);

    int textureFilter() const;
    void setTextureFilter(int value);

    int alignment() const;
    void setAlignment(int value);

    bool uppercase() const;
    void setUppercase(bool value);

    bool isActive() const;
    void setActive(bool value);

    qreal naturalWidth() const;
    qreal naturalHeight() const;
    qreal textureHeight() const;

  signals:
    void fontPathChanged();
    void textChanged();
    void textColorChanged();
    void textureFilterChanged();
    void alignmentChanged();
    void uppercaseChanged();
    void activeChanged();
    void naturalSizeChanged();

  protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) override;
    void geometryChange(const QRectF& newGeometry,
                        const QRectF& oldGeometry) override;

  private:
    QRectF renderRect() const;
    bool updateRenderedText();
    void rebuildImage();
    static bool colorNeedsTint(const QColor& color);
    static QImage tintedImage(const QImage& image, const QColor& color);

    QString fontPathValue;
    QString textValue;
    QString renderedTextValue;
    QImage baseImage;
    QColor textColorValue = Qt::white;
    QImage imageValue;
    QSizeF naturalSize;
    int textureFilterValue = 1;
    int alignmentValue = 0;
    bool uppercaseValue = false;
    bool activeValue = true;
    bool textureDirty = true;
};
} // namespace qml::lr2
