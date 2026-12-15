#include "Lr2SkinFrameDriver.h"

#include "Lr2GameplayFrameState.h"
#include "Lr2SelectVisualState.h"
#include "Lr2SkinClock.h"

#include <QDateTime>
#include <QVariant>

#include <algorithm>
#include <cmath>

namespace qml::lr2 {
Lr2SkinFrameDriver::Lr2SkinFrameDriver(QObject* parent)
  : QObject(parent)
{
}

Lr2SkinClock*
Lr2SkinFrameDriver::clock() const
{
    return clockValue;
}

void
Lr2SkinFrameDriver::setClock(Lr2SkinClock* clock)
{
    if (clockValue == clock) {
        return;
    }
    clockValue = clock;
    emit clockChanged();
}

QObject*
Lr2SkinFrameDriver::frameAnimation() const
{
    return frameAnimationValue;
}

void
Lr2SkinFrameDriver::setFrameAnimation(QObject* animation)
{
    if (frameAnimationValue == animation) {
        return;
    }
    frameAnimationValue = animation;
    reconnectFrameAnimation();
    emit frameAnimationChanged();
}

Lr2GameplayFrameState*
Lr2SkinFrameDriver::gameplayFrameState() const
{
    return gameplayFrameStateValue;
}

void
Lr2SkinFrameDriver::setGameplayFrameState(Lr2GameplayFrameState* state)
{
    if (gameplayFrameStateValue == state) {
        return;
    }
    gameplayFrameStateValue = state;
    emit gameplayFrameStateChanged();
}

Lr2SelectVisualState*
Lr2SkinFrameDriver::selectVisualState() const
{
    return selectVisualStateValue;
}

void
Lr2SkinFrameDriver::setSelectVisualState(Lr2SelectVisualState* state)
{
    if (selectVisualStateValue == state) {
        return;
    }
    selectVisualStateValue = state;
    emit selectVisualStateChanged();
}

bool
Lr2SkinFrameDriver::gameplayScreen() const
{
    return gameplayScreenValue;
}

void
Lr2SkinFrameDriver::setGameplayScreen(bool value)
{
    if (gameplayScreenValue == value) {
        return;
    }
    gameplayScreenValue = value;
    emit gameplayScreenChanged();
}

bool
Lr2SkinFrameDriver::gameplayStartupPending() const
{
    return gameplayStartupPendingValue;
}

void
Lr2SkinFrameDriver::setGameplayStartupPending(bool value)
{
    if (gameplayStartupPendingValue == value) {
        return;
    }
    gameplayStartupPendingValue = value;
    emit gameplayStartupPendingChanged();
}

int
Lr2SkinFrameDriver::currentFps() const
{
    return currentCurrentFps;
}

int
Lr2SkinFrameDriver::fpsSampleIntervalMs() const
{
    return currentFpsSampleIntervalMs;
}

void
Lr2SkinFrameDriver::setFpsSampleIntervalMs(int value)
{
    value = std::max(1, value);
    if (currentFpsSampleIntervalMs == value) {
        return;
    }
    currentFpsSampleIntervalMs = value;
    emit fpsSampleIntervalMsChanged();
}

void
Lr2SkinFrameDriver::tick()
{
    auto* frameClock = clockValue.data();
    if (frameClock == nullptr) {
        return;
    }

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const qreal now = static_cast<qreal>(nowMs);
    if (clockRestartPending) {
        clockRestartPending = false;
        frameClock->restart(now);
        if (auto* restarted = clockValue.data()) {
            restarted->restartSelectInfoTimer();
        }
    }

    if (lastFpsSampleMs <= 0 || nowMs < lastFpsSampleMs) {
        lastFpsSampleMs = nowMs;
        framesSinceFpsSample = 0;
    }
    ++framesSinceFpsSample;
    const qint64 fpsSampleElapsedMs = nowMs - lastFpsSampleMs;
    if (fpsSampleElapsedMs >= currentFpsSampleIntervalMs) {
        setCurrentFps(static_cast<int>(
          std::lround(static_cast<qreal>(framesSinceFpsSample) * 1000.0 /
                      static_cast<qreal>(fpsSampleElapsedMs))));
        lastFpsSampleMs = nowMs;
        framesSinceFpsSample = 0;
    }

    // Restart and FPS notifications can replace or destroy the clock.
    frameClock = clockValue.data();
    if (frameClock == nullptr) {
        return;
    }
    if (auto* frame = gameplayFrameStateValue.data();
        gameplayScreenValue && frame != nullptr) {
        const int frameSkinTime = std::max(
          0, static_cast<int>(std::floor(now - frameClock->sceneStartMs())));
        frame->refresh(frameSkinTime);
    } else if (auto* selection = selectVisualStateValue.data()) {
        selection->advanceAnimation(now);
    }

    frameClock = clockValue.data();
    if (frameClock == nullptr) {
        return;
    }
    if (gameplayScreenValue) {
        frameClock->advancePreciseFrame(now);
    } else {
        frameClock->advanceFrame(now);
    }

    if (gameplayScreenValue && gameplayStartupPendingValue) {
        emit gameplayStartupTickRequested();
    }
}

void
Lr2SkinFrameDriver::setCurrentFps(int value)
{
    if (currentCurrentFps == value) {
        return;
    }
    currentCurrentFps = value;
    emit currentFpsChanged();
}

void
Lr2SkinFrameDriver::requestClockRestart()
{
    clockRestartPending = true;
}

void
Lr2SkinFrameDriver::reconnectFrameAnimation()
{
    if (frameAnimationConnection != nullptr) {
        QObject::disconnect(frameAnimationConnection);
        frameAnimationConnection = {};
    }
    if (!frameAnimationValue) {
        return;
    }

    frameAnimationConnection = QObject::connect(frameAnimationValue,
                                                SIGNAL(triggered()),
                                                this,
                                                SLOT(tickFrameAnimation()));
}

void
Lr2SkinFrameDriver::tickFrameAnimation()
{
    if (!frameAnimationValue) {
        return;
    }
    tick();
}
} // namespace qml::lr2
