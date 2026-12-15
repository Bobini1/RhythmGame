#include "Lr2SelectVisualState.h"

#include <algorithm>
#include <cmath>

namespace qml::lr2 {
Lr2SelectVisualState::Lr2SelectVisualState(QObject* parent)
  : QObject(parent)
{
}

qreal
Lr2SelectVisualState::visualIndex() const
{
    return visualIndexValue;
}

void
Lr2SelectVisualState::setVisualIndex(qreal value)
{
    stopAnimation();
    setVisualIndexValue(value);
}

void
Lr2SelectVisualState::setVisualIndexValue(qreal value)
{
    if (visualIndexValue == value) {
        return;
    }
    visualIndexValue = value;
    emit visualIndexChanged();
    recompute();
}

int
Lr2SelectVisualState::logicalCount() const
{
    return logicalCountValue;
}

void
Lr2SelectVisualState::setLogicalCount(int value)
{
    value = std::max(0, value);
    if (logicalCountValue == value) {
        return;
    }
    logicalCountValue = value;
    emit logicalCountChanged();
    recompute();
}

int
Lr2SelectVisualState::scrollDirection() const
{
    return scrollDirectionValue;
}

void
Lr2SelectVisualState::setScrollDirection(int value)
{
    if (scrollDirectionValue == value) {
        return;
    }
    scrollDirectionValue = value;
    emit scrollDirectionChanged();
    recompute();
}

int
Lr2SelectVisualState::scrollDownDirection() const
{
    return scrollDownDirectionValue;
}

void
Lr2SelectVisualState::setScrollDownDirection(int value)
{
    if (scrollDownDirectionValue == value) {
        return;
    }
    scrollDownDirectionValue = value;
    emit scrollDownDirectionChanged();
    recompute();
}

int
Lr2SelectVisualState::fixed() const
{
    return fixedValue;
}

int
Lr2SelectVisualState::rawFixed() const
{
    return rawFixedValue;
}

int
Lr2SelectVisualState::baseIndex() const
{
    return baseIndexValue;
}

int
Lr2SelectVisualState::cursorBaseIndex() const
{
    return cursorBaseIndexValue;
}

qreal
Lr2SelectVisualState::offset() const
{
    return offsetValue;
}

bool
Lr2SelectVisualState::animationRunning() const
{
    return animationRunningValue;
}

void
Lr2SelectVisualState::jumpTo(qreal value)
{
    stopAnimation();
    setVisualIndexValue(value);
}

void
Lr2SelectVisualState::startAnimation(qreal from,
                                     qreal to,
                                     int durationMs,
                                     qreal nowMs)
{
    durationMs = std::max(0, durationMs);
    if (durationMs <= 0 || from == to) {
        jumpTo(to);
        emit animationFinished();
        return;
    }

    animationFrom = from;
    animationTo = to;
    animationStartMs = nowMs;
    animationEndMs = nowMs + durationMs;

    const bool wasRunning = animationRunningValue;
    animationRunningValue = true;
    setVisualIndexValue(from);
    if (!wasRunning) {
        emit animationRunningChanged();
    }
    advanceAnimation(nowMs);
}

bool
Lr2SelectVisualState::advanceAnimation(qreal nowMs)
{
    if (!animationRunningValue) {
        return false;
    }

    if (nowMs >= animationEndMs) {
        animationRunningValue = false;
        setVisualIndexValue(animationTo);
        emit animationRunningChanged();
        emit animationFinished();
        return true;
    }

    const qreal duration =
      std::max<qreal>(1.0, animationEndMs - animationStartMs);
    const qreal progress =
      std::clamp((nowMs - animationStartMs) / duration, 0.0, 1.0);
    setVisualIndexValue(animationFrom +
                        (animationTo - animationFrom) * progress);
    return true;
}

void
Lr2SelectVisualState::stopAnimation()
{
    if (!animationRunningValue) {
        return;
    }
    animationRunningValue = false;
    emit animationRunningChanged();
}

void
Lr2SelectVisualState::recompute()
{
    int nextFixed = 0;
    int nextRawFixed = 0;
    int nextBaseIndex = 0;
    int nextCursorBaseIndex = 0;
    qreal nextOffset = 0.0;

    if (logicalCountValue > 0) {
        const auto span = static_cast<qint64>(logicalCountValue) * 1000;
        const auto rounded =
          static_cast<qint64>(std::floor(visualIndexValue * 1000.0 + 0.5));
        nextRawFixed = static_cast<int>(rounded);
        nextFixed = static_cast<int>(((rounded % span) + span) % span);
        nextBaseIndex = nextFixed / 1000;
        nextOffset = nextFixed / 1000.0 - nextBaseIndex;
        nextCursorBaseIndex = nextBaseIndex;
        if (nextFixed % 1000 != 0 &&
            scrollDirectionValue == scrollDownDirectionValue) {
            ++nextCursorBaseIndex;
        }
    }

    const bool nextFixedChanged = fixedValue != nextFixed;
    const bool nextRawFixedChanged = rawFixedValue != nextRawFixed;
    const bool nextBaseChanged = baseIndexValue != nextBaseIndex;
    const bool nextCursorChanged = cursorBaseIndexValue != nextCursorBaseIndex;
    const bool nextOffsetChanged = offsetValue != nextOffset;

    fixedValue = nextFixed;
    rawFixedValue = nextRawFixed;
    baseIndexValue = nextBaseIndex;
    cursorBaseIndexValue = nextCursorBaseIndex;
    offsetValue = nextOffset;

    if (nextFixedChanged) {
        emit fixedChanged();
    }
    if (nextRawFixedChanged) {
        emit rawFixedChanged();
    }
    if (nextBaseChanged) {
        emit baseIndexChanged();
    }
    if (nextCursorChanged) {
        emit cursorBaseIndexChanged();
    }
    if (nextBaseChanged || nextCursorChanged) {
        emit logicalPositionChanged();
    }
    if (nextOffsetChanged) {
        emit offsetChanged();
    }
}
} // namespace qml::lr2
