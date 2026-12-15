#include "Lr2TimelineState.h"

#include "Lr2SkinClock.h"
#include "Lr2SkinElementActiveOptionsState.h"

#include <algorithm>
#include <cmath>

namespace qml::lr2 {
namespace rt = qml::lr2::runtime;

Lr2TimelineState::Lr2TimelineState(QObject* parent)
  : QObject(parent)
{
}

Lr2SkinClock*
Lr2TimelineState::skinClock() const
{
    return skinClockValue;
}

void
Lr2TimelineState::setSkinClock(Lr2SkinClock* clock)
{
    if (skinClockValue == clock) {
        return;
    }

    skinClockValue = clock;
    reconnectClock();
    emit skinClockChanged();
}

int
Lr2TimelineState::clockMode() const
{
    return clockModeValue;
}

void
Lr2TimelineState::setClockMode(int mode)
{
    mode = std::clamp(
      mode, static_cast<int>(ManualClock), static_cast<int>(SelectInfoClock));
    if (clockModeValue == mode) {
        return;
    }

    clockModeValue = mode;
    reconnectClock();
    emit clockModeChanged();
}

bool
Lr2TimelineState::isEnabled() const
{
    return enabledValue;
}

void
Lr2TimelineState::setEnabled(bool enabled)
{
    if (enabledValue == enabled) {
        return;
    }

    enabledValue = enabled;
    reconnectClock();
    emit enabledChanged();
    updateState();
}

QVariantList
Lr2TimelineState::dsts() const
{
    return dstsValue;
}

void
Lr2TimelineState::setDsts(const QVariantList& dsts)
{
    if (dstsValue == dsts) {
        return;
    }

    dstsValue = dsts;
    rebuildDsts();
    rebuildAnalysis();
    updateAnimationLimit();
    emit dstsChanged();
    updateState();
}

int
Lr2TimelineState::skinTime() const
{
    return requestedSkinTime;
}

void
Lr2TimelineState::setSkinTime(int time)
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
        updateState();
    }
}

QVariant
Lr2TimelineState::timers() const
{
    return currentTimers;
}

void
Lr2TimelineState::setTimers(const QVariant& timers)
{
    if (currentTimers == timers) {
        return;
    }

    currentTimers = timers;
    emit timersChanged();
    updateState();
}

int
Lr2TimelineState::timerFire() const
{
    return timerFireValue;
}

void
Lr2TimelineState::setTimerFire(int timerFire)
{
    if (timerFireValue == timerFire) {
        return;
    }

    timerFireValue = timerFire;
    emit timerFireChanged();
    updateState();
}

Lr2SkinElementActiveOptionsState*
Lr2TimelineState::activeOptionsState() const
{
    return activeOptionsStateValue;
}

void
Lr2TimelineState::setActiveOptionsState(Lr2SkinElementActiveOptionsState* state)
{
    if (activeOptionsStateValue == state) {
        return;
    }

    activeOptionsStateValue = state;
    reconnectActiveOptionsState();
    emit activeOptionsStateChanged();
    activeOptionsStateDidChange();
}

QVariant
Lr2TimelineState::activeOptions() const
{
    if (const auto* state = activeOptionsStateValue.data()) {
        return state->activeOptions();
    }
    return currentActiveOptions;
}

void
Lr2TimelineState::setActiveOptions(const QVariant& options)
{
    if (currentActiveOptions == options) {
        return;
    }

    currentActiveOptions = options;
    emit activeOptionsChanged();
    if (!activeOptionsStateValue) {
        rebuildActiveOptionSet();
        emit analysisChanged();
        updateState();
    }
}

bool
Lr2TimelineState::sliderTranslationEnabled() const
{
    return sliderTranslationEnabledValue;
}

void
Lr2TimelineState::setSliderTranslationEnabled(bool enabled)
{
    if (sliderTranslationEnabledValue == enabled) {
        return;
    }

    sliderTranslationEnabledValue = enabled;
    emit sliderTranslationChanged();
    updateState();
}

qreal
Lr2TimelineState::sliderPosition() const
{
    return sliderPositionValue;
}

void
Lr2TimelineState::setSliderPosition(qreal position)
{
    if (!std::isfinite(position)) {
        position = 0.0;
    }
    if (std::abs(sliderPositionValue - position) <= 0.0001) {
        return;
    }

    sliderPositionValue = position;
    emit sliderTranslationChanged();
    updateState();
}

int
Lr2TimelineState::sliderRange() const
{
    return sliderRangeValue;
}

void
Lr2TimelineState::setSliderRange(int range)
{
    range = std::max(0, range);
    if (sliderRangeValue == range) {
        return;
    }

    sliderRangeValue = range;
    emit sliderTranslationChanged();
    updateState();
}

int
Lr2TimelineState::sliderDirection() const
{
    return sliderDirectionValue;
}

void
Lr2TimelineState::setSliderDirection(int direction)
{
    if (sliderDirectionValue == direction) {
        return;
    }

    sliderDirectionValue = direction;
    emit sliderTranslationChanged();
    updateState();
}

bool
Lr2TimelineState::dstOffsetsEnabled() const
{
    return dstOffsetsEnabledValue;
}

void
Lr2TimelineState::setDstOffsetsEnabled(bool enabled)
{
    if (dstOffsetsEnabledValue == enabled) {
        return;
    }

    dstOffsetsEnabledValue = enabled;
    emit dstOffsetsChanged();
    updateState();
}

qreal
Lr2TimelineState::dstOffsetLiftY() const
{
    return dstOffsetLiftYValue;
}

void
Lr2TimelineState::setDstOffsetLiftY(qreal value)
{
    if (!std::isfinite(value)) {
        value = 0.0;
    }
    if (std::abs(dstOffsetLiftYValue - value) <= 0.0001) {
        return;
    }

    dstOffsetLiftYValue = value;
    emit dstOffsetsChanged();
    updateState();
}

qreal
Lr2TimelineState::dstOffsetLaneCoverY() const
{
    return dstOffsetLaneCoverYValue;
}

void
Lr2TimelineState::setDstOffsetLaneCoverY(qreal value)
{
    if (!std::isfinite(value)) {
        value = 0.0;
    }
    if (std::abs(dstOffsetLaneCoverYValue - value) <= 0.0001) {
        return;
    }

    dstOffsetLaneCoverYValue = value;
    emit dstOffsetsChanged();
    updateState();
}

qreal
Lr2TimelineState::dstOffsetHiddenY() const
{
    return dstOffsetHiddenYValue;
}

void
Lr2TimelineState::setDstOffsetHiddenY(qreal value)
{
    if (!std::isfinite(value)) {
        value = 0.0;
    }
    if (std::abs(dstOffsetHiddenYValue - value) <= 0.0001) {
        return;
    }

    dstOffsetHiddenYValue = value;
    emit dstOffsetsChanged();
    updateState();
}

qreal
Lr2TimelineState::dstOffsetHiddenA() const
{
    return dstOffsetHiddenAValue;
}

void
Lr2TimelineState::setDstOffsetHiddenA(qreal value)
{
    if (!std::isfinite(value)) {
        value = 0.0;
    }
    if (std::abs(dstOffsetHiddenAValue - value) <= 0.0001) {
        return;
    }

    dstOffsetHiddenAValue = value;
    emit dstOffsetsChanged();
    updateState();
}

Lr2TimelineStateValue
Lr2TimelineState::state() const
{
    return stateValue;
}

bool
Lr2TimelineState::hasState() const
{
    return stateValue.valid;
}

qreal
Lr2TimelineState::stateX() const
{
    return stateValue.x;
}

qreal
Lr2TimelineState::stateY() const
{
    return stateValue.y;
}

qreal
Lr2TimelineState::stateW() const
{
    return stateValue.w;
}

qreal
Lr2TimelineState::stateH() const
{
    return stateValue.h;
}

qreal
Lr2TimelineState::stateA() const
{
    return stateValue.a;
}

qreal
Lr2TimelineState::stateR() const
{
    return stateValue.r;
}

qreal
Lr2TimelineState::stateG() const
{
    return stateValue.g;
}

qreal
Lr2TimelineState::stateB() const
{
    return stateValue.b;
}

qreal
Lr2TimelineState::stateAngle() const
{
    return stateValue.angle;
}

int
Lr2TimelineState::stateCenter() const
{
    return stateValue.center;
}

qreal
Lr2TimelineState::stateSortId() const
{
    return stateValue.sortId;
}

int
Lr2TimelineState::stateBlend() const
{
    return stateValue.blend;
}

int
Lr2TimelineState::stateFilter() const
{
    return stateValue.filter;
}

int
Lr2TimelineState::stateOp1() const
{
    return stateValue.op1;
}

int
Lr2TimelineState::stateOp2() const
{
    return stateValue.op2;
}

int
Lr2TimelineState::stateOp3() const
{
    return stateValue.op3;
}

int
Lr2TimelineState::stateOp4() const
{
    return stateValue.op4;
}

bool
Lr2TimelineState::canUseStaticState() const
{
    return canUseStaticStateValue;
}

Lr2TimelineStateValue
Lr2TimelineState::staticState() const
{
    if (const auto* options = activeOptionsStateValue.data();
        options != nullptr && !options->isActive()) {
        return {};
    }
    if (!canUseStaticStateValue || currentDsts.isEmpty() ||
        !rt::allOpsMatch(currentDsts.front(), activeOptionSetValue)) {
        return {};
    }
    return rt::copyDstAsState(currentDsts.front(), currentDsts.front());
}

bool
Lr2TimelineState::usesActiveOptions() const
{
    return currentUsesActiveOptions;
}

bool
Lr2TimelineState::usesDynamicTimer() const
{
    return usesDynamicTimerValue;
}

bool
Lr2TimelineState::loopsContinuously() const
{
    return loopsContinuouslyValue;
}

int
Lr2TimelineState::scratchRotationSide() const
{
    return scratchRotationSideValue;
}

int
Lr2TimelineState::firstTimer() const
{
    return firstTimerValue;
}

int
Lr2TimelineState::firstSortId() const
{
    return firstSortIdValue;
}

Lr2TimelineStateValue
Lr2TimelineState::stateFor(const QVariantList& dsts,
                           int skinTime,
                           const QVariant& timers,
                           const QVariant& activeOptions) const
{
    const QVector<Dst> parsed = rt::readDsts(dsts);
    if (parsed.isEmpty()) {
        return {};
    }

    Lr2TimelineState cache;
    cache.currentTimers = timers;
    cache.currentActiveOptions = activeOptions;
    cache.rebuildActiveOptionSet();
    return rt::currentState(parsed,
                            skinTime,
                            cache.timerValue(parsed.front().timer),
                            cache.activeOptionSetValue);
}

Lr2TimelineStateValue
Lr2TimelineState::stateFromTimerFire(const QVariantList& dsts,
                                     int skinTime,
                                     int timerFire,
                                     const QVariant& activeOptions) const
{
    const QVector<Dst> parsed = rt::readDsts(dsts);
    if (parsed.isEmpty()) {
        return {};
    }

    Lr2TimelineState cache;
    cache.currentActiveOptions = activeOptions;
    cache.rebuildActiveOptionSet();
    return rt::currentState(
      parsed, skinTime, timerFire, cache.activeOptionSetValue);
}

Lr2TimelineStateValue
Lr2TimelineState::staticStateFor(const QVariantList& dsts) const
{
    const QVector<Dst> parsed = rt::readDsts(dsts);
    const rt::DstAnalysis analysis = rt::analyzeDsts(parsed);
    if (!analysis.canUseStaticState || parsed.isEmpty()) {
        return {};
    }
    return rt::copyDstAsState(parsed.front(), parsed.front());
}

bool
Lr2TimelineState::canUseStaticStateFor(const QVariantList& dsts) const
{
    return rt::analyzeDsts(rt::readDsts(dsts)).canUseStaticState;
}

bool
Lr2TimelineState::usesActiveOptionsFor(const QVariantList& dsts) const
{
    return rt::analyzeDsts(rt::readDsts(dsts)).usesActiveOptions;
}

bool
Lr2TimelineState::usesDynamicTimerFor(const QVariantList& dsts) const
{
    return rt::analyzeDsts(rt::readDsts(dsts)).usesDynamicTimer;
}

bool
Lr2TimelineState::loopsContinuouslyFor(const QVariantList& dsts) const
{
    return rt::analyzeDsts(rt::readDsts(dsts)).loopsContinuously;
}

int
Lr2TimelineState::scratchRotationSideFor(const QVariantList& dsts) const
{
    return rt::analyzeDsts(rt::readDsts(dsts)).scratchRotationSide;
}

int
Lr2TimelineState::firstTimerFor(const QVariantList& dsts) const
{
    return rt::analyzeDsts(rt::readDsts(dsts)).firstTimer;
}

int
Lr2TimelineState::firstSortIdFor(const QVariantList& dsts) const
{
    return rt::analyzeDsts(rt::readDsts(dsts)).firstSortId;
}

int
Lr2TimelineState::timerFireFor(const QVariant& timers, int timerIdx) const
{
    Lr2TimelineState cache;
    cache.currentTimers = timers;
    return static_cast<int>(std::floor(cache.timerValue(timerIdx)));
}

int
Lr2TimelineState::sourceTimerFor(const QVariant& src) const
{
    rt::Source source;
    return rt::readSource(src, source) ? source.timer : 0;
}

bool
Lr2TimelineState::sourceUsesDynamicTimer(const QVariant& src) const
{
    rt::Source source;
    return rt::readSource(src, source) && rt::sourceUsesDynamicTimer(source);
}

bool
Lr2TimelineState::sourceCyclesContinuously(const QVariant& src) const
{
    rt::Source source;
    return rt::readSource(src, source) && rt::sourceCyclesContinuously(source);
}

void
Lr2TimelineState::rebuildDsts()
{
    currentDsts = rt::readDsts(dstsValue);
}

void
Lr2TimelineState::rebuildAnalysis()
{
    const rt::DstAnalysis analysis = rt::analyzeDsts(currentDsts);

    if (canUseStaticStateValue == analysis.canUseStaticState &&
        currentUsesActiveOptions == analysis.usesActiveOptions &&
        usesDynamicTimerValue == analysis.usesDynamicTimer &&
        loopsContinuouslyValue == analysis.loopsContinuously &&
        scratchRotationSideValue == analysis.scratchRotationSide &&
        firstTimerValue == analysis.firstTimer &&
        firstSortIdValue == analysis.firstSortId) {
        return;
    }

    canUseStaticStateValue = analysis.canUseStaticState;
    currentUsesActiveOptions = analysis.usesActiveOptions;
    usesDynamicTimerValue = analysis.usesDynamicTimer;
    loopsContinuouslyValue = analysis.loopsContinuously;
    scratchRotationSideValue = analysis.scratchRotationSide;
    firstTimerValue = analysis.firstTimer;
    firstSortIdValue = analysis.firstSortId;
    emit analysisChanged();
}

void
Lr2TimelineState::rebuildActiveOptionSet()
{
    if (const auto* options = activeOptionsStateValue.data()) {
        activeOptionSetValue = options->activeOptionSet();
        return;
    }

    activeOptionSetValue = rt::activeOptionSet(currentActiveOptions);
}

void
Lr2TimelineState::reconnectActiveOptionsState()
{
    if (activeOptionsStateConnection != nullptr) {
        QObject::disconnect(activeOptionsStateConnection);
        activeOptionsStateConnection = {};
    }

    if (activeOptionsStateValue) {
        activeOptionsStateConnection = QObject::connect(
          activeOptionsStateValue,
          &Lr2SkinElementActiveOptionsState::activeOptionsChanged,
          this,
          &Lr2TimelineState::activeOptionsStateDidChange);
    }
}

void
Lr2TimelineState::activeOptionsStateDidChange()
{
    const bool staticStateMayChange = canUseStaticStateValue;
    rebuildActiveOptionSet();
    emit activeOptionsChanged();
    if (staticStateMayChange) {
        emit analysisChanged();
    }
    updateState();
}

void
Lr2TimelineState::reconnectClock()
{
    if (clockConnection != nullptr) {
        QObject::disconnect(clockConnection);
        clockConnection = {};
    }

    if (!enabledValue || !skinClockValue || clockModeValue == ManualClock) {
        return;
    }

    switch (clockModeValue) {
        case RenderClock:
            clockConnection =
              QObject::connect(skinClockValue,
                               &Lr2SkinClock::renderSkinTimeChanged,
                               this,
                               &Lr2TimelineState::updateSkinTimeFromClock);
            break;
        case SelectSourceClock:
            clockConnection =
              QObject::connect(skinClockValue,
                               &Lr2SkinClock::selectSourceSkinTimeChanged,
                               this,
                               &Lr2TimelineState::updateSkinTimeFromClock);
            break;
        case BarClock:
            clockConnection =
              QObject::connect(skinClockValue,
                               &Lr2SkinClock::barSkinTimeChanged,
                               this,
                               &Lr2TimelineState::updateSkinTimeFromClock);
            break;
        case GlobalClock:
            clockConnection =
              QObject::connect(skinClockValue,
                               &Lr2SkinClock::globalSkinTimeChanged,
                               this,
                               &Lr2TimelineState::updateSkinTimeFromClock);
            break;
        case SelectLiveClock:
            clockConnection =
              QObject::connect(skinClockValue,
                               &Lr2SkinClock::selectLiveSkinTimeChanged,
                               this,
                               &Lr2TimelineState::updateSkinTimeFromClock);
            break;
        case SelectInfoClock:
            clockConnection =
              QObject::connect(skinClockValue,
                               &Lr2SkinClock::selectInfoElapsedChanged,
                               this,
                               &Lr2TimelineState::updateSkinTimeFromClock);
            break;
        default:
            break;
    }

    updateSkinTimeFromClock();
}

void
Lr2TimelineState::updateSkinTimeFromClock()
{
    if (!skinClockValue || clockModeValue == ManualClock) {
        return;
    }

    setSkinTime(clockSkinTime());
}

void
Lr2TimelineState::updateAnimationLimit()
{
    const int nextLimit = rt::animationLimitFor(currentDsts);
    if (animationLimit == nextLimit) {
        effectiveSkinTimeValue = effectiveSkinTime(requestedSkinTime);
        return;
    }

    animationLimit = nextLimit;
    effectiveSkinTimeValue = effectiveSkinTime(requestedSkinTime);
}

void
Lr2TimelineState::updateState()
{
    if (!enabledValue) {
        assignState(State{});
        return;
    }
    if (const auto* options = activeOptionsStateValue.data();
        options != nullptr && !options->isActive()) {
        assignState(State{});
        return;
    }

    State state = rt::currentState(currentDsts,
                                   effectiveSkinTimeValue,
                                   effectiveTimerFire(),
                                   activeOptionSetValue);
    if (sliderTranslationEnabledValue) {
        state = translatedSliderState(state);
    }
    if (dstOffsetsEnabledValue) {
        state = offsetDstState(state);
    }
    assignState(state);
}

int
Lr2TimelineState::clockSkinTime() const
{
    const auto* activeClock = skinClockValue.data();
    if (activeClock == nullptr) {
        return requestedSkinTime;
    }

    switch (clockModeValue) {
        case RenderClock:
            return activeClock->renderSkinTime();
        case SelectSourceClock:
            return activeClock->selectSourceSkinTime();
        case BarClock:
            return activeClock->barSkinTime();
        case GlobalClock:
            return activeClock->globalSkinTime();
        case SelectLiveClock:
            return activeClock->selectLiveSkinTime();
        case SelectInfoClock:
            return activeClock->selectInfoElapsed();
        default:
            return requestedSkinTime;
    }
}

int
Lr2TimelineState::effectiveSkinTime(int requestedTime) const
{
    return animationLimit < 0 ? requestedTime
                              : std::min(requestedTime, animationLimit);
}

qreal
Lr2TimelineState::effectiveTimerFire() const
{
    if (timerFireValue > -2147483648) {
        return timerFireValue;
    }
    if (currentDsts.isEmpty()) {
        return -1.0;
    }
    return timerValue(currentDsts.front().timer);
}

qreal
Lr2TimelineState::timerValue(int timerIdx) const
{
    return rt::timerValue(currentTimers, timerIdx);
}

Lr2TimelineState::State
Lr2TimelineState::translatedSliderState(State state) const
{
    return rt::translatedSliderState(
      state, sliderPositionValue, sliderRangeValue, sliderDirectionValue);
}

Lr2TimelineState::State
Lr2TimelineState::offsetDstState(State state) const
{
    if (!state.valid || currentDsts.isEmpty() ||
        currentDsts.front().offsets.isEmpty()) {
        return state;
    }

    for (int offset : currentDsts.front().offsets) {
        switch (offset) {
            case 3:
            case 50:
                state.y += dstOffsetLiftYValue;
                break;
            case 4:
            case 51:
                state.y += dstOffsetLaneCoverYValue;
                break;
            case 5:
                state.y += dstOffsetHiddenYValue;
                state.a += dstOffsetHiddenAValue;
                break;
            default:
                break;
        }
    }
    return state;
}

void
Lr2TimelineState::assignState(const State& state)
{
    const bool hadState = stateValue.valid;
    if (rt::sameState(stateValue, state)) {
        return;
    }

    stateValue = state;
    emit stateChanged();
    if (hadState != stateValue.valid) {
        emit hasStateChanged();
    }
}
} // namespace qml::lr2
