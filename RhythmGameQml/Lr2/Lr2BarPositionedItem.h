#pragma once

#include "Lr2BarPositionMap.h"

#include <QPointer>
#include <QQuickItem>
#include <QMetaObject>
#include <QtQml/qqmlregistration.h>

namespace qml::lr2 {
class Lr2BarPositionedItem : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(qml::lr2::Lr2BarPositionMap* positionMap READ positionMap WRITE
                 setPositionMap NOTIFY positionMapChanged)
    Q_PROPERTY(int row READ row WRITE setRow NOTIFY rowChanged)
    Q_PROPERTY(bool useSlotRow READ useSlotRow WRITE setUseSlotRow NOTIFY
                 useSlotRowChanged)
    Q_PROPERTY(int slot READ slot WRITE setSlot NOTIFY slotChanged)
    Q_PROPERTY(int effectiveRow READ effectiveRow NOTIFY effectiveRowChanged)
    Q_PROPERTY(bool rowVisible READ rowVisible NOTIFY rowVisibleChanged)
    Q_PROPERTY(qreal scaleOverride READ scaleOverride WRITE setScaleOverride
                 NOTIFY scaleOverrideChanged)
    Q_PROPERTY(bool usePositionMap READ usePositionMap WRITE setUsePositionMap
                 NOTIFY usePositionMapChanged)
    Q_PROPERTY(bool hasOverride READ hasOverride WRITE setHasOverride NOTIFY
                 hasOverrideChanged)
    Q_PROPERTY(
      qreal overrideX READ overrideX WRITE setOverrideX NOTIFY overrideXChanged)
    Q_PROPERTY(
      qreal overrideY READ overrideY WRITE setOverrideY NOTIFY overrideYChanged)
    Q_PROPERTY(
      qreal adjustX READ adjustX WRITE setAdjustX NOTIFY adjustXChanged)
    Q_PROPERTY(
      qreal adjustY READ adjustY WRITE setAdjustY NOTIFY adjustYChanged)
    Q_PROPERTY(
      qreal fallbackX READ fallbackX WRITE setFallbackX NOTIFY fallbackXChanged)
    Q_PROPERTY(
      qreal fallbackY READ fallbackY WRITE setFallbackY NOTIFY fallbackYChanged)

  public:
    explicit Lr2BarPositionedItem(QQuickItem* parent = nullptr);

    Lr2BarPositionMap* positionMap() const;
    void setPositionMap(Lr2BarPositionMap* map);

    int row() const;
    void setRow(int row);

    bool useSlotRow() const;
    void setUseSlotRow(bool useSlotRow);

    int slot() const;
    void setSlot(int slot);

    int effectiveRow() const;
    bool rowVisible() const;

    qreal scaleOverride() const;
    void setScaleOverride(qreal scale);

    bool usePositionMap() const;
    void setUsePositionMap(bool useMap);

    bool hasOverride() const;
    void setHasOverride(bool hasOverride);

    qreal overrideX() const;
    void setOverrideX(qreal value);

    qreal overrideY() const;
    void setOverrideY(qreal value);

    qreal adjustX() const;
    void setAdjustX(qreal value);

    qreal adjustY() const;
    void setAdjustY(qreal value);

    qreal fallbackX() const;
    void setFallbackX(qreal value);

    qreal fallbackY() const;
    void setFallbackY(qreal value);

  signals:
    void positionMapChanged();
    void rowChanged();
    void useSlotRowChanged();
    void slotChanged();
    void effectiveRowChanged();
    void rowVisibleChanged();
    void scaleOverrideChanged();
    void usePositionMapChanged();
    void hasOverrideChanged();
    void overrideXChanged();
    void overrideYChanged();
    void adjustXChanged();
    void adjustYChanged();
    void fallbackXChanged();
    void fallbackYChanged();

  private:
    static bool sameReal(qreal lhs, qreal rhs);
    void updatePosition();
    int resolvedRow() const;

    QPointer<Lr2BarPositionMap> positionMapValue;
    QMetaObject::Connection coordinatesConnection;
    QMetaObject::Connection slotOffsetConnection;
    QMetaObject::Connection slotCountConnection;
    int rowValue = -1;
    bool useSlotRowValue = false;
    int slotValue = -1;
    int effectiveRowValue = -1;
    bool rowVisibleValue = false;
    qreal scaleOverrideValue = 1.0;
    bool usePositionMapValue = true;
    bool hasOverrideValue = false;
    qreal overrideXValue = 0.0;
    qreal overrideYValue = 0.0;
    qreal adjustXValue = 0.0;
    qreal adjustYValue = 0.0;
    qreal fallbackXValue = 0.0;
    qreal fallbackYValue = 0.0;
};
} // namespace qml::lr2
