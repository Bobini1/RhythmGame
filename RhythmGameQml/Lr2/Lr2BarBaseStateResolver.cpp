#include "Lr2BarBaseStateResolver.h"

#include <QVariantMap>
#include <algorithm>
#include <cmath>
#include <utility>

namespace qml::lr2 {
namespace rt = qml::lr2::runtime;

namespace {
bool
sameStateNumber(qreal lhs, qreal rhs)
{
    return std::abs(lhs - rhs) <= 0.001;
}

QVariant
normalizedVariant(const QVariant& value);

QVariantList
normalizedList(const QVariantList& values)
{
    QVariantList result;
    result.reserve(values.size());
    for (const QVariant& value : values) {
        result.append(normalizedVariant(value));
    }
    return result;
}

QVariantMap
normalizedMap(const QVariantMap& values)
{
    QVariantMap result;
    for (auto it = values.constBegin(); it != values.constEnd(); ++it) {
        result.insert(it.key(), normalizedVariant(it.value()));
    }
    return result;
}

QVariant
normalizedVariant(const QVariant& value)
{
    if (value.canConvert<QVariantList>()) {
        return normalizedList(value.toList());
    }
    if (value.canConvert<QVariantMap>()) {
        return normalizedMap(value.toMap());
    }
    return value;
}
} // namespace

Lr2BarBaseStateResolver::Lr2BarBaseStateResolver(QObject* parent)
  : QObject(parent)
{
}

QVariantList
Lr2BarBaseStateResolver::barRows() const
{
    return currentBarRows;
}

void
Lr2BarBaseStateResolver::setBarRows(const QVariantList& rows)
{
    const QVariantList nextRows = normalizedList(rows);
    if (currentBarRows == nextRows) {
        return;
    }

    currentBarRows = nextRows;
    rebuildRows();
    updateAnimationLimit();
    emit barRowsChanged();
    rebuildBaseStates();
}

int
Lr2BarBaseStateResolver::selectedRow() const
{
    return selectedRowValue;
}

void
Lr2BarBaseStateResolver::setSelectedRow(int row)
{
    if (selectedRowValue == row) {
        return;
    }

    selectedRowValue = row;
    emit selectedRowChanged();
    rebuildBaseStates();
}

int
Lr2BarBaseStateResolver::skinTime() const
{
    return requestedSkinTime;
}

void
Lr2BarBaseStateResolver::setSkinTime(int time)
{
    time = std::max(0, time);
    const int nextEffective = effectiveSkinTime(time);
    const bool requestedChanged = requestedSkinTime != time;
    const bool effectiveChanged = effectiveSkinTimeValue != nextEffective;

    if (!requestedChanged && !effectiveChanged) {
        return;
    }

    requestedSkinTime = time;
    effectiveSkinTimeValue = nextEffective;

    if (requestedChanged) {
        emit skinTimeChanged();
    }
    if (effectiveChanged) {
        rebuildBaseStates();
    }
}

QVariant
Lr2BarBaseStateResolver::timers() const
{
    return currentTimers;
}

void
Lr2BarBaseStateResolver::setTimers(const QVariant& timers)
{
    const QVariant nextTimers = normalizedVariant(timers);
    if (currentTimers == nextTimers) {
        return;
    }

    currentTimers = nextTimers;
    emit timersChanged();
    rebuildBaseStates();
}

QVariant
Lr2BarBaseStateResolver::activeOptions() const
{
    return currentActiveOptions;
}

void
Lr2BarBaseStateResolver::setActiveOptions(const QVariant& options)
{
    const QVariant nextOptions = normalizedVariant(options);
    if (currentActiveOptions == nextOptions) {
        return;
    }

    currentActiveOptions = nextOptions;
    rebuildActiveOptionSet();
    emit activeOptionsChanged();
    rebuildBaseStates();
}

QVariantList
Lr2BarBaseStateResolver::baseStates() const
{
    QVariantList result;
    result.reserve(currentBaseStates.size());
    for (const State& state : currentBaseStates) {
        result.append(QVariant::fromValue(state));
    }
    return result;
}

QVariantList
Lr2BarBaseStateResolver::positionlessBaseStates() const
{
    QVariantList result;
    result.reserve(currentBaseStates.size());
    for (const State& state : currentBaseStates) {
        if (!state.valid) {
            result.append(QVariant::fromValue(State{}));
            continue;
        }

        State positionless = state;
        positionless.x = 0.0;
        positionless.y = 0.0;
        result.append(QVariant::fromValue(positionless));
    }
    return result;
}

QVariantList
Lr2BarBaseStateResolver::interpolationNeededByRow() const
{
    QVariantList result;
    result.reserve(currentBaseStates.size());
    for (int row = 0; row < currentBaseStates.size(); ++row) {
        result.append(stateNeedsInterpolationAt(row));
    }
    return result;
}

int
Lr2BarBaseStateResolver::animationLimit() const
{
    return animationLimitValue;
}

bool
Lr2BarBaseStateResolver::fastScrollActive() const
{
    return fastScrollActiveValue;
}

qreal
Lr2BarBaseStateResolver::fastScrollDx() const
{
    return fastScrollDxValue;
}

qreal
Lr2BarBaseStateResolver::fastScrollDy() const
{
    return fastScrollDyValue;
}

int
Lr2BarBaseStateResolver::stateCount() const
{
    return static_cast<int>(currentBaseStates.size());
}

Lr2TimelineStateValue
Lr2BarBaseStateResolver::stateAt(int row) const
{
    return stateValueAt(row);
}

Lr2TimelineStateValue
Lr2BarBaseStateResolver::stateValueAt(int row) const
{
    return row >= 0 && row < currentBaseStates.size()
             ? currentBaseStates.at(row)
             : Lr2TimelineStateValue{};
}

bool
Lr2BarBaseStateResolver::stateNeedsInterpolationAt(int row) const
{
    if (row <= 0 || row >= currentBaseStates.size()) {
        return false;
    }

    const State& fromState = currentBaseStates.at(row);
    const State& toState = currentBaseStates.at(row - 1);
    if (!fromState.valid || !toState.valid) {
        return false;
    }

    return !sameStateNumber(fromState.w, toState.w) ||
           !sameStateNumber(fromState.h, toState.h) ||
           !sameStateNumber(fromState.a, toState.a) ||
           !sameStateNumber(fromState.r, toState.r) ||
           !sameStateNumber(fromState.g, toState.g) ||
           !sameStateNumber(fromState.b, toState.b) ||
           !sameStateNumber(fromState.angle, toState.angle) ||
           !sameStateNumber(fromState.center, toState.center) ||
           fromState.blend != toState.blend ||
           fromState.filter != toState.filter || fromState.op4 != toState.op4;
}

Lr2TimelineStateValue
Lr2BarBaseStateResolver::positionlessStateAt(int row) const
{
    if (row < 0 || row >= currentBaseStates.size()) {
        return {};
    }

    State state = currentBaseStates.at(row);
    if (!state.valid) {
        return {};
    }

    state.x = 0.0;
    state.y = 0.0;
    return state;
}

bool
Lr2BarBaseStateResolver::stateValidAt(int row) const
{
    return row >= 0 && row < currentBaseStates.size() &&
           currentBaseStates.at(row).valid;
}

qreal
Lr2BarBaseStateResolver::stateXAt(int row) const
{
    return row >= 0 && row < currentBaseStates.size()
             ? currentBaseStates.at(row).x
             : 0.0;
}

qreal
Lr2BarBaseStateResolver::stateYAt(int row) const
{
    return row >= 0 && row < currentBaseStates.size()
             ? currentBaseStates.at(row).y
             : 0.0;
}

void
Lr2BarBaseStateResolver::rebuildRows()
{
    currentRows.clear();
    currentRows.reserve(currentBarRows.size());

    for (const QVariant& rowValue : currentBarRows) {
        Row row;
        row.offDsts =
          rt::readDsts(rowField(rowValue, QStringLiteral("offDsts")));
        row.onDsts = rt::readDsts(rowField(rowValue, QStringLiteral("onDsts")));
        currentRows.append(row);
    }
}

void
Lr2BarBaseStateResolver::rebuildActiveOptionSet()
{
    activeOptionSetValue = rt::activeOptionSet(currentActiveOptions);
}

void
Lr2BarBaseStateResolver::rebuildBaseStates()
{
    QVector<State> next;
    next.reserve(currentRows.size());

    for (qsizetype rowIndex = 0; rowIndex < currentRows.size(); ++rowIndex) {
        const Row& row = currentRows[rowIndex];
        const bool useOn =
          rowIndex == selectedRowValue && !row.onDsts.isEmpty();
        const QVector<Dst>& primary = useOn ? row.onDsts : row.offDsts;
        const QVector<Dst>& dsts = primary.isEmpty() ? row.onDsts : primary;
        next.append(rt::currentState(
          dsts, effectiveSkinTimeValue, timerFire(0), activeOptionSetValue));
    }

    const bool statesChanged = !statesEqual(currentBaseStates, next);
    const bool wasFastScrollActive = fastScrollActiveValue;
    const qreal oldFastScrollDx = fastScrollDxValue;
    const qreal oldFastScrollDy = fastScrollDyValue;
    if (statesChanged) {
        currentBaseStates = std::move(next);
    }
    rebuildFastScrollStep();
    if (!statesChanged && wasFastScrollActive == fastScrollActiveValue &&
        std::abs(oldFastScrollDx - fastScrollDxValue) <= 0.000001 &&
        std::abs(oldFastScrollDy - fastScrollDyValue) <= 0.000001) {
        return;
    }

    emit baseStatesChanged();
}

void
Lr2BarBaseStateResolver::rebuildFastScrollStep()
{
    fastScrollActiveValue = false;
    fastScrollDxValue = 0.0;
    fastScrollDyValue = 0.0;

    if (currentBaseStates.size() < 2) {
        return;
    }

    bool haveStep = false;
    qreal dx = 0.0;
    qreal dy = 0.0;
    for (int row = 1; row < currentBaseStates.size(); ++row) {
        const State& previous = currentBaseStates.at(row - 1);
        const State& current = currentBaseStates.at(row);
        if (!previous.valid || !current.valid) {
            continue;
        }

        const qreal nextDx = current.x - previous.x;
        const qreal nextDy = current.y - previous.y;
        if (!haveStep) {
            dx = nextDx;
            dy = nextDy;
            haveStep = true;
        } else if (std::abs(dx - nextDx) > 0.001 ||
                   std::abs(dy - nextDy) > 0.001) {
            return;
        }

        if (!sameStateNumber(previous.w, current.w) ||
            !sameStateNumber(previous.h, current.h) ||
            !sameStateNumber(previous.a, current.a) ||
            !sameStateNumber(previous.r, current.r) ||
            !sameStateNumber(previous.g, current.g) ||
            !sameStateNumber(previous.b, current.b) ||
            !sameStateNumber(previous.angle, current.angle) ||
            !sameStateNumber(previous.center, current.center) ||
            previous.blend != current.blend ||
            previous.filter != current.filter || previous.op4 != current.op4) {
            return;
        }
    }

    fastScrollActiveValue =
      haveStep && (std::abs(dx) > 0.001 || std::abs(dy) > 0.001);
    fastScrollDxValue = fastScrollActiveValue ? dx : 0.0;
    fastScrollDyValue = fastScrollActiveValue ? dy : 0.0;
}

void
Lr2BarBaseStateResolver::updateAnimationLimit()
{
    int nextLimit = 0;
    bool live = false;

    for (const Row& row : currentRows) {
        const int offEnd = rt::animationLimitFor(row.offDsts);
        const int onEnd = rt::animationLimitFor(row.onDsts);
        if (offEnd < 0 || onEnd < 0) {
            live = true;
            break;
        }
        nextLimit = std::max({ nextLimit, offEnd, onEnd });
    }

    if (live) {
        nextLimit = -1;
    }

    if (animationLimitValue == nextLimit) {
        effectiveSkinTimeValue = effectiveSkinTime(requestedSkinTime);
        return;
    }

    animationLimitValue = nextLimit;
    effectiveSkinTimeValue = effectiveSkinTime(requestedSkinTime);
    emit animationLimitChanged();
}

int
Lr2BarBaseStateResolver::effectiveSkinTime(int requestedTime) const
{
    return animationLimitValue < 0
             ? requestedTime
             : std::min(requestedTime, animationLimitValue);
}

qreal
Lr2BarBaseStateResolver::timerFire(int timerIdx) const
{
    return rt::timerValue(currentTimers, timerIdx);
}

QVariant
Lr2BarBaseStateResolver::rowField(const QVariant& row, const QString& name)
{
    if (row.canConvert<QVariantMap>()) {
        return row.toMap().value(name);
    }
    return {};
}

bool
Lr2BarBaseStateResolver::statesEqual(const QVector<State>& lhs,
                                     const QVector<State>& rhs)
{
    if (lhs.size() != rhs.size()) {
        return false;
    }
    for (qsizetype i = 0; i < lhs.size(); ++i) {
        if (!rt::sameState(lhs.at(i), rhs.at(i))) {
            return false;
        }
    }
    return true;
}
} // namespace qml::lr2
