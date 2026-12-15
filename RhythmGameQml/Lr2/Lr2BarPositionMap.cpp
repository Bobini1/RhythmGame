#include "Lr2BarPositionMap.h"

#include "Lr2SelectVisualState.h"
#include <QtGlobal>

#include <limits>

namespace qml::lr2 {
namespace {
int
boundedIntSize(qsizetype size)
{
    return size > std::numeric_limits<int>::max()
             ? std::numeric_limits<int>::max()
             : static_cast<int>(size);
}
} // namespace

Lr2BarPositionMap::Lr2BarPositionMap(QObject* parent)
  : QObject(parent)
{
}

Lr2BarBaseStateResolver*
Lr2BarPositionMap::baseStateResolver() const
{
    return baseStateResolverValue;
}

void
Lr2BarPositionMap::setBaseStateResolver(Lr2BarBaseStateResolver* resolver)
{
    if (baseStateResolverValue == resolver) {
        return;
    }

    if (baseStateResolverConnection != nullptr) {
        disconnect(baseStateResolverConnection);
    }

    baseStateResolverValue = resolver;
    if (baseStateResolverValue) {
        baseStateResolverConnection =
          connect(baseStateResolverValue,
                  &Lr2BarBaseStateResolver::baseStatesChanged,
                  this,
                  [this]() {
                      rebuildBaseCoordinatesFromResolver();
                      rebuildDrawCoordinates();
                      notifyCoordinatesChanged();
                  });
        rebuildBaseCoordinatesFromResolver();
    } else {
        baseStateResolverConnection = {};
        baseXs.clear();
        baseYs.clear();
        validRows.clear();
    }
    rebuildDrawCoordinates();

    emit baseStateResolverChanged();
    notifyCoordinatesChanged();
}

qreal
Lr2BarPositionMap::scrollOffset() const
{
    return scrollOffsetValue;
}

void
Lr2BarPositionMap::setScrollOffset(qreal offset)
{
    if (qAbs(scrollOffsetValue - offset) <= 0.000001) {
        return;
    }
    scrollOffsetValue = offset;
    rebuildDrawCoordinates();
    notifyCoordinatesChanged();
}

int
Lr2BarPositionMap::slotOffset() const
{
    return slotOffsetValue;
}

void
Lr2BarPositionMap::setSlotOffset(int offset)
{
    if (slotOffsetValue == offset) {
        return;
    }
    slotOffsetValue = offset;
    emit slotOffsetChanged();
}

Lr2SelectBarModel*
Lr2BarPositionMap::slotOffsetModel() const
{
    return slotOffsetModelValue;
}

void
Lr2BarPositionMap::setSlotOffsetModel(Lr2SelectBarModel* model)
{
    if (slotOffsetModelValue == model) {
        return;
    }

    if (slotOffsetModelConnection != nullptr) {
        disconnect(slotOffsetModelConnection);
        slotOffsetModelConnection = {};
    }

    slotOffsetModelValue = model;
    if (slotOffsetModelValue) {
        slotOffsetModelConnection =
          connect(slotOffsetModelValue,
                  &Lr2SelectBarModel::slotOffsetChanged,
                  this,
                  &Lr2BarPositionMap::syncSlotOffsetFromModel);
    }

    if (slotOffsetModelValue) {
        syncSlotOffsetFromModel();
    } else {
        setSlotOffset(0);
    }
    emit slotOffsetModelChanged();
}

int
Lr2BarPositionMap::slotCount() const
{
    return slotCountValue;
}

void
Lr2BarPositionMap::setSlotCount(int count)
{
    count = qMax(0, count);
    if (slotCountValue == count) {
        return;
    }
    slotCountValue = count;
    emit slotCountChanged();
}

Lr2SelectVisualState*
Lr2BarPositionMap::visualState() const
{
    return visualStateValue;
}

void
Lr2BarPositionMap::setVisualState(Lr2SelectVisualState* state)
{
    if (visualStateValue == state) {
        return;
    }

    if (visualStateValue) {
        disconnect(visualStateOffsetConnection);
    }

    visualStateValue = state;
    if (visualStateValue) {
        visualStateOffsetConnection =
          connect(visualStateValue,
                  &Lr2SelectVisualState::offsetChanged,
                  this,
                  [this]() {
                      setScrollOffset(
                        visualStateValue ? visualStateValue->offset() : 0.0);
                  });
        setScrollOffset(visualStateValue->offset());
    } else {
        visualStateOffsetConnection = {};
        setScrollOffset(0.0);
    }
}

int
Lr2BarPositionMap::count() const
{
    return boundedIntSize(drawXs.size());
}

qreal
Lr2BarPositionMap::xAt(int row) const
{
    if (row < 0 || row >= drawXs.size()) {
        return 0.0;
    }
    return drawXs[row];
}

qreal
Lr2BarPositionMap::yAt(int row) const
{
    if (row < 0 || row >= drawYs.size()) {
        return 0.0;
    }
    return drawYs[row];
}

bool
Lr2BarPositionMap::validAt(int row) const
{
    return row >= 0 && row < validRows.size() && validRows[row];
}

int
Lr2BarPositionMap::slotForRow(int row) const
{
    const int count =
      slotCountValue > 0 ? slotCountValue : boundedIntSize(drawXs.size());
    if (count <= 0 || row < 0 || row >= count) {
        return -1;
    }
    return (row + slotOffsetValue) % count;
}

int
Lr2BarPositionMap::rowForSlot(int slot) const
{
    const int count =
      slotCountValue > 0 ? slotCountValue : boundedIntSize(drawXs.size());
    if (count <= 0 || slot < 0) {
        return -1;
    }
    return ((slot - slotOffsetValue) % count + count) % count;
}

void
Lr2BarPositionMap::rebuildDrawCoordinates()
{
    const auto size = baseXs.size();
    drawXs.resize(size);
    drawYs.resize(size);

    const bool interpolate = scrollOffsetValue > 0.001;
    const qreal inv = 1.0 - scrollOffsetValue;

    for (qsizetype row = 0; row < size; ++row) {
        if (!validRows[row]) {
            drawXs[row] = 0.0;
            drawYs[row] = 0.0;
            continue;
        }

        if (interpolate && row > 0 && validRows[row - 1]) {
            drawXs[row] =
              baseXs[row] * inv + baseXs[row - 1] * scrollOffsetValue;
            drawYs[row] =
              baseYs[row] * inv + baseYs[row - 1] * scrollOffsetValue;
        } else {
            drawXs[row] = baseXs[row];
            drawYs[row] = baseYs[row];
        }
    }
}

void
Lr2BarPositionMap::notifyCoordinatesChanged()
{
    emit coordinatesChanged();
}

void
Lr2BarPositionMap::syncSlotOffsetFromModel()
{
    if (!slotOffsetModelValue) {
        return;
    }
    setSlotOffset(slotOffsetModelValue->slotOffset());
}

void
Lr2BarPositionMap::rebuildBaseCoordinatesFromResolver()
{
    const int size =
      baseStateResolverValue ? baseStateResolverValue->stateCount() : 0;
    baseXs.resize(size);
    baseYs.resize(size);
    validRows.resize(size);

    for (int row = 0; row < size; ++row) {
        validRows[row] = baseStateResolverValue->stateValidAt(row);
        baseXs[row] = baseStateResolverValue->stateXAt(row);
        baseYs[row] = baseStateResolverValue->stateYAt(row);
    }
}
} // namespace qml::lr2
