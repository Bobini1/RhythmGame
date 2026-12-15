#include "Lr2BarInterpolatedState.h"

#include <QtMath>

namespace qml::lr2 {
Lr2BarInterpolatedState::Lr2BarInterpolatedState(QObject* parent)
  : QObject(parent)
  , stateValue(hiddenState())
{
}

Lr2BarBaseStateResolver*
Lr2BarInterpolatedState::baseStateResolver() const
{
    return baseStateResolverValue;
}

void
Lr2BarInterpolatedState::setBaseStateResolver(Lr2BarBaseStateResolver* resolver)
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
                  &Lr2BarInterpolatedState::updateState);
    } else {
        baseStateResolverConnection = {};
    }

    emit baseStateResolverChanged();
    updateState();
}

Lr2BarPositionMap*
Lr2BarInterpolatedState::positionMap() const
{
    return positionMapValue;
}

void
Lr2BarInterpolatedState::setPositionMap(Lr2BarPositionMap* map)
{
    if (positionMapValue == map) {
        return;
    }

    if (coordinatesConnection != nullptr) {
        disconnect(coordinatesConnection);
    }

    positionMapValue = map;
    if (positionMapValue) {
        coordinatesConnection = connect(positionMapValue,
                                        &Lr2BarPositionMap::coordinatesChanged,
                                        this,
                                        &Lr2BarInterpolatedState::updateState);
    } else {
        coordinatesConnection = {};
    }

    emit positionMapChanged();
    updateState();
}

int
Lr2BarInterpolatedState::row() const
{
    return rowValue;
}

void
Lr2BarInterpolatedState::setRow(int row)
{
    if (rowValue == row) {
        return;
    }
    rowValue = row;
    emit rowChanged();
    updateState();
}

bool
Lr2BarInterpolatedState::isEnabled() const
{
    return enabledValue;
}

void
Lr2BarInterpolatedState::setEnabled(bool enabled)
{
    if (enabledValue == enabled) {
        return;
    }
    enabledValue = enabled;
    emit enabledChanged();
    updateState();
}

bool
Lr2BarInterpolatedState::isValid() const
{
    return stateValue.valid;
}

qreal
Lr2BarInterpolatedState::x() const
{
    return stateValue.x;
}

qreal
Lr2BarInterpolatedState::y() const
{
    return stateValue.y;
}

qreal
Lr2BarInterpolatedState::w() const
{
    return stateValue.w;
}

qreal
Lr2BarInterpolatedState::h() const
{
    return stateValue.h;
}

qreal
Lr2BarInterpolatedState::a() const
{
    return stateValue.a;
}

qreal
Lr2BarInterpolatedState::r() const
{
    return stateValue.r;
}

qreal
Lr2BarInterpolatedState::g() const
{
    return stateValue.g;
}

qreal
Lr2BarInterpolatedState::b() const
{
    return stateValue.b;
}

qreal
Lr2BarInterpolatedState::angle() const
{
    return stateValue.angle;
}

qreal
Lr2BarInterpolatedState::center() const
{
    return stateValue.center;
}

qreal
Lr2BarInterpolatedState::sortId() const
{
    return stateValue.sortId;
}

qreal
Lr2BarInterpolatedState::blend() const
{
    return stateValue.blend;
}

qreal
Lr2BarInterpolatedState::filter() const
{
    return stateValue.filter;
}

qreal
Lr2BarInterpolatedState::op1() const
{
    return stateValue.op1;
}

qreal
Lr2BarInterpolatedState::op2() const
{
    return stateValue.op2;
}

qreal
Lr2BarInterpolatedState::op3() const
{
    return stateValue.op3;
}

qreal
Lr2BarInterpolatedState::op4() const
{
    return stateValue.op4;
}

bool
Lr2BarInterpolatedState::sameReal(qreal lhs, qreal rhs)
{
    return qAbs(lhs - rhs) <= 0.000001;
}

Lr2BarInterpolatedState::State
Lr2BarInterpolatedState::hiddenState()
{
    State state;
    state.a = 0.0;
    return state;
}

Lr2BarInterpolatedState::State
Lr2BarInterpolatedState::visibleState(const State& state)
{
    return state.valid ? state : hiddenState();
}

Lr2BarInterpolatedState::State
Lr2BarInterpolatedState::interpolate(const State& from,
                                     const State& to,
                                     qreal progress)
{
    const qreal inv = 1.0 - progress;
    auto mix = [inv, progress](qreal a, qreal b) {
        return a * inv + b * progress;
    };

    State result;
    result.valid = from.valid;
    result.x = mix(from.x, to.x);
    result.y = mix(from.y, to.y);
    result.w = mix(from.w, to.w);
    result.h = mix(from.h, to.h);
    result.a = mix(from.a, to.a);
    result.r = mix(from.r, to.r);
    result.g = mix(from.g, to.g);
    result.b = mix(from.b, to.b);
    result.angle = mix(from.angle, to.angle);
    result.center = from.center;
    result.sortId = mix(from.sortId, to.sortId);
    result.blend = from.blend;
    result.filter = from.filter;
    return result;
}

void
Lr2BarInterpolatedState::updateState()
{
    State next = hiddenState();
    const auto* resolver = baseStateResolverValue.data();
    const auto* positions = positionMapValue.data();
    const int stateCount = resolver != nullptr ? resolver->stateCount() : 0;
    if (enabledValue && rowValue >= 0 && rowValue < stateCount) {
        const State from = visibleState(resolver->stateValueAt(rowValue));
        next = from;

        const qreal progress =
          positions != nullptr ? positions->scrollOffset() : 0.0;
        const State previous =
          progress > 0.001 && rowValue > 0
            ? visibleState(resolver->stateValueAt(rowValue - 1))
            : hiddenState();
        if (progress > 0.001 && rowValue > 0 && previous.valid) {
            next = interpolate(from, previous, progress);
        }
    }

    if (assignState(next)) {
        emit stateChanged();
    }
}

bool
Lr2BarInterpolatedState::assignState(const State& state)
{
    const bool changed =
      stateValue.valid != state.valid || !sameReal(stateValue.x, state.x) ||
      !sameReal(stateValue.y, state.y) || !sameReal(stateValue.w, state.w) ||
      !sameReal(stateValue.h, state.h) || !sameReal(stateValue.a, state.a) ||
      !sameReal(stateValue.r, state.r) || !sameReal(stateValue.g, state.g) ||
      !sameReal(stateValue.b, state.b) ||
      !sameReal(stateValue.angle, state.angle) ||
      !sameReal(stateValue.center, state.center) ||
      !sameReal(stateValue.sortId, state.sortId) ||
      !sameReal(stateValue.blend, state.blend) ||
      !sameReal(stateValue.filter, state.filter) ||
      !sameReal(stateValue.op1, state.op1) ||
      !sameReal(stateValue.op2, state.op2) ||
      !sameReal(stateValue.op3, state.op3) ||
      !sameReal(stateValue.op4, state.op4);
    if (changed) {
        stateValue = state;
    }
    return changed;
}
} // namespace qml::lr2
