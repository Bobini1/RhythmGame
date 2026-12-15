#include "Lr2BarPositionedItem.h"

#include <QtMath>

namespace qml::lr2 {
Lr2BarPositionedItem::Lr2BarPositionedItem(QQuickItem* parent)
  : QQuickItem(parent)
{
}

Lr2BarPositionMap*
Lr2BarPositionedItem::positionMap() const
{
    return positionMapValue;
}

void
Lr2BarPositionedItem::setPositionMap(Lr2BarPositionMap* map)
{
    if (positionMapValue == map) {
        return;
    }

    if (coordinatesConnection != nullptr) {
        disconnect(coordinatesConnection);
    }
    if (slotOffsetConnection != nullptr) {
        disconnect(slotOffsetConnection);
    }
    if (slotCountConnection != nullptr) {
        disconnect(slotCountConnection);
    }

    positionMapValue = map;
    if (positionMapValue) {
        coordinatesConnection = connect(positionMapValue,
                                        &Lr2BarPositionMap::coordinatesChanged,
                                        this,
                                        &Lr2BarPositionedItem::updatePosition);
        slotOffsetConnection = connect(positionMapValue,
                                       &Lr2BarPositionMap::slotOffsetChanged,
                                       this,
                                       [this]() {
                                           if (useSlotRowValue) {
                                               updatePosition();
                                           }
                                       });
        slotCountConnection = connect(positionMapValue,
                                      &Lr2BarPositionMap::slotCountChanged,
                                      this,
                                      [this]() {
                                          if (useSlotRowValue) {
                                              updatePosition();
                                          }
                                      });
    } else {
        coordinatesConnection = {};
        slotOffsetConnection = {};
        slotCountConnection = {};
    }

    emit positionMapChanged();
    updatePosition();
}

int
Lr2BarPositionedItem::row() const
{
    return rowValue;
}

void
Lr2BarPositionedItem::setRow(int row)
{
    if (rowValue == row) {
        return;
    }
    rowValue = row;
    emit rowChanged();
    updatePosition();
}

bool
Lr2BarPositionedItem::useSlotRow() const
{
    return useSlotRowValue;
}

void
Lr2BarPositionedItem::setUseSlotRow(bool useSlotRow)
{
    if (useSlotRowValue == useSlotRow) {
        return;
    }
    useSlotRowValue = useSlotRow;
    emit useSlotRowChanged();
    updatePosition();
}

int
Lr2BarPositionedItem::slot() const
{
    return slotValue;
}

void
Lr2BarPositionedItem::setSlot(int slot)
{
    if (slotValue == slot) {
        return;
    }
    slotValue = slot;
    emit slotChanged();
    updatePosition();
}

int
Lr2BarPositionedItem::effectiveRow() const
{
    return effectiveRowValue;
}

bool
Lr2BarPositionedItem::rowVisible() const
{
    return rowVisibleValue;
}

qreal
Lr2BarPositionedItem::scaleOverride() const
{
    return scaleOverrideValue;
}

void
Lr2BarPositionedItem::setScaleOverride(qreal scale)
{
    if (sameReal(scaleOverrideValue, scale)) {
        return;
    }
    scaleOverrideValue = scale;
    emit scaleOverrideChanged();
    updatePosition();
}

bool
Lr2BarPositionedItem::usePositionMap() const
{
    return usePositionMapValue;
}

void
Lr2BarPositionedItem::setUsePositionMap(bool useMap)
{
    if (usePositionMapValue == useMap) {
        return;
    }
    usePositionMapValue = useMap;
    emit usePositionMapChanged();
    updatePosition();
}

bool
Lr2BarPositionedItem::hasOverride() const
{
    return hasOverrideValue;
}

void
Lr2BarPositionedItem::setHasOverride(bool hasOverride)
{
    if (hasOverrideValue == hasOverride) {
        return;
    }
    hasOverrideValue = hasOverride;
    emit hasOverrideChanged();
    updatePosition();
}

qreal
Lr2BarPositionedItem::overrideX() const
{
    return overrideXValue;
}

void
Lr2BarPositionedItem::setOverrideX(qreal value)
{
    if (sameReal(overrideXValue, value)) {
        return;
    }
    overrideXValue = value;
    emit overrideXChanged();
    updatePosition();
}

qreal
Lr2BarPositionedItem::overrideY() const
{
    return overrideYValue;
}

void
Lr2BarPositionedItem::setOverrideY(qreal value)
{
    if (sameReal(overrideYValue, value)) {
        return;
    }
    overrideYValue = value;
    emit overrideYChanged();
    updatePosition();
}

qreal
Lr2BarPositionedItem::adjustX() const
{
    return adjustXValue;
}

void
Lr2BarPositionedItem::setAdjustX(qreal value)
{
    if (sameReal(adjustXValue, value)) {
        return;
    }
    adjustXValue = value;
    emit adjustXChanged();
    updatePosition();
}

qreal
Lr2BarPositionedItem::adjustY() const
{
    return adjustYValue;
}

void
Lr2BarPositionedItem::setAdjustY(qreal value)
{
    if (sameReal(adjustYValue, value)) {
        return;
    }
    adjustYValue = value;
    emit adjustYChanged();
    updatePosition();
}

qreal
Lr2BarPositionedItem::fallbackX() const
{
    return fallbackXValue;
}

void
Lr2BarPositionedItem::setFallbackX(qreal value)
{
    if (sameReal(fallbackXValue, value)) {
        return;
    }
    fallbackXValue = value;
    emit fallbackXChanged();
    updatePosition();
}

qreal
Lr2BarPositionedItem::fallbackY() const
{
    return fallbackYValue;
}

void
Lr2BarPositionedItem::setFallbackY(qreal value)
{
    if (sameReal(fallbackYValue, value)) {
        return;
    }
    fallbackYValue = value;
    emit fallbackYChanged();
    updatePosition();
}

bool
Lr2BarPositionedItem::sameReal(qreal lhs, qreal rhs)
{
    return qAbs(lhs - rhs) <= 0.000001;
}

int
Lr2BarPositionedItem::resolvedRow() const
{
    if (const auto* map = positionMapValue.data();
        useSlotRowValue && map != nullptr) {
        return map->rowForSlot(slotValue);
    }
    return rowValue;
}

void
Lr2BarPositionedItem::updatePosition()
{
    const int row = resolvedRow();
    if (effectiveRowValue != row) {
        effectiveRowValue = row;
        emit effectiveRowChanged();
    }

    const auto* positions = positionMapValue.data();
    const bool rowVisible =
      row > 0 && (positions == nullptr ||
                  (row < positions->count() && positions->validAt(row)));
    if (rowVisibleValue != rowVisible) {
        rowVisibleValue = rowVisible;
        emit rowVisibleChanged();
    }

    qreal nextX = fallbackXValue;
    qreal nextY = fallbackYValue;

    if (hasOverrideValue) {
        nextX = overrideXValue;
        nextY = overrideYValue;
    } else if (const auto* map = positionMapValue.data();
               usePositionMapValue && map != nullptr && row >= 0 &&
               row < map->count() && map->validAt(row)) {
        nextX = map->xAt(row);
        nextY = map->yAt(row);
    }

    const qreal scaledX = (nextX - adjustXValue) * scaleOverrideValue;
    const qreal scaledY = (nextY - adjustYValue) * scaleOverrideValue;
    if (!sameReal(x(), scaledX)) {
        setX(scaledX);
    }
    if (!sameReal(y(), scaledY)) {
        setY(scaledY);
    }
}
} // namespace qml::lr2
