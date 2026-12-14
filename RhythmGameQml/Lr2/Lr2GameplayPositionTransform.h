#pragma once

#include <QMetaObject>
#include <QPointer>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

class QQuickWindow;

namespace qml::lr2 {
class Lr2GameplayFrameState;

class Lr2GameplayPositionTransform : public QQuickTransform
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(qml::lr2::Lr2GameplayFrameState* frameState READ frameState WRITE
                 setFrameState NOTIFY frameStateChanged)
    Q_PROPERTY(QObject* player READ player WRITE setPlayer NOTIFY playerChanged)
    Q_PROPERTY(QQuickItem* targetItem READ targetItem WRITE setTargetItem NOTIFY
                 targetItemChanged)
    Q_PROPERTY(int side READ side WRITE setSide NOTIFY sideChanged)
    Q_PROPERTY(qreal multiplier READ multiplier WRITE setMultiplier NOTIFY
                 multiplierChanged)

  public:
    explicit Lr2GameplayPositionTransform(QObject* parent = nullptr);

    Lr2GameplayFrameState* frameState() const;
    void setFrameState(Lr2GameplayFrameState* state);

    QObject* player() const;
    void setPlayer(QObject* player);

    QQuickItem* targetItem() const;
    void setTargetItem(QQuickItem* item);

    int side() const;
    void setSide(int side);

    qreal multiplier() const;
    void setMultiplier(qreal multiplier);

    void applyTo(QMatrix4x4* matrix) const override;

  signals:
    void frameStateChanged();
    void playerChanged();
    void targetItemChanged();
    void sideChanged();
    void multiplierChanged();

  private:
    void reconnectPositionSignal();
    void reconnectRenderFrameSignal(QQuickWindow* window);
    void updateForRenderFrame();

    QPointer<Lr2GameplayFrameState> frameStateValue;
    QPointer<QObject> playerValue;
    QPointer<QQuickItem> targetItemValue;
    QMetaObject::Connection positionConnection;
    QMetaObject::Connection targetWindowConnection;
    QMetaObject::Connection targetDestroyedConnection;
    QMetaObject::Connection renderFrameConnection;
    int sideValue = 1;
    qreal multiplierValue = 0.0;
};
} // namespace qml::lr2
