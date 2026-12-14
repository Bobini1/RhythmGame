#pragma once

#include <QColor>
#include <QPointer>
#include <QQuickItem>
#include <QRectF>
#include <QtQml/qqmlregistration.h>

namespace qml::lr2 {
class Lr2AnimationFrameState;
class Lr2TimelineFrameState;

class Lr2BlendSprite : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(
      QQuickItem* source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(QRectF sourceRect READ sourceRect WRITE setSourceRect NOTIFY
                 sourceRectChanged)
    Q_PROPERTY(QColor tint READ tint WRITE setTint NOTIFY tintChanged)
    Q_PROPERTY(QColor transColor READ transColor WRITE setTransColor NOTIFY
                 transColorChanged)
    Q_PROPERTY(bool colorKeyEnabled READ colorKeyEnabled WRITE
                 setColorKeyEnabled NOTIFY colorKeyEnabledChanged)
    Q_PROPERTY(bool smooth READ textureSmooth WRITE setTextureSmooth NOTIFY
                 smoothChanged)
    Q_PROPERTY(
      int blendMode READ blendMode WRITE setBlendMode NOTIFY blendModeChanged)
    Q_PROPERTY(
      bool supportedBlendMode READ supportedBlendMode NOTIFY blendModeChanged)
    Q_PROPERTY(QObject* animationFrameState READ animationFrameState WRITE
                 setAnimationFrameState NOTIFY animationFrameStateChanged)
    Q_PROPERTY(QObject* timelineFrameState READ timelineFrameState WRITE
                 setTimelineFrameState NOTIFY timelineFrameStateChanged)

  public:
    explicit Lr2BlendSprite(QQuickItem* parent = nullptr);

    [[nodiscard]] QQuickItem* source() const;
    void setSource(QQuickItem* source);

    [[nodiscard]] QRectF sourceRect() const;
    void setSourceRect(const QRectF& sourceRect);

    [[nodiscard]] QColor tint() const;
    void setTint(const QColor& tint);

    [[nodiscard]] QColor transColor() const;
    void setTransColor(const QColor& transColor);

    [[nodiscard]] bool colorKeyEnabled() const;
    void setColorKeyEnabled(bool enabled);

    [[nodiscard]] bool textureSmooth() const;
    void setTextureSmooth(bool smooth);

    [[nodiscard]] int blendMode() const;
    void setBlendMode(int blendMode);

    [[nodiscard]] bool supportedBlendMode() const;
    [[nodiscard]] static bool supportsBlendMode(int blendMode);

    [[nodiscard]] QObject* animationFrameState() const;
    void setAnimationFrameState(QObject* state);

    [[nodiscard]] QObject* timelineFrameState() const;
    void setTimelineFrameState(QObject* state);

  signals:
    void sourceChanged();
    void sourceRectChanged();
    void tintChanged();
    void transColorChanged();
    void colorKeyEnabledChanged();
    void smoothChanged();
    void blendModeChanged();
    void animationFrameStateChanged();
    void timelineFrameStateChanged();

  protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) override;

  private:
    void updateSourceRectFromAnimationState();
    void updateTintFromTimelineState();

    QPointer<QQuickItem> sourceValue;
    QPointer<Lr2AnimationFrameState> animationFrameStateValue;
    QPointer<Lr2TimelineFrameState> timelineFrameStateValue;
    QMetaObject::Connection animationFrameConnection;
    QMetaObject::Connection timelineFrameConnection;
    QRectF sourceRectValue;
    QColor tintValue = Qt::white;
    QColor transColorValue = Qt::black;
    bool colorKeyEnabledValue = false;
    bool smoothValue = true;
    int blendModeValue = 1;
    bool sourceChangedValue = false;
};
} // namespace qml::lr2
