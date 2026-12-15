#include "Lr2TimelineFrameState.h"

#include "Lr2GameplayFrameState.h"
#include "Lr2SkinRuntimeTypes.h"

#include <algorithm>
#include <cmath>

namespace qml::lr2 {
namespace rt = qml::lr2::runtime;

namespace {
}

Lr2TimelineFrameState::Lr2TimelineFrameState(QObject* parent)
  : QObject(parent)
  , timeline(this)
{
    connect(&timeline,
            &Lr2TimelineState::stateChanged,
            this,
            &Lr2TimelineFrameState::updateFrame);
    connect(&timeline, &Lr2TimelineState::analysisChanged, this, [this] {
        updateTimelineConfiguration();
        updateTimelineTimers();
        updateFrame();
    });
    updateTimelineConfiguration();
    updateFrame();
}

QVariantList
Lr2TimelineFrameState::dsts() const
{
    return currentDsts;
}

void
Lr2TimelineFrameState::setDsts(const QVariantList& dsts)
{
    if (currentDsts == dsts) {
        return;
    }
    currentDsts = dsts;
    timeline.setDsts(currentDsts);
    emit dstsChanged();
    updateTimelineConfiguration();
    updateTimelineTimers();
    updateFrame();
}

int
Lr2TimelineFrameState::skinTime() const
{
    return skinTimeValue;
}

void
Lr2TimelineFrameState::setSkinTime(int skinTime)
{
    skinTime = std::max(0, skinTime);
    if (skinTimeValue == skinTime) {
        return;
    }
    skinTimeValue = skinTime;
    timeline.setSkinTime(skinTimeValue);
    emit skinTimeChanged();
}

Lr2SkinClock*
Lr2TimelineFrameState::skinClock() const
{
    return skinClockValue;
}

void
Lr2TimelineFrameState::setSkinClock(Lr2SkinClock* skinClock)
{
    if (skinClockValue == skinClock) {
        return;
    }
    skinClockValue = skinClock;
    timeline.setSkinClock(skinClockValue);
    emit skinClockChanged();
}

int
Lr2TimelineFrameState::skinClockMode() const
{
    return skinClockModeValue;
}

void
Lr2TimelineFrameState::setSkinClockMode(int skinClockMode)
{
    if (skinClockModeValue == skinClockMode) {
        return;
    }
    skinClockModeValue = skinClockMode;
    timeline.setClockMode(skinClockModeValue);
    emit skinClockModeChanged();
}

Lr2SkinElementActiveOptionsState*
Lr2TimelineFrameState::activeOptionsState() const
{
    return activeOptionsStateValue;
}

void
Lr2TimelineFrameState::setActiveOptionsState(
  Lr2SkinElementActiveOptionsState* activeOptionsState)
{
    if (activeOptionsStateValue == activeOptionsState) {
        return;
    }
    activeOptionsStateValue = activeOptionsState;
    timeline.setActiveOptionsState(activeOptionsStateValue);
    emit activeOptionsStateChanged();
    updateTimelineConfiguration();
    updateFrame();
}

QVariant
Lr2TimelineFrameState::activeOptions() const
{
    return currentActiveOptions;
}

void
Lr2TimelineFrameState::setActiveOptions(const QVariant& activeOptions)
{
    if (currentActiveOptions == activeOptions) {
        return;
    }
    currentActiveOptions = activeOptions;
    timeline.setActiveOptions(currentActiveOptions);
    emit activeOptionsChanged();
    updateTimelineConfiguration();
    updateFrame();
}

QVariant
Lr2TimelineFrameState::timers() const
{
    return currentTimers;
}

void
Lr2TimelineFrameState::setTimers(const QVariant& timers)
{
    if (currentTimers == timers) {
        return;
    }
    currentTimers = timers;
    emit timersChanged();
    updateTimelineTimers();
}

int
Lr2TimelineFrameState::timerFire() const
{
    return timerFireValue;
}

void
Lr2TimelineFrameState::setTimerFire(int timerFire)
{
    if (timerFireValue == timerFire) {
        return;
    }
    timerFireValue = timerFire;
    updateEffectiveTimerFire();
    emit timerFireChanged();
}

Lr2GameplayFrameState*
Lr2TimelineFrameState::gameplayFrameState() const
{
    return gameplayFrameStateValue;
}

void
Lr2TimelineFrameState::setGameplayFrameState(Lr2GameplayFrameState* state)
{
    if (gameplayFrameStateValue == state) {
        return;
    }
    gameplayFrameStateValue = state;
    reconnectGameplayFrameState();
    emit gameplayFrameStateChanged();
    updateEffectiveTimerFire();
}

bool
Lr2TimelineFrameState::useGameplayRhythmTimer() const
{
    return useGameplayRhythmTimerValue;
}

void
Lr2TimelineFrameState::setUseGameplayRhythmTimer(bool enabled)
{
    if (useGameplayRhythmTimerValue == enabled) {
        return;
    }
    useGameplayRhythmTimerValue = enabled;
    reconnectGameplayFrameState();
    emit useGameplayRhythmTimerChanged();
    updateEffectiveTimerFire();
}

QVariant
Lr2TimelineFrameState::stateOverride() const
{
    return stateOverrideEnabledValue
             ? QVariant::fromValue(currentStateOverrideValue)
             : QVariant{};
}

void
Lr2TimelineFrameState::setStateOverride(const QVariant& stateOverride)
{
    Lr2TimelineStateValue nextValue;
    const bool nextEnabled = rt::readState(stateOverride, nextValue);
    const bool enabledChanged = directStateOverrideEnabled != nextEnabled;
    const bool valueChanged =
      !sameStateValue(directStateOverrideValue, nextValue);
    if (!enabledChanged && !valueChanged) {
        return;
    }

    directStateOverrideEnabled = nextEnabled;
    directStateOverrideValue =
      nextEnabled ? nextValue : Lr2TimelineStateValue{};
    refreshEffectiveStateOverride();
}

Lr2TimelineState*
Lr2TimelineFrameState::stateOverrideSource() const
{
    return stateOverrideSourceValue;
}

void
Lr2TimelineFrameState::setStateOverrideSource(Lr2TimelineState* source)
{
    if (stateOverrideSourceValue == source) {
        return;
    }

    if (stateOverrideSourceConnection != nullptr) {
        disconnect(stateOverrideSourceConnection);
        stateOverrideSourceConnection = {};
    }

    stateOverrideSourceValue = source;
    if (stateOverrideSourceValue) {
        stateOverrideSourceConnection =
          connect(stateOverrideSourceValue,
                  &Lr2TimelineState::stateChanged,
                  this,
                  &Lr2TimelineFrameState::refreshEffectiveStateOverride);
    }

    emit stateOverrideSourceChanged();
    refreshEffectiveStateOverride();
}

bool
Lr2TimelineFrameState::stateOverrideEnabled() const
{
    return stateOverrideEnabledValue;
}

void
Lr2TimelineFrameState::setStateOverrideEnabled(bool enabled)
{
    if (directStateOverrideEnabled == enabled) {
        return;
    }
    directStateOverrideEnabled = enabled;
    if (!directStateOverrideEnabled) {
        directStateOverrideValue = {};
    }
    refreshEffectiveStateOverride();
}

Lr2TimelineStateValue
Lr2TimelineFrameState::stateOverrideValue() const
{
    return currentStateOverrideValue;
}

void
Lr2TimelineFrameState::setStateOverrideValue(
  const Lr2TimelineStateValue& stateOverride)
{
    if (sameStateValue(directStateOverrideValue, stateOverride)) {
        return;
    }
    directStateOverrideValue = stateOverride;
    refreshEffectiveStateOverride();
}

bool
Lr2TimelineFrameState::forceHidden() const
{
    return forceHiddenValue;
}

void
Lr2TimelineFrameState::setForceHidden(bool forceHidden)
{
    if (forceHiddenValue == forceHidden) {
        return;
    }
    forceHiddenValue = forceHidden;
    emit forceHiddenChanged();
    updateTimelineConfiguration();
    updateFrame();
}

bool
Lr2TimelineFrameState::sliderTranslationEnabled() const
{
    return sliderTranslationEnabledValue;
}

void
Lr2TimelineFrameState::setSliderTranslationEnabled(bool enabled)
{
    if (sliderTranslationEnabledValue == enabled) {
        return;
    }
    sliderTranslationEnabledValue = enabled;
    timeline.setSliderTranslationEnabled(enabled);
    emit sliderTranslationChanged();
    updateTimelineConfiguration();
    updateFrame();
}

qreal
Lr2TimelineFrameState::sliderPosition() const
{
    return sliderPositionValue;
}

void
Lr2TimelineFrameState::setSliderPosition(qreal position)
{
    if (!std::isfinite(position)) {
        position = 0.0;
    }
    if (sameReal(sliderPositionValue, position)) {
        return;
    }
    sliderPositionValue = position;
    timeline.setSliderPosition(position);
    emit sliderTranslationChanged();
}

int
Lr2TimelineFrameState::sliderRange() const
{
    return sliderRangeValue;
}

void
Lr2TimelineFrameState::setSliderRange(int range)
{
    range = std::max(0, range);
    if (sliderRangeValue == range) {
        return;
    }
    sliderRangeValue = range;
    timeline.setSliderRange(range);
    emit sliderTranslationChanged();
}

int
Lr2TimelineFrameState::sliderDirection() const
{
    return sliderDirectionValue;
}

void
Lr2TimelineFrameState::setSliderDirection(int direction)
{
    if (sliderDirectionValue == direction) {
        return;
    }
    sliderDirectionValue = direction;
    timeline.setSliderDirection(direction);
    emit sliderTranslationChanged();
}

bool
Lr2TimelineFrameState::dstOffsetsEnabled() const
{
    return dstOffsetsEnabledValue;
}

void
Lr2TimelineFrameState::setDstOffsetsEnabled(bool enabled)
{
    if (dstOffsetsEnabledValue == enabled) {
        return;
    }
    dstOffsetsEnabledValue = enabled;
    timeline.setDstOffsetsEnabled(enabled);
    emit dstOffsetsChanged();
    updateTimelineConfiguration();
    updateFrame();
}

qreal
Lr2TimelineFrameState::dstOffsetLiftY() const
{
    return dstOffsetLiftYValue;
}

void
Lr2TimelineFrameState::setDstOffsetLiftY(qreal value)
{
    if (!std::isfinite(value)) {
        value = 0.0;
    }
    if (sameReal(dstOffsetLiftYValue, value)) {
        return;
    }
    dstOffsetLiftYValue = value;
    timeline.setDstOffsetLiftY(value);
    emit dstOffsetsChanged();
}

qreal
Lr2TimelineFrameState::dstOffsetLaneCoverY() const
{
    return dstOffsetLaneCoverYValue;
}

void
Lr2TimelineFrameState::setDstOffsetLaneCoverY(qreal value)
{
    if (!std::isfinite(value)) {
        value = 0.0;
    }
    if (sameReal(dstOffsetLaneCoverYValue, value)) {
        return;
    }
    dstOffsetLaneCoverYValue = value;
    timeline.setDstOffsetLaneCoverY(value);
    emit dstOffsetsChanged();
}

qreal
Lr2TimelineFrameState::dstOffsetHiddenY() const
{
    return dstOffsetHiddenYValue;
}

void
Lr2TimelineFrameState::setDstOffsetHiddenY(qreal value)
{
    if (!std::isfinite(value)) {
        value = 0.0;
    }
    if (sameReal(dstOffsetHiddenYValue, value)) {
        return;
    }
    dstOffsetHiddenYValue = value;
    timeline.setDstOffsetHiddenY(value);
    emit dstOffsetsChanged();
}

qreal
Lr2TimelineFrameState::dstOffsetHiddenA() const
{
    return dstOffsetHiddenAValue;
}

void
Lr2TimelineFrameState::setDstOffsetHiddenA(qreal value)
{
    if (!std::isfinite(value)) {
        value = 0.0;
    }
    if (sameReal(dstOffsetHiddenAValue, value)) {
        return;
    }
    dstOffsetHiddenAValue = value;
    timeline.setDstOffsetHiddenA(value);
    emit dstOffsetsChanged();
}

bool
Lr2TimelineFrameState::colorKeyEnabled() const
{
    return colorKeyEnabledValue;
}

void
Lr2TimelineFrameState::setColorKeyEnabled(bool enabled)
{
    if (colorKeyEnabledValue == enabled) {
        return;
    }
    colorKeyEnabledValue = enabled;
    emit colorKeyEnabledChanged();
    updateFrame();
}

bool
Lr2TimelineFrameState::supportsInvertedBlend() const
{
    return supportsInvertedBlendValue;
}

void
Lr2TimelineFrameState::setSupportsInvertedBlend(bool supported)
{
    if (supportsInvertedBlendValue == supported) {
        return;
    }
    supportsInvertedBlendValue = supported;
    emit supportsInvertedBlendChanged();
    updateFrame();
}

bool
Lr2TimelineFrameState::canUseStaticState() const
{
    return canUseStaticStateValue;
}

Lr2TimelineStateValue
Lr2TimelineFrameState::staticState() const
{
    return staticStateValid ? staticStateValue : Lr2TimelineStateValue{};
}

QVariant
Lr2TimelineFrameState::timelineTimers() const
{
    return currentTimelineTimers;
}

Lr2TimelineStateValue
Lr2TimelineFrameState::directState() const
{
    return directStateValue;
}

bool
Lr2TimelineFrameState::hasDirectState() const
{
    return hasDirectStateValue;
}

bool
Lr2TimelineFrameState::hasTimelineState() const
{
    return hasTimelineStateValue;
}

Lr2TimelineStateValue
Lr2TimelineFrameState::state() const
{
    return directStateValue;
}

bool
Lr2TimelineFrameState::hasState() const
{
    return hasStateValue;
}

bool
Lr2TimelineFrameState::isRenderable() const
{
    return renderable;
}

qreal
Lr2TimelineFrameState::x() const
{
    return currentFields.x;
}

qreal
Lr2TimelineFrameState::y() const
{
    return currentFields.y;
}

qreal
Lr2TimelineFrameState::w() const
{
    return currentFields.w;
}

qreal
Lr2TimelineFrameState::h() const
{
    return currentFields.h;
}

qreal
Lr2TimelineFrameState::a() const
{
    return hasStateValue ? currentFields.a : 0.0;
}

qreal
Lr2TimelineFrameState::r() const
{
    return currentFields.r;
}

qreal
Lr2TimelineFrameState::g() const
{
    return currentFields.g;
}

qreal
Lr2TimelineFrameState::b() const
{
    return currentFields.b;
}

qreal
Lr2TimelineFrameState::angle() const
{
    return currentFields.angle;
}

int
Lr2TimelineFrameState::center() const
{
    return currentFields.center;
}

int
Lr2TimelineFrameState::blend() const
{
    return currentFields.blend;
}

int
Lr2TimelineFrameState::filter() const
{
    return currentFields.filter;
}

int
Lr2TimelineFrameState::op4() const
{
    return currentFields.op4;
}

int
Lr2TimelineFrameState::rawBlendMode() const
{
    return rawBlendModeValue;
}

int
Lr2TimelineFrameState::blendMode() const
{
    return blendModeValue;
}

qreal
Lr2TimelineFrameState::tintR() const
{
    return tintRValue;
}

qreal
Lr2TimelineFrameState::tintG() const
{
    return tintGValue;
}

qreal
Lr2TimelineFrameState::tintB() const
{
    return tintBValue;
}

bool
Lr2TimelineFrameState::hasColorTint() const
{
    return hasColorTintValue;
}

QColor
Lr2TimelineFrameState::tintColor() const
{
    return tintColorValue;
}

qreal
Lr2TimelineFrameState::opacity() const
{
    return opacityValue;
}

Lr2TimelineState*
Lr2TimelineFrameState::timelineState()
{
    return &timeline;
}

bool
Lr2TimelineFrameState::sameReal(qreal left, qreal right)
{
    return std::abs(left - right) <= 0.0001;
}

bool
Lr2TimelineFrameState::sameStateValue(const Lr2TimelineStateValue& left,
                                      const Lr2TimelineStateValue& right)
{
    return left.valid == right.valid && sameReal(left.x, right.x) &&
           sameReal(left.y, right.y) && sameReal(left.w, right.w) &&
           sameReal(left.h, right.h) && sameReal(left.a, right.a) &&
           sameReal(left.r, right.r) && sameReal(left.g, right.g) &&
           sameReal(left.b, right.b) && sameReal(left.angle, right.angle) &&
           left.center == right.center && sameReal(left.sortId, right.sortId) &&
           left.blend == right.blend && left.filter == right.filter &&
           left.op1 == right.op1 && left.op2 == right.op2 &&
           left.op3 == right.op3 && left.op4 == right.op4;
}

Lr2TimelineFrameState::StateFields
Lr2TimelineFrameState::fieldsFromState(const Lr2TimelineStateValue& state)
{
    StateFields fields;
    fields.x = state.x;
    fields.y = state.y;
    fields.w = state.w;
    fields.h = state.h;
    fields.a = state.a;
    fields.r = state.r;
    fields.g = state.g;
    fields.b = state.b;
    fields.angle = state.angle;
    fields.center = state.center;
    fields.blend = state.blend;
    fields.filter = state.filter;
    fields.op4 = state.op4;
    return fields;
}

qreal
Lr2TimelineFrameState::clampedTint(qreal value)
{
    return std::clamp(value, 0.0, 255.0) / 255.0;
}

void
Lr2TimelineFrameState::refreshEffectiveStateOverride()
{
    bool nextEnabled = false;
    Lr2TimelineStateValue nextValue;

    if (stateOverrideSourceValue) {
        nextValue = stateOverrideSourceValue->hasState()
                      ? stateOverrideSourceValue->state()
                      : Lr2TimelineStateValue{};
        nextEnabled = nextValue.valid;
    } else if (directStateOverrideEnabled) {
        nextValue = directStateOverrideValue;
        nextEnabled = true;
    }

    if (!nextEnabled && !directStateOverrideEnabled) {
        nextValue = {};
    }

    const bool enabledChanged = stateOverrideEnabledValue != nextEnabled;
    const bool valueChanged =
      !sameStateValue(currentStateOverrideValue, nextValue);
    if (!enabledChanged && !valueChanged) {
        return;
    }

    stateOverrideEnabledValue = nextEnabled;
    currentStateOverrideValue = nextValue;
    emit stateOverrideChanged();
    if (enabledChanged) {
        updateTimelineConfiguration();
    }
    updateFrame();
}

void
Lr2TimelineFrameState::updateTimelineConfiguration()
{
    const bool nextCanUseStaticState =
      !stateOverrideEnabledValue && !sliderTranslationEnabledValue &&
      !dstOffsetsEnabledValue && !forceHiddenValue &&
      timeline.canUseStaticState();
    const bool nextEnabled =
      !stateOverrideEnabledValue && !forceHiddenValue && !nextCanUseStaticState;
    timeline.setEnabled(nextEnabled);
}

void
Lr2TimelineFrameState::updateTimelineTimers()
{
    const QVariant nextTimelineTimers =
      timeline.usesDynamicTimer() ? currentTimers : QVariant{};
    if (currentTimelineTimers == nextTimelineTimers) {
        return;
    }
    currentTimelineTimers = nextTimelineTimers;
    timeline.setTimers(currentTimelineTimers);
    emit timelineTimersChanged();
}

void
Lr2TimelineFrameState::reconnectGameplayFrameState()
{
    if (gameplayFrameStateConnection != nullptr) {
        disconnect(gameplayFrameStateConnection);
        gameplayFrameStateConnection = {};
    }
    if (gameplayFrameStateDestroyedConnection != nullptr) {
        disconnect(gameplayFrameStateDestroyedConnection);
        gameplayFrameStateDestroyedConnection = {};
    }
    if (!useGameplayRhythmTimerValue || !gameplayFrameStateValue) {
        return;
    }
    gameplayFrameStateConnection =
      connect(gameplayFrameStateValue,
              &Lr2GameplayFrameState::rhythmTimerSkinTimeChanged,
              this,
              &Lr2TimelineFrameState::updateEffectiveTimerFire);
    gameplayFrameStateDestroyedConnection =
      connect(gameplayFrameStateValue, &QObject::destroyed, this, [this] {
          gameplayFrameStateValue = nullptr;
          gameplayFrameStateConnection = {};
          gameplayFrameStateDestroyedConnection = {};
          emit gameplayFrameStateChanged();
          updateEffectiveTimerFire();
      });
}

void
Lr2TimelineFrameState::updateEffectiveTimerFire()
{
    timeline.setTimerFire(effectiveTimerFire());
}

int
Lr2TimelineFrameState::effectiveTimerFire() const
{
    return useGameplayRhythmTimerValue && gameplayFrameStateValue
             ? gameplayFrameStateValue->rhythmTimerSkinTime()
             : timerFireValue;
}

void
Lr2TimelineFrameState::updateFrame()
{
    const bool previousCanUseStaticState = canUseStaticStateValue;
    const bool previousStaticStateValid = staticStateValid;
    const Lr2TimelineStateValue previousStaticState = staticStateValue;
    const Lr2TimelineStateValue previousDirectState = directStateValue;
    const bool previousHasDirectState = hasDirectStateValue;
    const bool previousHasTimelineState = hasTimelineStateValue;
    const bool previousHasState = hasStateValue;
    const bool previousRenderable = renderable;
    const StateFields previousFields = currentFields;
    const int previousRawBlendMode = rawBlendModeValue;
    const int previousBlendMode = blendModeValue;
    const qreal previousTintR = tintRValue;
    const qreal previousTintG = tintGValue;
    const qreal previousTintB = tintBValue;
    const bool previousHasColorTint = hasColorTintValue;
    const QColor previousTintColor = tintColorValue;
    const qreal previousOpacity = opacityValue;

    canUseStaticStateValue = !stateOverrideEnabledValue &&
                             !sliderTranslationEnabledValue &&
                             !dstOffsetsEnabledValue && !forceHiddenValue &&
                             timeline.canUseStaticState();
    staticStateValue =
      canUseStaticStateValue ? timeline.staticState() : Lr2TimelineStateValue{};
    staticStateValid = canUseStaticStateValue && staticStateValue.valid;

    const bool hasValidOverride =
      stateOverrideEnabledValue && currentStateOverrideValue.valid;

    if (!forceHiddenValue && hasValidOverride) {
        directStateValue = currentStateOverrideValue;
    } else if (!forceHiddenValue && staticStateValid) {
        directStateValue = staticStateValue;
    } else {
        directStateValue = {};
    }

    hasDirectStateValue =
      !forceHiddenValue && (hasValidOverride || staticStateValid);
    hasTimelineStateValue =
      !forceHiddenValue && !hasDirectStateValue && timeline.hasState();
    hasStateValue = hasDirectStateValue || hasTimelineStateValue;

    if (hasDirectStateValue) {
        currentFields = fieldsFromState(directStateValue);
    } else if (hasTimelineStateValue) {
        currentFields = fieldsFromState(timeline.state());
    } else {
        currentFields = {};
        currentFields.a = 0.0;
    }

    rawBlendModeValue = hasStateValue ? currentFields.blend : 1;
    blendModeValue = normalizedBlendMode(rawBlendModeValue);
    renderable = hasStateValue &&
                 (currentFields.blend == 0 || currentFields.a > 0.0) &&
                 currentFields.w != 0.0 && currentFields.h != 0.0;
    tintRValue = hasStateValue ? clampedTint(currentFields.r) : 1.0;
    tintGValue = hasStateValue ? clampedTint(currentFields.g) : 1.0;
    tintBValue = hasStateValue ? clampedTint(currentFields.b) : 1.0;
    hasColorTintValue = std::abs(tintRValue - 1.0) > 0.001 ||
                        std::abs(tintGValue - 1.0) > 0.001 ||
                        std::abs(tintBValue - 1.0) > 0.001;
    tintColorValue = QColor::fromRgbF(static_cast<float>(tintRValue),
                                      static_cast<float>(tintGValue),
                                      static_cast<float>(tintBValue),
                                      1.0);
    opacityValue =
      hasStateValue ? (currentFields.blend == 0 ? 1.0 : currentFields.a / 255.0)
                    : 0.0;

    if (previousCanUseStaticState != canUseStaticStateValue ||
        previousStaticStateValid != staticStateValid ||
        !sameStateValue(previousStaticState, staticStateValue)) {
        emit staticStateChanged();
    }
    if (previousHasDirectState != hasDirectStateValue ||
        !sameStateValue(previousDirectState, directStateValue)) {
        emit directStateChanged();
    }
    if (previousHasTimelineState != hasTimelineStateValue) {
        emit hasTimelineStateChanged();
    }
    if (previousHasState != hasStateValue) {
        emit hasStateChanged();
    }
    if (previousRenderable != renderable) {
        emit renderableChanged();
    }
    if (!sameReal(previousFields.x, currentFields.x) ||
        !sameReal(previousFields.y, currentFields.y) ||
        !sameReal(previousFields.w, currentFields.w) ||
        !sameReal(previousFields.h, currentFields.h) ||
        !sameReal(previousFields.angle, currentFields.angle) ||
        previousFields.center != currentFields.center) {
        emit geometryChanged();
    }
    if (!sameReal(previousFields.a, currentFields.a) ||
        !sameReal(previousOpacity, opacityValue)) {
        emit alphaChanged();
    }
    if (!sameReal(previousFields.r, currentFields.r) ||
        !sameReal(previousFields.g, currentFields.g) ||
        !sameReal(previousFields.b, currentFields.b) ||
        !sameReal(previousTintR, tintRValue) ||
        !sameReal(previousTintG, tintGValue) ||
        !sameReal(previousTintB, tintBValue) ||
        previousHasColorTint != hasColorTintValue ||
        previousTintColor != tintColorValue) {
        emit colorChanged();
    }
    if (previousFields.blend != currentFields.blend ||
        previousRawBlendMode != rawBlendModeValue ||
        previousBlendMode != blendModeValue) {
        emit blendChanged();
    }
    if (previousFields.filter != currentFields.filter) {
        emit filterChanged();
    }
    if (previousFields.op4 != currentFields.op4) {
        emit op4Changed();
    }
}

int
Lr2TimelineFrameState::normalizedBlendMode(int rawBlendMode) const
{
    if (rawBlendMode == 0 && !colorKeyEnabledValue) {
        return 1;
    }
    if (rawBlendMode == 10 && !supportsInvertedBlendValue) {
        return 1;
    }
    if (rawBlendMode == 6 || rawBlendMode == 11) {
        return 1;
    }
    return rawBlendMode;
}
} // namespace qml::lr2
