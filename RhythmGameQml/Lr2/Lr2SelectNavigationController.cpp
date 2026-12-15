#include "Lr2SelectNavigationController.h"

#include <QDateTime>

#include <algorithm>
#include <cmath>
#include <limits>

namespace qml::lr2 {
Lr2SelectNavigationController::Lr2SelectNavigationController(QObject* parent)
  : QObject(parent)
{
}

Lr2SelectVisualState*
Lr2SelectNavigationController::visualState() const
{
    return visualStateValue;
}

void
Lr2SelectNavigationController::setVisualState(Lr2SelectVisualState* state)
{
    if (visualStateValue == state) {
        return;
    }
    if (visualCursorConnection != nullptr) {
        disconnect(visualCursorConnection);
        visualCursorConnection = {};
    }
    if (visualAnimationConnection != nullptr) {
        disconnect(visualAnimationConnection);
        visualAnimationConnection = {};
    }
    visualStateValue = state;
    connectVisualStateSignals();
    emit visualStateChanged();
}

int
Lr2SelectNavigationController::currentIndex() const
{
    return currentIndexValue;
}
void
Lr2SelectNavigationController::setCurrentIndex(int value)
{
    if (currentIndexValue == value) {
        return;
    }
    currentIndexValue = value;
    emit currentIndexChanged();
}

int
Lr2SelectNavigationController::targetIndex() const
{
    return targetIndexValue;
}
void
Lr2SelectNavigationController::setTargetIndex(int value)
{
    if (targetIndexValue == value) {
        return;
    }
    targetIndexValue = value;
    emit targetIndexChanged();
}

int
Lr2SelectNavigationController::selectedOffset() const
{
    return selectedOffsetValue;
}
void
Lr2SelectNavigationController::setSelectedOffset(int value)
{
    if (selectedOffsetValue == value) {
        return;
    }
    selectedOffsetValue = value;
    emit selectedOffsetChanged();
}

qreal
Lr2SelectNavigationController::targetVisualIndex() const
{
    return targetVisualIndexValue;
}
void
Lr2SelectNavigationController::setTargetVisualIndex(qreal value)
{
    if (targetVisualIndexValue == value) {
        return;
    }
    targetVisualIndexValue = value;
    emit targetVisualIndexChanged();
}

int
Lr2SelectNavigationController::oldBarFixed() const
{
    return oldBarFixedValue;
}
void
Lr2SelectNavigationController::setOldBarFixed(int value)
{
    if (oldBarFixedValue == value) {
        return;
    }
    oldBarFixedValue = value;
    emit oldBarFixedChanged();
}

int
Lr2SelectNavigationController::nowBarFixed() const
{
    return nowBarFixedValue;
}
void
Lr2SelectNavigationController::setNowBarFixed(int value)
{
    if (nowBarFixedValue == value) {
        return;
    }
    nowBarFixedValue = value;
    emit nowBarFixedChanged();
}

qreal
Lr2SelectNavigationController::barMoveStartMs() const
{
    return currentBarMoveStartMs;
}
void
Lr2SelectNavigationController::setBarMoveStartMs(qreal value)
{
    if (currentBarMoveStartMs == value) {
        return;
    }
    currentBarMoveStartMs = value;
    emit barMoveStartMsChanged();
}

qreal
Lr2SelectNavigationController::barMoveEndMs() const
{
    return currentBarMoveEndMs;
}
void
Lr2SelectNavigationController::setBarMoveEndMs(qreal value)
{
    if (currentBarMoveEndMs == value) {
        return;
    }
    currentBarMoveEndMs = value;
    emit barMoveEndMsChanged();
}

bool
Lr2SelectNavigationController::updatesActive() const
{
    return updatesActiveValue;
}
void
Lr2SelectNavigationController::setUpdatesActive(bool value)
{
    if (updatesActiveValue == value) {
        return;
    }
    updatesActiveValue = value;
    emit updatesActiveChanged();
}

bool
Lr2SelectNavigationController::suppressVisualIndexPublish() const
{
    return suppressVisualIndexPublishValue;
}
void
Lr2SelectNavigationController::setSuppressVisualIndexPublish(bool value)
{
    if (suppressVisualIndexPublishValue == value) {
        return;
    }
    suppressVisualIndexPublishValue = value;
    emit suppressVisualIndexPublishChanged();
}

int
Lr2SelectNavigationController::scrollDirection() const
{
    return scrollDirectionValue;
}
void
Lr2SelectNavigationController::setScrollDirection(int value)
{
    if (scrollDirectionValue == value) {
        return;
    }
    scrollDirectionValue = value;
    emit scrollDirectionChanged();
}

bool
Lr2SelectNavigationController::suppressNextSelectionSound() const
{
    return suppressNextSelectionSoundValue;
}
void
Lr2SelectNavigationController::setSuppressNextSelectionSound(bool value)
{
    if (suppressNextSelectionSoundValue == value) {
        return;
    }
    suppressNextSelectionSoundValue = value;
    emit suppressNextSelectionSoundChanged();
}

int
Lr2SelectNavigationController::lastSyncedCursorBaseIndex() const
{
    return lastSyncedCursorBaseIndexValue;
}
void
Lr2SelectNavigationController::setLastSyncedCursorBaseIndex(int value)
{
    if (lastSyncedCursorBaseIndexValue == value) {
        return;
    }
    lastSyncedCursorBaseIndexValue = value;
    emit lastSyncedCursorBaseIndexChanged();
}

bool
Lr2SelectNavigationController::rankingMode() const
{
    return rankingModeValue;
}
void
Lr2SelectNavigationController::setRankingMode(bool value)
{
    if (rankingModeValue == value) {
        return;
    }
    rankingModeValue = value;
    emit rankingModeChanged();
}

int
Lr2SelectNavigationController::logicalCount() const
{
    return logicalCountValue;
}
void
Lr2SelectNavigationController::setLogicalCount(int value)
{
    value = std::max(0, value);
    if (logicalCountValue == value) {
        return;
    }
    logicalCountValue = value;
    emit logicalCountChanged();
}

int
Lr2SelectNavigationController::lr2SpeedFirst() const
{
    return lr2SpeedFirstValue;
}
void
Lr2SelectNavigationController::setLr2SpeedFirst(int value)
{
    if (lr2SpeedFirstValue == value) {
        return;
    }
    lr2SpeedFirstValue = value;
    emit lr2SpeedFirstChanged();
}

int
Lr2SelectNavigationController::lr2SpeedNext() const
{
    return lr2SpeedNextValue;
}
void
Lr2SelectNavigationController::setLr2SpeedNext(int value)
{
    if (lr2SpeedNextValue == value) {
        return;
    }
    lr2SpeedNextValue = value;
    emit lr2SpeedNextChanged();
}

int
Lr2SelectNavigationController::lr2ScrollUp() const
{
    return lr2ScrollUpValue;
}
void
Lr2SelectNavigationController::setLr2ScrollUp(int value)
{
    if (lr2ScrollUpValue == value) {
        return;
    }
    lr2ScrollUpValue = value;
    emit lr2ScrollUpChanged();
}

int
Lr2SelectNavigationController::lr2ScrollDown() const
{
    return lr2ScrollDownValue;
}
void
Lr2SelectNavigationController::setLr2ScrollDown(int value)
{
    if (lr2ScrollDownValue == value) {
        return;
    }
    lr2ScrollDownValue = value;
    emit lr2ScrollDownChanged();
}

bool
Lr2SelectNavigationController::refreshFocusedState()
{
    const int focusedIndex = logicalCountValue > 0 ? currentIndexValue : 0;
    if (!focusedStateDirty && cachedFocusedStateIndex == focusedIndex &&
        cachedFocusedStateRankingMode == rankingModeValue) {
        return false;
    }

    cachedFocusedStateIndex = focusedIndex;
    cachedFocusedStateRankingMode = rankingModeValue;
    focusedStateDirty = false;

    focusedStateRefreshResult = false;
    emit focusedStateRefreshRequested();
    if (focusedStateRefreshResult) {
        emit focusedStateChanged();
        return true;
    }
    return false;
}

bool
Lr2SelectNavigationController::touchSelection()
{
    refreshFocusedState();
    if (suppressNextSelectionSoundValue) {
        setSuppressNextSelectionSound(false);
    } else {
        emitEntryChangeSoundsRequested(1);
    }
    return true;
}

void
Lr2SelectNavigationController::invalidateFocusedState()
{
    focusedStateDirty = true;
}

bool
Lr2SelectNavigationController::commitLogicalSelection(int index)
{
    if (logicalCountValue == 0) {
        return false;
    }

    const int normalized = normalizeIndex(index);
    setTargetIndex(normalized);
    if (currentIndexValue == normalized) {
        return false;
    }
    setCurrentIndex(normalized);
    touchSelection();
    return true;
}

bool
Lr2SelectNavigationController::syncCurrentToVisual(int cursorBaseIndex)
{
    Lr2SelectVisualState* visualState = visualStateValue.data();
    if ((visualState == nullptr) || logicalCountValue == 0) {
        return false;
    }

    const int baseIndex =
      cursorBaseIndex >= 0 ? cursorBaseIndex : visualState->cursorBaseIndex();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const int nextIndex =
      (visualMoveActive() || static_cast<qreal>(now) < currentBarMoveEndMs)
        ? normalizeIndex(targetIndexValue)
        : normalizeIndex(baseIndex + selectedOffsetValue);
    if (currentIndexValue == nextIndex) {
        return false;
    }
    setCurrentIndex(nextIndex);
    setTargetIndex(nextIndex);
    touchSelection();
    return true;
}

void
Lr2SelectNavigationController::applyLr2ScrollDelta(qreal entries,
                                                   int durationMs,
                                                   qreal nowMs,
                                                   int currentFixed)
{
    Lr2SelectVisualState* visualState = visualStateValue.data();
    if ((visualState == nullptr) || logicalCountValue == 0 || entries == 0.0) {
        return;
    }

    if (nowMs < 0.0) {
        nowMs = static_cast<qreal>(QDateTime::currentMSecsSinceEpoch());
    }
    const int topbarFixed = currentFixed == std::numeric_limits<int>::min()
                              ? animatedTopbarFixed()
                              : currentFixed;
    setOldBarFixed(topbarFixed);

    const int roundedEntries = static_cast<int>(std::lround(entries));
    const int nextNowBarFixed =
      nowBarFixedValue + static_cast<int>(std::lround(entries * 1000.0));
    setNowBarFixed(nextNowBarFixed);
    setScrollDirection(entries < 0.0 ? lr2ScrollUpValue : lr2ScrollDownValue);

    const int nextIndex =
      normalizeIndex(static_cast<int>(std::lround(nextNowBarFixed / 1000.0)) +
                     selectedOffsetValue);
    setTargetIndex(nextIndex);
    emitEntryChangeSoundsRequested(std::abs(roundedEntries));
    setSuppressNextSelectionSound(true);
    const bool focusTouched = commitLogicalSelection(nextIndex);
    const bool selectionTouched = beginVisualMove(durationMs, nowMs);
    if (!selectionTouched && !focusTouched) {
        touchSelection();
    }
    setSuppressNextSelectionSound(false);
}

void
Lr2SelectNavigationController::scrollBy(qreal entries, int durationMs)
{
    if (logicalCountValue == 0 || entries == 0.0) {
        return;
    }
    const qreal now = static_cast<qreal>(QDateTime::currentMSecsSinceEpoch());
    const int duration = durationMs >= 0 ? durationMs : lr2SpeedFirstValue;
    applyLr2ScrollDelta(entries, duration, now, animatedTopbarFixed());
}

void
Lr2SelectNavigationController::scrollByKey(qreal entries, bool repeated)
{
    if (logicalCountValue == 0 || entries == 0.0) {
        return;
    }
    scrollBy(entries, repeated ? lr2SpeedNextValue : lr2SpeedFirstValue);
}

void
Lr2SelectNavigationController::decrementViewIndex(bool repeated)
{
    scrollByKey(-1, repeated);
}

void
Lr2SelectNavigationController::incrementViewIndex(bool repeated)
{
    scrollByKey(1, repeated);
}

void
Lr2SelectNavigationController::completeFocusedStateRefresh(bool refreshed)
{
    focusedStateRefreshResult = refreshed;
}

int
Lr2SelectNavigationController::normalizeIndex(int index) const
{
    return logicalCountValue > 0
             ? (index % logicalCountValue + logicalCountValue) %
                 logicalCountValue
             : 0;
}

int
Lr2SelectNavigationController::animatedTopbarFixed() const
{
    const Lr2SelectVisualState* visualState = visualStateValue.data();
    return (visualState != nullptr) ? visualState->rawFixed() : 0;
}

qreal
Lr2SelectNavigationController::nearestVisualIndex(int index, qreal anchor) const
{
    if (logicalCountValue == 0) {
        return 0.0;
    }
    qreal target = index;
    const qreal halfCount = logicalCountValue / 2.0;
    while (target - anchor > halfCount) {
        target -= logicalCountValue;
    }
    while (target - anchor < -halfCount) {
        target += logicalCountValue;
    }
    return target;
}

bool
Lr2SelectNavigationController::visualMoveActive() const
{
    const Lr2SelectVisualState* visualState = visualStateValue.data();
    return (visualState != nullptr) &&
           std::abs(nowBarFixedValue - visualState->rawFixed()) > 0;
}

void
Lr2SelectNavigationController::emitEntryChangeSoundsRequested(int count)
{
    if (count <= 0) {
        return;
    }
    emit entryChangeSoundsRequested(count);
}

bool
Lr2SelectNavigationController::beginVisualMove(int durationMs, qreal nowMs)
{
    Lr2SelectVisualState* visualState = visualStateValue.data();
    if (visualState == nullptr) {
        return false;
    }

    durationMs = std::max(1, durationMs);
    setBarMoveStartMs(nowMs);
    setBarMoveEndMs(nowMs + durationMs);

    setSuppressVisualIndexPublish(true);
    visualState->jumpTo(visualState->rawFixed() / 1000.0);
    const qreal nextTargetVisualIndex = nowBarFixedValue / 1000.0;
    setTargetVisualIndex(nextTargetVisualIndex);
    visualState->startAnimation(
      oldBarFixedValue / 1000.0, nextTargetVisualIndex, durationMs, nowMs);
    setSuppressVisualIndexPublish(false);
    return publishCursorBaseIndex(false);
}

bool
Lr2SelectNavigationController::publishCursorBaseIndex(bool force)
{
    Lr2SelectVisualState* visualState = visualStateValue.data();
    if ((visualState == nullptr) || !updatesActiveValue ||
        suppressVisualIndexPublishValue) {
        return false;
    }
    const int cursorBaseIndex = visualState->cursorBaseIndex();
    if (force || lastSyncedCursorBaseIndexValue != cursorBaseIndex) {
        setLastSyncedCursorBaseIndex(cursorBaseIndex);
        return syncCurrentToVisual(cursorBaseIndex);
    }
    return false;
}

void
Lr2SelectNavigationController::connectVisualStateSignals()
{
    Lr2SelectVisualState* visualState = visualStateValue.data();
    if (visualState == nullptr) {
        return;
    }

    visualCursorConnection =
      connect(visualState,
              &Lr2SelectVisualState::cursorBaseIndexChanged,
              this,
              [this]() { publishCursorBaseIndex(false); });
    visualAnimationConnection = connect(
      visualState, &Lr2SelectVisualState::animationFinished, this, [this]() {
          publishCursorBaseIndex(false);
      });
}
} // namespace qml::lr2
