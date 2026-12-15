#include "Lr2SkinTimerState.h"

#include "Lr2GameplayFrameState.h"

#include "Lr2SkinClock.h"

#include <QVariantMap>

#include <algorithm>
#include <cmath>

namespace qml::lr2 {
namespace {
int
toInt(const QVariant& value, int fallback = 0)
{
    if (!value.isValid() || value.isNull()) {
        return fallback;
    }
    bool ok = false;
    const int result = value.toInt(&ok);
    return ok ? result : fallback;
}

QHash<int, int>
timerHashFromVariant(const QVariant& source)
{
    QHash<int, int> result;
    if (!source.isValid() || source.isNull()) {
        return result;
    }

    const QVariantMap map = source.toMap();
    for (auto it = map.constBegin(); it != map.constEnd(); ++it) {
        bool ok = false;
        const int key = it.key().toInt(&ok);
        if (ok) {
            result.insert(key, toInt(it.value(), -1));
        }
    }
    return result;
}

QVariantMap
variantMapFromTimerHash(const QHash<int, int>& values)
{
    QVariantMap result;
    for (auto it = values.constBegin(); it != values.constEnd(); ++it) {
        result.insert(QString::number(it.key()), it.value());
    }
    return result;
}
}

Lr2SkinTimerState::Lr2SkinTimerState(QObject* parent)
  : QObject(parent)
{
    cacheValues.fill(-1);
    cacheValid.fill(false);
}

Lr2SkinClock*
Lr2SkinTimerState::clock() const
{
    return clockValue;
}
void
Lr2SkinTimerState::setClock(Lr2SkinClock* clock)
{
    if (clockValue == clock) {
        return;
    }
    if (clockSelectInfoConnection != nullptr) {
        disconnect(clockSelectInfoConnection);
    }

    clockValue = clock;
    if (clockValue) {
        clockSelectInfoConnection =
          connect(clockValue,
                  &Lr2SkinClock::selectInfoElapsedChanged,
                  this,
                  &Lr2SkinTimerState::syncSelectInfoElapsedFromClock);
        syncSelectInfoElapsedFromClock();
    } else {
        clockSelectInfoConnection = {};
    }
    emit clockChanged();
}

bool
Lr2SkinTimerState::selectVisualMoveActive() const
{
    return selectVisualMoveActiveValue;
}
void
Lr2SkinTimerState::setSelectVisualMoveActive(bool active)
{
    if (selectVisualMoveActiveValue == active) {
        return;
    }
    selectVisualMoveActiveValue = active;
    emit selectVisualMoveActiveChanged();
    clearSelectTimerFireCache();
}

bool
Lr2SkinTimerState::selectScrollFixedPointDragging() const
{
    return selectScrollFixedPointDraggingValue;
}
void
Lr2SkinTimerState::setSelectScrollFixedPointDragging(bool dragging)
{
    if (selectScrollFixedPointDraggingValue == dragging) {
        return;
    }
    selectScrollFixedPointDraggingValue = dragging;
    emit selectScrollFixedPointDraggingChanged();
    clearSelectTimerFireCache();
}

int
Lr2SkinTimerState::selectScrollDirection() const
{
    return selectScrollDirectionValue;
}
void
Lr2SkinTimerState::setSelectScrollDirection(int direction)
{
    if (selectScrollDirectionValue == direction) {
        return;
    }
    selectScrollDirectionValue = direction;
    emit selectScrollDirectionChanged();
    clearSelectTimerFireCache();
}

int
Lr2SkinTimerState::selectScrollUp() const
{
    return selectScrollUpValue;
}
void
Lr2SkinTimerState::setSelectScrollUp(int value)
{
    if (selectScrollUpValue == value) {
        return;
    }
    selectScrollUpValue = value;
    emit selectScrollUpChanged();
    clearSelectTimerFireCache();
}

int
Lr2SkinTimerState::selectScrollDown() const
{
    return selectScrollDownValue;
}
void
Lr2SkinTimerState::setSelectScrollDown(int value)
{
    if (selectScrollDownValue == value) {
        return;
    }
    selectScrollDownValue = value;
    emit selectScrollDownChanged();
    clearSelectTimerFireCache();
}

int
Lr2SkinTimerState::gameplayRhythmTimerSkinTime() const
{
    return gameplayRhythmTimerSkinTimeValue;
}
void
Lr2SkinTimerState::setGameplayRhythmTimerSkinTime(int skinTime)
{
    if (gameplayRhythmTimerSkinTimeValue == skinTime) {
        return;
    }
    gameplayRhythmTimerSkinTimeValue = skinTime;
    emit gameplayRhythmTimerSkinTimeChanged();
    notifyTimerFireTimesChanged();
}

Lr2GameplayFrameState*
Lr2SkinTimerState::gameplayFrameState() const
{
    return gameplayFrameStateValue;
}

void
Lr2SkinTimerState::setGameplayFrameState(Lr2GameplayFrameState* state)
{
    if (gameplayFrameStateValue == state) {
        return;
    }
    gameplayFrameStateValue = state;
    reconnectGameplayFrameState();
    emit gameplayFrameStateChanged();
    const auto* frame = gameplayFrameStateValue.data();
    setGameplayRhythmTimerSkinTime(
      frame != nullptr ? frame->rhythmTimerSkinTime() : -1);
}

void
Lr2SkinTimerState::reconnectGameplayFrameState()
{
    if (gameplayFrameStateConnection != nullptr) {
        disconnect(gameplayFrameStateConnection);
        gameplayFrameStateConnection = {};
    }
    if (gameplayFrameStateDestroyedConnection != nullptr) {
        disconnect(gameplayFrameStateDestroyedConnection);
        gameplayFrameStateDestroyedConnection = {};
    }
    if (!gameplayFrameStateValue) {
        return;
    }
    gameplayFrameStateConnection = connect(
      gameplayFrameStateValue,
      &Lr2GameplayFrameState::rhythmTimerSkinTimeChanged,
      this,
      [this] {
          if (const auto* frame = gameplayFrameStateValue.data()) {
              setGameplayRhythmTimerSkinTime(frame->rhythmTimerSkinTime());
          }
      });
    gameplayFrameStateDestroyedConnection =
      connect(gameplayFrameStateValue, &QObject::destroyed, this, [this] {
          gameplayFrameStateValue = nullptr;
          gameplayFrameStateConnection = {};
          gameplayFrameStateDestroyedConnection = {};
          emit gameplayFrameStateChanged();
          setGameplayRhythmTimerSkinTime(-1);
      });
}

QVariant
Lr2SkinTimerState::selectHeldButtonTimerStarts() const
{
    return variantMapFromTimerHash(currentSelectHeldButtonTimerStarts);
}
void
Lr2SkinTimerState::setSelectHeldButtonTimerStarts(const QVariant& values)
{
    const QHash<int, int> next = timerHashFromVariant(values);
    if (currentSelectHeldButtonTimerStarts == next) {
        return;
    }
    currentSelectHeldButtonTimerStarts = next;
    emit selectHeldButtonTimerStartsChanged();
    clearSelectTimerFireCache();
}

QString
Lr2SkinTimerState::screenKey() const
{
    return screenKeyValue;
}
void
Lr2SkinTimerState::setScreenKey(const QString& value)
{
    if (screenKeyValue == value) {
        return;
    }
    screenKeyValue = value;
    emit screenKeyChanged();
    clearSelectTimerFireCache();
}

bool
Lr2SkinTimerState::isGameplayScreen() const
{
    return gameplayScreen;
}
void
Lr2SkinTimerState::setGameplayScreen(bool value)
{
    if (gameplayScreen == value) {
        return;
    }
    gameplayScreen = value;
    emit gameplayScreenChanged();
    notifyTimerFireTimesChanged();
}

bool
Lr2SkinTimerState::isResultScreen() const
{
    return resultScreen;
}
void
Lr2SkinTimerState::setResultScreen(bool value)
{
    if (resultScreen == value) {
        return;
    }
    resultScreen = value;
    emit resultScreenChanged();
    notifyTimerFireTimesChanged();
}

bool
Lr2SkinTimerState::acceptsInput() const
{
    return acceptsInputValue;
}
void
Lr2SkinTimerState::setAcceptsInput(bool value)
{
    if (acceptsInputValue == value) {
        return;
    }
    acceptsInputValue = value;
    emit acceptsInputChanged();
    clearSelectTimerFireCache();
}

int
Lr2SkinTimerState::startInput() const
{
    return startInputValue;
}
void
Lr2SkinTimerState::setStartInput(int value)
{
    if (setInt(startInputValue, value)) {
        emit startInputChanged();
        notifyTimerFireTimesChanged();
    }
}

int
Lr2SkinTimerState::globalSkinTime() const
{
    return globalSkinTimeValue;
}
void
Lr2SkinTimerState::setGlobalSkinTime(int value)
{
    if (setInt(globalSkinTimeValue, value)) {
        emit globalSkinTimeChanged();
    }
}

int
Lr2SkinTimerState::renderSkinTime() const
{
    return renderSkinTimeValue;
}
void
Lr2SkinTimerState::setRenderSkinTime(int value)
{
    if (setInt(renderSkinTimeValue, value)) {
        emit renderSkinTimeChanged();
        if (resultScreen || screenKeyValue == QStringLiteral("select")) {
            notifyTimerFireTimesChanged();
        }
    }
}

int
Lr2SkinTimerState::selectSourceSkinTime() const
{
    return selectSourceSkinTimeValue;
}
void
Lr2SkinTimerState::setSelectSourceSkinTime(int value)
{
    if (setInt(selectSourceSkinTimeValue, value)) {
        emit selectSourceSkinTimeChanged();
    }
}

int
Lr2SkinTimerState::selectLiveSkinTime() const
{
    return selectLiveSkinTimeValue;
}
void
Lr2SkinTimerState::setSelectLiveSkinTime(int value)
{
    if (setInt(selectLiveSkinTimeValue, value)) {
        emit selectLiveSkinTimeChanged();
    }
}

int
Lr2SkinTimerState::selectInfoElapsed() const
{
    return selectInfoElapsedValue;
}
void
Lr2SkinTimerState::setSelectInfoElapsed(int value)
{
    if (setInt(selectInfoElapsedValue, value)) {
        emit selectInfoElapsedChanged();
        ++cacheEpoch;
        notifySelectInfoTimerFireTimesChanged();
    }
}

void
Lr2SkinTimerState::syncSelectInfoElapsedFromClock()
{
    if (const auto* clock = clockValue.data()) {
        setSelectInfoElapsed(clock->selectInfoElapsed());
    }
}

int
Lr2SkinTimerState::selectScrollStartSkinTime() const
{
    return selectScrollStartSkinTimeValue;
}
void
Lr2SkinTimerState::setSelectScrollStartSkinTime(int value)
{
    if (setInt(selectScrollStartSkinTimeValue, value)) {
        emit selectScrollStartSkinTimeChanged();
        clearSelectTimerFireCache();
    }
}

int
Lr2SkinTimerState::selectNoScrollStartSkinTime() const
{
    return selectNoScrollStartSkinTimeValue;
}
void
Lr2SkinTimerState::setSelectNoScrollStartSkinTime(int value)
{
    if (setInt(selectNoScrollStartSkinTimeValue, value)) {
        emit selectNoScrollStartSkinTimeChanged();
        clearSelectTimerFireCache();
    }
}

int
Lr2SkinTimerState::selectDatabaseLoadedSkinTime() const
{
    return selectDatabaseLoadedSkinTimeValue;
}
void
Lr2SkinTimerState::setSelectDatabaseLoadedSkinTime(int value)
{
    if (setInt(selectDatabaseLoadedSkinTimeValue, value)) {
        emit selectDatabaseLoadedSkinTimeChanged();
        clearSelectTimerFireCache();
    }
}

int
Lr2SkinTimerState::selectPanel() const
{
    return selectPanelValue;
}
void
Lr2SkinTimerState::setSelectPanel(int value)
{
    if (setInt(selectPanelValue, value)) {
        emit selectPanelChanged();
        clearSelectTimerFireCache();
    }
}

int
Lr2SkinTimerState::selectPanelStartSkinTime() const
{
    return selectPanelStartSkinTimeValue;
}
void
Lr2SkinTimerState::setSelectPanelStartSkinTime(int value)
{
    if (setInt(selectPanelStartSkinTimeValue, value)) {
        emit selectPanelStartSkinTimeChanged();
        clearSelectTimerFireCache();
    }
}

int
Lr2SkinTimerState::selectPanelClosing() const
{
    return selectPanelClosingValue;
}
void
Lr2SkinTimerState::setSelectPanelClosing(int value)
{
    if (setInt(selectPanelClosingValue, value)) {
        emit selectPanelClosingChanged();
        clearSelectTimerFireCache();
    }
}

int
Lr2SkinTimerState::selectPanelCloseStartSkinTime() const
{
    return selectPanelCloseStartSkinTimeValue;
}
void
Lr2SkinTimerState::setSelectPanelCloseStartSkinTime(int value)
{
    if (setInt(selectPanelCloseStartSkinTimeValue, value)) {
        emit selectPanelCloseStartSkinTimeChanged();
        clearSelectTimerFireCache();
    }
}

int
Lr2SkinTimerState::selectPanelHoldTime() const
{
    return selectPanelHoldTimeValue;
}
void
Lr2SkinTimerState::setSelectPanelHoldTime(int value)
{
    if (setInt(selectPanelHoldTimeValue, value)) {
        emit selectPanelHoldTimeChanged();
        clearSelectTimerFireCache();
    }
}

int
Lr2SkinTimerState::lr2ReadmeMode() const
{
    return lr2ReadmeModeValue;
}
void
Lr2SkinTimerState::setLr2ReadmeMode(int value)
{
    if (setInt(lr2ReadmeModeValue, value)) {
        emit lr2ReadmeModeChanged();
        clearSelectTimerFireCache();
    }
}

int
Lr2SkinTimerState::lr2ReadmeElapsed() const
{
    return lr2ReadmeElapsedValue;
}
void
Lr2SkinTimerState::setLr2ReadmeElapsed(int value)
{
    if (setInt(lr2ReadmeElapsedValue, value)) {
        emit lr2ReadmeElapsedChanged();
        clearSelectTimerFireCache();
    }
}

int
Lr2SkinTimerState::lr2RankingTransitionPhase() const
{
    return lr2RankingTransitionPhaseValue;
}
void
Lr2SkinTimerState::setLr2RankingTransitionPhase(int value)
{
    if (setInt(lr2RankingTransitionPhaseValue, value)) {
        emit lr2RankingTransitionPhaseChanged();
        clearSelectTimerFireCache();
    }
}

int
Lr2SkinTimerState::lr2RankingTransitionElapsed() const
{
    return lr2RankingTransitionElapsedValue;
}
void
Lr2SkinTimerState::setLr2RankingTransitionElapsed(int value)
{
    if (setInt(lr2RankingTransitionElapsedValue, value)) {
        emit lr2RankingTransitionElapsedChanged();
        clearSelectTimerFireCache();
    }
}

int
Lr2SkinTimerState::resultTimer151SkinTime() const
{
    return resultTimer151SkinTimeValue;
}
void
Lr2SkinTimerState::setResultTimer151SkinTime(int value)
{
    if (setInt(resultTimer151SkinTimeValue, value)) {
        emit resultTimer151SkinTimeChanged();
        notifyTimerFireTimesChanged();
    }
}

int
Lr2SkinTimerState::resultTimer152SkinTime() const
{
    return resultTimer152SkinTimeValue;
}
void
Lr2SkinTimerState::setResultTimer152SkinTime(int value)
{
    if (setInt(resultTimer152SkinTimeValue, value)) {
        emit resultTimer152SkinTimeChanged();
        notifyTimerFireTimesChanged();
    }
}

int
Lr2SkinTimerState::resultGraphStartSkinTime() const
{
    return resultGraphStartSkinTimeValue;
}
void
Lr2SkinTimerState::setResultGraphStartSkinTime(int value)
{
    if (setInt(resultGraphStartSkinTimeValue, value)) {
        emit resultGraphStartSkinTimeChanged();
        notifyTimerFireTimesChanged();
    }
}

int
Lr2SkinTimerState::resultGraphEndSkinTime() const
{
    return resultGraphEndSkinTimeValue;
}
void
Lr2SkinTimerState::setResultGraphEndSkinTime(int value)
{
    if (setInt(resultGraphEndSkinTimeValue, value)) {
        emit resultGraphEndSkinTimeChanged();
        notifyTimerFireTimesChanged();
    }
}

int
Lr2SkinTimerState::gameplayTimerFireTime(int timer) const
{
    if (timer == 1) {
        return startInputTimerFireTime();
    }
    if (timer == 140) {
        return gameplayRhythmTimerSkinTimeValue;
    }
    return gameplayTimerValue(timer);
}

int
Lr2SkinTimerState::resultTimerFireTime(int timer) const
{
    if (timer == 0) {
        return 0;
    }
    if (timer == 1) {
        return startInputTimerFireTime();
    }
    if (timer == 150) {
        return renderSkinTimeValue >= resultGraphStartSkinTimeValue
                 ? resultGraphStartSkinTimeValue
                 : -1;
    }
    if (timer == 151) {
        if (resultTimer151SkinTimeValue >= 0) {
            return resultTimer151SkinTimeValue;
        }
        return renderSkinTimeValue >= resultGraphEndSkinTimeValue
                 ? resultGraphEndSkinTimeValue
                 : -1;
    }
    if (timer == 152) {
        return resultTimer152SkinTimeValue >= 0 ? resultTimer152SkinTimeValue
                                                : -1;
    }
    return -1;
}

int
Lr2SkinTimerState::selectTimerFireTime(int timer, bool liveClock) const
{
    const int baseTime = selectTimerBaseTime(liveClock);
    if (timer == 0) {
        return 0;
    }
    if (timer == 1) {
        return startInputTimerFireTime();
    }
    if (timer == 171) {
        return selectDatabaseLoadedSkinTimeValue;
    }
    if (timer == 11) {
        return baseTime - selectInfoElapsedValue;
    }
    if (timer == 14 && acceptsInputValue) {
        return selectNoScrollStartSkinTimeValue;
    }

    if (selectVisualMoveActiveValue || selectScrollFixedPointDraggingValue) {
        if (timer == 10) {
            return selectScrollStartSkinTimeValue;
        }
        if (timer == 12 && selectScrollDirectionValue == selectScrollUpValue) {
            return selectScrollStartSkinTimeValue;
        }
        if (timer == 13 &&
            selectScrollDirectionValue == selectScrollDownValue) {
            return selectScrollStartSkinTimeValue;
        }
    }

    if (timer >= 21 && timer <= 29) {
        const int panel = timer - 20;
        return selectPanelValue == panel
                 ? baseTime - selectElapsedSince(selectPanelStartSkinTimeValue)
                 : -1;
    }
    if (timer >= 31 && timer <= 39) {
        const int panel = timer - 30;
        const int elapsed =
          selectElapsedSince(selectPanelCloseStartSkinTimeValue);
        return selectPanelClosingValue == panel &&
                   elapsed < selectPanelHoldTimeValue
                 ? baseTime - elapsed
                 : -1;
    }
    if (timer == 15 && lr2ReadmeModeValue == 1) {
        return baseTime - lr2ReadmeElapsedValue;
    }
    if (timer == 16 && lr2ReadmeModeValue == 2) {
        return baseTime - lr2ReadmeElapsedValue;
    }
    if (lr2RankingTransitionPhaseValue != 0 &&
        timer == lr2RankingTransitionPhaseValue) {
        return baseTime - lr2RankingTransitionElapsedValue;
    }
    if (!isSelectHeldButtonTimerId(timer)) {
        return -1;
    }
    const auto it = currentSelectHeldButtonTimerStarts.constFind(timer);
    if (it == currentSelectHeldButtonTimerStarts.constEnd()) {
        return -1;
    }
    const int liveStart = it.value();
    return liveClock ? liveStart
                     : renderSkinTimeValue -
                         std::max(0, selectLiveSkinTimeValue - liveStart);
}

bool
Lr2SkinTimerState::selectTimerCanFire(int timer) const
{
    if (timer == 0 || timer == 1 || timer == 10 || timer == 11 || timer == 12 ||
        timer == 13 || timer == 14 || timer == 15 || timer == 16 ||
        timer == 171 || timer == 175 || timer == 176) {
        return true;
    }
    if (timer >= 21 && timer <= 29) {
        return true;
    }
    if (timer >= 31 && timer <= 39) {
        return true;
    }
    return isSelectHeldButtonTimerId(timer);
}

bool
Lr2SkinTimerState::skinTimerCanFire(int timer) const
{
    if (timer == 0) {
        return true;
    }
    if (gameplayScreen) {
        return true;
    }
    if (resultScreen) {
        return timer == 1 || timer == 150 || timer == 151 || timer == 152;
    }
    if (screenKeyValue == QStringLiteral("decide")) {
        return timer == 1;
    }
    if (screenKeyValue == QStringLiteral("select")) {
        return selectTimerCanFire(timer);
    }
    return false;
}

int
Lr2SkinTimerState::skinTimerFireTime(int timer, bool liveClock)
{
    if (timer == 0) {
        return 0;
    }
    if (gameplayScreen) {
        return gameplayTimerFireTime(timer);
    }
    if (resultScreen) {
        return resultTimerFireTime(timer);
    }
    if (screenKeyValue == QStringLiteral("decide")) {
        return timer == 1 ? startInputTimerFireTime() : -1;
    }
    if (screenKeyValue == QStringLiteral("select")) {
        return canCacheSelectTimerFire(timer)
                 ? cachedSelectTimerFireTime(timer, liveClock)
                 : selectTimerFireTime(timer, liveClock);
    }
    return -1;
}

bool
Lr2SkinTimerState::isSelectHeldButtonTimer(int timer) const
{
    return isSelectHeldButtonTimerId(timer);
}

bool
Lr2SkinTimerState::setGameplayTimerValue(int timer, int skinTime)
{
    if (timer == 0 || skinTime < 0) {
        return false;
    }
    const auto it = gameplayTimerValues.constFind(timer);
    if (it != gameplayTimerValues.constEnd() && it.value() == skinTime) {
        return false;
    }
    gameplayTimerValues.insert(timer, skinTime);
    gameplayTimerValuesDirty = true;
    pendingGameplayTimerChanges.insert(timer);
    return true;
}

bool
Lr2SkinTimerState::clearGameplayTimerValue(int timer)
{
    if (timer == 0 || !gameplayTimerValues.contains(timer)) {
        return false;
    }
    gameplayTimerValues.remove(timer);
    gameplayTimerValuesDirty = true;
    pendingGameplayTimerChanges.insert(timer);
    return true;
}

bool
Lr2SkinTimerState::resetGameplayTimerValues()
{
    const QHash<int, int> next = initialGameplayTimerValues();
    if (gameplayTimerValues == next) {
        return false;
    }
    gameplayTimerValues = next;
    gameplayTimerValuesDirty = true;
    pendingGameplayTimerChanges.clear();
    pendingGameplayTimerFullRefresh = true;
    return commitGameplayTimerChanges();
}

bool
Lr2SkinTimerState::commitGameplayTimerChanges()
{
    if (!gameplayTimerValuesDirty) {
        return false;
    }
    committedGameplayTimerChanges = pendingGameplayTimerChanges;
    committedGameplayTimerFullRefresh = pendingGameplayTimerFullRefresh;
    pendingGameplayTimerChanges.clear();
    pendingGameplayTimerFullRefresh = false;
    gameplayTimerValuesDirty = false;
    emit gameplayTimerValuesCommitted();
    return true;
}

QSet<int>
Lr2SkinTimerState::takeCommittedGameplayTimerChanges(bool* fullRefresh)
{
    if (fullRefresh != nullptr) {
        *fullRefresh = committedGameplayTimerFullRefresh;
    }
    committedGameplayTimerFullRefresh = false;
    QSet<int> result = committedGameplayTimerChanges;
    committedGameplayTimerChanges.clear();
    return result;
}

void
Lr2SkinTimerState::clearSelectTimerFireCache()
{
    ++cacheEpoch;
    notifyTimerFireTimesChanged();
}

int
Lr2SkinTimerState::selectTimerBaseTime(bool liveClock) const
{
    return liveClock ? selectSourceSkinTimeValue : renderSkinTimeValue;
}

int
Lr2SkinTimerState::startInputTimerFireTime() const
{
    return acceptsInputValue ? std::min(renderSkinTimeValue, startInputValue)
                             : -1;
}

int
Lr2SkinTimerState::selectElapsedSince(int startSkinTime) const
{
    return std::max(0, selectLiveSkinTimeValue - startSkinTime);
}

bool
Lr2SkinTimerState::canCacheSelectTimerFire(int timer) const
{
    return timer == 10 || timer == 11 || timer == 12 || timer == 13 ||
           timer == 171;
}

int
Lr2SkinTimerState::cachedSelectTimerFireTime(int timer, bool liveClock)
{
    const int cacheFrame = selectTimerCacheFrame(liveClock);
    if (cacheFrameValue != cacheFrame || cacheEpochSnapshot != cacheEpoch) {
        resetFrameCache(cacheFrame);
    }
    const int cacheIndex = cacheIndexForTimer(timer, liveClock);
    if (cacheIndex < 0) {
        return selectTimerFireTime(timer, liveClock);
    }
    const auto index = static_cast<std::array<int, 10>::size_type>(cacheIndex);
    if (cacheValid[index]) {
        return cacheValues[index];
    }
    const int value = selectTimerFireTime(timer, liveClock);
    cacheValues[index] = value;
    cacheValid[index] = true;
    return value;
}

bool
Lr2SkinTimerState::isSelectHeldButtonTimerId(int timer) const
{
    return (timer >= 101 && timer <= 107) || (timer >= 111 && timer <= 117);
}

int
Lr2SkinTimerState::gameplayTimerValue(int timer) const
{
    const auto it = gameplayTimerValues.constFind(timer);
    return it == gameplayTimerValues.constEnd() ? -1 : it.value();
}

QHash<int, int>
Lr2SkinTimerState::initialGameplayTimerValues() const
{
    QHash<int, int> result;
    result.insert(0, 0);
    for (int timer = 120; timer <= 129; ++timer) {
        result.insert(timer, 0);
    }
    for (int timer = 130; timer <= 137; ++timer) {
        result.insert(timer, 0);
    }
    return result;
}

int
Lr2SkinTimerState::selectTimerCacheFrame(bool liveClock) const
{
    return liveClock ? selectSourceSkinTimeValue : renderSkinTimeValue;
}

int
Lr2SkinTimerState::cacheIndexForTimer(int timer, bool liveClock) const
{
    int timerOffset = -1;
    switch (timer) {
        case 10:
            timerOffset = 0;
            break;
        case 11:
            timerOffset = 1;
            break;
        case 12:
            timerOffset = 2;
            break;
        case 13:
            timerOffset = 3;
            break;
        case 171:
            timerOffset = 4;
            break;
        default:
            return -1;
    }
    return (liveClock ? 5 : 0) + timerOffset;
}

void
Lr2SkinTimerState::resetFrameCache(int cacheFrame) const
{
    cacheFrameValue = cacheFrame;
    cacheEpochSnapshot = cacheEpoch;
    cacheValid.fill(false);
}

void
Lr2SkinTimerState::notifyTimerFireTimesChanged()
{
    emit timerFireTimesChanged();
}

void
Lr2SkinTimerState::notifySelectInfoTimerFireTimesChanged()
{
    emit selectInfoTimerFireTimesChanged();
}

bool
Lr2SkinTimerState::setInt(int& field, int value)
{
    if (field == value) {
        return false;
    }
    field = value;
    return true;
}
} // namespace qml::lr2
