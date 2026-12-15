#include "Lr2SkinClock.h"

#include <algorithm>
#include <cmath>

namespace qml::lr2 {
Lr2SkinClock::Lr2SkinClock(QObject* parent)
  : QObject(parent)
{
}

qreal
Lr2SkinClock::nowMs() const
{
    return currentNowMs;
}

void
Lr2SkinClock::setNowMs(qreal value)
{
    if (sameReal(currentNowMs, value)) {
        return;
    }
    currentNowMs = value;
    emit nowMsChanged();
    recompute();
}

qreal
Lr2SkinClock::sceneStartMs() const
{
    return currentSceneStartMs;
}

void
Lr2SkinClock::setSceneStartMs(qreal value)
{
    if (sameReal(currentSceneStartMs, value)) {
        return;
    }
    currentSceneStartMs = value;
    emit sceneStartMsChanged();
    recompute();
}

int
Lr2SkinClock::resolutionMs() const
{
    return currentResolutionMs;
}

void
Lr2SkinClock::setResolutionMs(int value)
{
    value = std::max(1, value);
    if (currentResolutionMs == value) {
        return;
    }
    currentResolutionMs = value;
    emit resolutionMsChanged();
}

QString
Lr2SkinClock::screenKey() const
{
    return screenKeyValue;
}

void
Lr2SkinClock::setScreenKey(const QString& value)
{
    if (screenKeyValue == value) {
        return;
    }
    screenKeyValue = value;
    emit screenKeyChanged();
    recompute();
}

int
Lr2SkinClock::selectAnimationLimit() const
{
    return selectAnimationLimitValue;
}

void
Lr2SkinClock::setSelectAnimationLimit(int value)
{
    value = std::max(0, value);
    if (selectAnimationLimitValue == value) {
        return;
    }
    selectAnimationLimitValue = value;
    emit selectAnimationLimitChanged();
    recompute();
}

int
Lr2SkinClock::barAnimationLimit() const
{
    return barAnimationLimitValue;
}

void
Lr2SkinClock::setBarAnimationLimit(int value)
{
    value = std::max(0, value);
    if (barAnimationLimitValue == value) {
        return;
    }
    barAnimationLimitValue = value;
    emit barAnimationLimitChanged();
    recompute();
}

int
Lr2SkinClock::selectInfoAnimationLimit() const
{
    return selectInfoAnimationLimitValue;
}

void
Lr2SkinClock::setSelectInfoAnimationLimit(int value)
{
    value = std::max(0, value);
    if (selectInfoAnimationLimitValue == value) {
        return;
    }
    selectInfoAnimationLimitValue = value;
    emit selectInfoAnimationLimitChanged();
    recompute();
}

int
Lr2SkinClock::selectInfoStartSkinTime() const
{
    return selectInfoStartSkinTimeValue;
}

void
Lr2SkinClock::setSelectInfoStartSkinTime(int value)
{
    value = std::max(0, value);
    if (selectInfoStartSkinTimeValue == value) {
        return;
    }
    selectInfoStartSkinTimeValue = value;
    emit selectInfoStartSkinTimeChanged();
    recompute();
}

int
Lr2SkinClock::globalSkinTime() const
{
    return globalSkinTimeValue;
}

int
Lr2SkinClock::selectLiveSkinTime() const
{
    return selectLiveSkinTimeValue;
}

int
Lr2SkinClock::selectSourceSkinTime() const
{
    return selectSourceSkinTimeValue;
}

int
Lr2SkinClock::selectInfoElapsed() const
{
    return selectInfoElapsedValue;
}

int
Lr2SkinClock::renderSkinTime() const
{
    return renderSkinTimeValue;
}

int
Lr2SkinClock::barSkinTime() const
{
    return barSkinTimeValue;
}

qreal
Lr2SkinClock::quantize(qreal now) const
{
    const auto resolution =
      static_cast<qreal>(std::max(1, currentResolutionMs));
    return std::floor(now / resolution) * resolution;
}

void
Lr2SkinClock::advance(qreal now)
{
    advanceTo(quantize(now), true);
}

void
Lr2SkinClock::advanceFrame(qreal now)
{
    advanceTo(quantize(now), false);
}

void
Lr2SkinClock::advancePreciseFrame(qreal now)
{
    advanceTo(now, false);
}

void
Lr2SkinClock::restart(qreal now)
{
    const qreal nextNow = quantize(now);
    const bool nowChanged = !sameReal(currentNowMs, nextNow);
    const bool sceneStartChanged = !sameReal(currentSceneStartMs, nextNow);

    currentNowMs = nextNow;
    currentSceneStartMs = nextNow;

    if (nowChanged) {
        emit nowMsChanged();
    }
    if (sceneStartChanged) {
        emit sceneStartMsChanged();
    }
    if (nowChanged || sceneStartChanged) {
        recompute();
    }
}

void
Lr2SkinClock::restartSelectInfoTimer()
{
    setSelectInfoStartSkinTime(selectLiveSkinTimeValue);
}

void
Lr2SkinClock::advanceTo(qreal now, bool notifyNow)
{
    if (sameReal(currentNowMs, now)) {
        return;
    }

    currentNowMs = now;
    if (notifyNow) {
        emit nowMsChanged();
    }
    recompute();
}

void
Lr2SkinClock::recompute()
{
    const int nextGlobalSkinTime = std::max(
      0, static_cast<int>(std::floor(currentNowMs - currentSceneStartMs)));
    const bool isSelect = screenKeyValue == QStringLiteral("select");
    const int nextRenderSkinTime =
      isSelect ? std::min(nextGlobalSkinTime, selectAnimationLimitValue)
               : nextGlobalSkinTime;
    const int nextBarSkinTime =
      isSelect ? std::min(nextGlobalSkinTime, barAnimationLimitValue)
               : nextRenderSkinTime;
    const int nextSelectSourceSkinTime = nextGlobalSkinTime;
    const int nextSelectLiveSkinTime =
      isSelect ? std::max(nextRenderSkinTime, nextSelectSourceSkinTime)
               : nextRenderSkinTime;
    const int nextSelectInfoElapsed =
      std::clamp(nextSelectLiveSkinTime - selectInfoStartSkinTimeValue,
                 0,
                 selectInfoAnimationLimitValue);

    const bool globalChanged = globalSkinTimeValue != nextGlobalSkinTime;
    const bool selectLiveChanged =
      selectLiveSkinTimeValue != nextSelectLiveSkinTime;
    const bool selectSourceChanged =
      selectSourceSkinTimeValue != nextSelectSourceSkinTime;
    const bool infoElapsedChanged =
      selectInfoElapsedValue != nextSelectInfoElapsed;
    const bool renderChanged = renderSkinTimeValue != nextRenderSkinTime;
    const bool barChanged = barSkinTimeValue != nextBarSkinTime;

    globalSkinTimeValue = nextGlobalSkinTime;
    selectLiveSkinTimeValue = nextSelectLiveSkinTime;
    selectSourceSkinTimeValue = nextSelectSourceSkinTime;
    selectInfoElapsedValue = nextSelectInfoElapsed;
    renderSkinTimeValue = nextRenderSkinTime;
    barSkinTimeValue = nextBarSkinTime;

    if (globalChanged) {
        emit globalSkinTimeChanged();
    }
    if (selectLiveChanged) {
        emit selectLiveSkinTimeChanged();
    }
    if (selectSourceChanged) {
        emit selectSourceSkinTimeChanged();
    }
    if (infoElapsedChanged) {
        emit selectInfoElapsedChanged();
    }
    if (renderChanged) {
        emit renderSkinTimeChanged();
    }
    if (barChanged) {
        emit barSkinTimeChanged();
    }
}

bool
Lr2SkinClock::sameReal(qreal lhs, qreal rhs)
{
    return std::abs(lhs - rhs) <= 0.000001;
}
} // namespace qml::lr2
