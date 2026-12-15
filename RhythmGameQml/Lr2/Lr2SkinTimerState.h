#pragma once

#include "Lr2SkinClock.h"

#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QHash>
#include <QSet>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <array>

namespace qml::lr2 {
class Lr2GameplayFrameState;

class Lr2SkinTimerState : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(qml::lr2::Lr2SkinClock* clock READ clock WRITE setClock NOTIFY
                 clockChanged)
    Q_PROPERTY(bool selectVisualMoveActive READ selectVisualMoveActive WRITE
                 setSelectVisualMoveActive NOTIFY selectVisualMoveActiveChanged)
    Q_PROPERTY(
      bool selectScrollFixedPointDragging READ selectScrollFixedPointDragging
        WRITE setSelectScrollFixedPointDragging NOTIFY
          selectScrollFixedPointDraggingChanged)
    Q_PROPERTY(int selectScrollDirection READ selectScrollDirection WRITE
                 setSelectScrollDirection NOTIFY selectScrollDirectionChanged)
    Q_PROPERTY(int selectScrollUp READ selectScrollUp WRITE setSelectScrollUp
                 NOTIFY selectScrollUpChanged)
    Q_PROPERTY(int selectScrollDown READ selectScrollDown WRITE
                 setSelectScrollDown NOTIFY selectScrollDownChanged)
    Q_PROPERTY(int gameplayRhythmTimerSkinTime READ gameplayRhythmTimerSkinTime
                 WRITE setGameplayRhythmTimerSkinTime NOTIFY
                   gameplayRhythmTimerSkinTimeChanged)
    Q_PROPERTY(qml::lr2::Lr2GameplayFrameState* gameplayFrameState READ
                 gameplayFrameState WRITE setGameplayFrameState NOTIFY
                   gameplayFrameStateChanged)
    Q_PROPERTY(
      QVariant selectHeldButtonTimerStarts READ selectHeldButtonTimerStarts
        WRITE setSelectHeldButtonTimerStarts NOTIFY
          selectHeldButtonTimerStartsChanged)
    Q_PROPERTY(QString screenKey READ screenKey WRITE setScreenKey NOTIFY
                 screenKeyChanged)
    Q_PROPERTY(bool gameplayScreen READ isGameplayScreen WRITE setGameplayScreen
                 NOTIFY gameplayScreenChanged)
    Q_PROPERTY(bool resultScreen READ isResultScreen WRITE setResultScreen
                 NOTIFY resultScreenChanged)
    Q_PROPERTY(bool acceptsInput READ acceptsInput WRITE setAcceptsInput NOTIFY
                 acceptsInputChanged)
    Q_PROPERTY(int startInput READ startInput WRITE setStartInput NOTIFY
                 startInputChanged)
    Q_PROPERTY(int globalSkinTime READ globalSkinTime WRITE setGlobalSkinTime
                 NOTIFY globalSkinTimeChanged)
    Q_PROPERTY(int renderSkinTime READ renderSkinTime WRITE setRenderSkinTime
                 NOTIFY renderSkinTimeChanged)
    Q_PROPERTY(int selectSourceSkinTime READ selectSourceSkinTime WRITE
                 setSelectSourceSkinTime NOTIFY selectSourceSkinTimeChanged)
    Q_PROPERTY(int selectLiveSkinTime READ selectLiveSkinTime WRITE
                 setSelectLiveSkinTime NOTIFY selectLiveSkinTimeChanged)
    Q_PROPERTY(int selectInfoElapsed READ selectInfoElapsed WRITE
                 setSelectInfoElapsed NOTIFY selectInfoElapsedChanged)
    Q_PROPERTY(
      int selectScrollStartSkinTime READ selectScrollStartSkinTime WRITE
        setSelectScrollStartSkinTime NOTIFY selectScrollStartSkinTimeChanged)
    Q_PROPERTY(int selectNoScrollStartSkinTime READ selectNoScrollStartSkinTime
                 WRITE setSelectNoScrollStartSkinTime NOTIFY
                   selectNoScrollStartSkinTimeChanged)
    Q_PROPERTY(
      int selectDatabaseLoadedSkinTime READ selectDatabaseLoadedSkinTime WRITE
        setSelectDatabaseLoadedSkinTime NOTIFY
          selectDatabaseLoadedSkinTimeChanged)
    Q_PROPERTY(int selectPanel READ selectPanel WRITE setSelectPanel NOTIFY
                 selectPanelChanged)
    Q_PROPERTY(
      int selectPanelStartSkinTime READ selectPanelStartSkinTime WRITE
        setSelectPanelStartSkinTime NOTIFY selectPanelStartSkinTimeChanged)
    Q_PROPERTY(int selectPanelClosing READ selectPanelClosing WRITE
                 setSelectPanelClosing NOTIFY selectPanelClosingChanged)
    Q_PROPERTY(
      int selectPanelCloseStartSkinTime READ selectPanelCloseStartSkinTime WRITE
        setSelectPanelCloseStartSkinTime NOTIFY
          selectPanelCloseStartSkinTimeChanged)
    Q_PROPERTY(int selectPanelHoldTime READ selectPanelHoldTime WRITE
                 setSelectPanelHoldTime NOTIFY selectPanelHoldTimeChanged)
    Q_PROPERTY(int lr2ReadmeMode READ lr2ReadmeMode WRITE setLr2ReadmeMode
                 NOTIFY lr2ReadmeModeChanged)
    Q_PROPERTY(int lr2ReadmeElapsed READ lr2ReadmeElapsed WRITE
                 setLr2ReadmeElapsed NOTIFY lr2ReadmeElapsedChanged)
    Q_PROPERTY(
      int lr2RankingTransitionPhase READ lr2RankingTransitionPhase WRITE
        setLr2RankingTransitionPhase NOTIFY lr2RankingTransitionPhaseChanged)
    Q_PROPERTY(int lr2RankingTransitionElapsed READ lr2RankingTransitionElapsed
                 WRITE setLr2RankingTransitionElapsed NOTIFY
                   lr2RankingTransitionElapsedChanged)
    Q_PROPERTY(int resultTimer151SkinTime READ resultTimer151SkinTime WRITE
                 setResultTimer151SkinTime NOTIFY resultTimer151SkinTimeChanged)
    Q_PROPERTY(int resultTimer152SkinTime READ resultTimer152SkinTime WRITE
                 setResultTimer152SkinTime NOTIFY resultTimer152SkinTimeChanged)
    Q_PROPERTY(
      int resultGraphStartSkinTime READ resultGraphStartSkinTime WRITE
        setResultGraphStartSkinTime NOTIFY resultGraphStartSkinTimeChanged)
    Q_PROPERTY(int resultGraphEndSkinTime READ resultGraphEndSkinTime WRITE
                 setResultGraphEndSkinTime NOTIFY resultGraphEndSkinTimeChanged)

  public:
    explicit Lr2SkinTimerState(QObject* parent = nullptr);

    Lr2SkinClock* clock() const;
    void setClock(Lr2SkinClock* clock);

    bool selectVisualMoveActive() const;
    void setSelectVisualMoveActive(bool active);

    bool selectScrollFixedPointDragging() const;
    void setSelectScrollFixedPointDragging(bool dragging);

    int selectScrollDirection() const;
    void setSelectScrollDirection(int direction);

    int selectScrollUp() const;
    void setSelectScrollUp(int value);

    int selectScrollDown() const;
    void setSelectScrollDown(int value);

    int gameplayRhythmTimerSkinTime() const;
    void setGameplayRhythmTimerSkinTime(int skinTime);
    Lr2GameplayFrameState* gameplayFrameState() const;
    void setGameplayFrameState(Lr2GameplayFrameState* state);

    QVariant selectHeldButtonTimerStarts() const;
    void setSelectHeldButtonTimerStarts(const QVariant& values);

    QString screenKey() const;
    void setScreenKey(const QString& value);

    bool isGameplayScreen() const;
    void setGameplayScreen(bool value);

    bool isResultScreen() const;
    void setResultScreen(bool value);

    bool acceptsInput() const;
    void setAcceptsInput(bool value);

    int startInput() const;
    void setStartInput(int value);

    int globalSkinTime() const;
    void setGlobalSkinTime(int value);

    int renderSkinTime() const;
    void setRenderSkinTime(int value);

    int selectSourceSkinTime() const;
    void setSelectSourceSkinTime(int value);

    int selectLiveSkinTime() const;
    void setSelectLiveSkinTime(int value);

    int selectInfoElapsed() const;
    void setSelectInfoElapsed(int value);

    int selectScrollStartSkinTime() const;
    void setSelectScrollStartSkinTime(int value);

    int selectNoScrollStartSkinTime() const;
    void setSelectNoScrollStartSkinTime(int value);

    int selectDatabaseLoadedSkinTime() const;
    void setSelectDatabaseLoadedSkinTime(int value);

    int selectPanel() const;
    void setSelectPanel(int value);

    int selectPanelStartSkinTime() const;
    void setSelectPanelStartSkinTime(int value);

    int selectPanelClosing() const;
    void setSelectPanelClosing(int value);

    int selectPanelCloseStartSkinTime() const;
    void setSelectPanelCloseStartSkinTime(int value);

    int selectPanelHoldTime() const;
    void setSelectPanelHoldTime(int value);

    int lr2ReadmeMode() const;
    void setLr2ReadmeMode(int value);

    int lr2ReadmeElapsed() const;
    void setLr2ReadmeElapsed(int value);

    int lr2RankingTransitionPhase() const;
    void setLr2RankingTransitionPhase(int value);

    int lr2RankingTransitionElapsed() const;
    void setLr2RankingTransitionElapsed(int value);

    int resultTimer151SkinTime() const;
    void setResultTimer151SkinTime(int value);

    int resultTimer152SkinTime() const;
    void setResultTimer152SkinTime(int value);

    int resultGraphStartSkinTime() const;
    void setResultGraphStartSkinTime(int value);

    int resultGraphEndSkinTime() const;
    void setResultGraphEndSkinTime(int value);

    Q_INVOKABLE int gameplayTimerFireTime(int timer) const;
    Q_INVOKABLE int resultTimerFireTime(int timer) const;
    Q_INVOKABLE int selectTimerFireTime(int timer,
                                        bool liveClock = false) const;
    Q_INVOKABLE bool selectTimerCanFire(int timer) const;
    Q_INVOKABLE bool skinTimerCanFire(int timer) const;
    Q_INVOKABLE int skinTimerFireTime(int timer, bool liveClock = false);
    Q_INVOKABLE bool isSelectHeldButtonTimer(int timer) const;
    Q_INVOKABLE bool setGameplayTimerValue(int timer, int skinTime);
    Q_INVOKABLE bool clearGameplayTimerValue(int timer);
    Q_INVOKABLE bool resetGameplayTimerValues();
    Q_INVOKABLE bool commitGameplayTimerChanges();
    QSet<int> takeCommittedGameplayTimerChanges(bool* fullRefresh = nullptr);

  public slots:
    void clearSelectTimerFireCache();
    void syncSelectInfoElapsedFromClock();

  signals:
    void clockChanged();
    void selectVisualMoveActiveChanged();
    void selectScrollFixedPointDraggingChanged();
    void selectScrollDirectionChanged();
    void selectScrollUpChanged();
    void selectScrollDownChanged();
    void gameplayRhythmTimerSkinTimeChanged();
    void gameplayFrameStateChanged();
    void selectHeldButtonTimerStartsChanged();
    void screenKeyChanged();
    void gameplayScreenChanged();
    void resultScreenChanged();
    void acceptsInputChanged();
    void startInputChanged();
    void globalSkinTimeChanged();
    void renderSkinTimeChanged();
    void selectSourceSkinTimeChanged();
    void selectLiveSkinTimeChanged();
    void selectInfoElapsedChanged();
    void selectScrollStartSkinTimeChanged();
    void selectNoScrollStartSkinTimeChanged();
    void selectDatabaseLoadedSkinTimeChanged();
    void selectPanelChanged();
    void selectPanelStartSkinTimeChanged();
    void selectPanelClosingChanged();
    void selectPanelCloseStartSkinTimeChanged();
    void selectPanelHoldTimeChanged();
    void lr2ReadmeModeChanged();
    void lr2ReadmeElapsedChanged();
    void lr2RankingTransitionPhaseChanged();
    void lr2RankingTransitionElapsedChanged();
    void resultTimer151SkinTimeChanged();
    void resultTimer152SkinTimeChanged();
    void resultGraphStartSkinTimeChanged();
    void resultGraphEndSkinTimeChanged();
    void gameplayTimerValuesCommitted();
    void timerFireTimesChanged();
    void selectInfoTimerFireTimesChanged();

  private:
    int selectTimerBaseTime(bool liveClock) const;
    int startInputTimerFireTime() const;
    int selectElapsedSince(int startSkinTime) const;
    bool canCacheSelectTimerFire(int timer) const;
    int cachedSelectTimerFireTime(int timer, bool liveClock);
    bool isSelectHeldButtonTimerId(int timer) const;
    int gameplayTimerValue(int timer) const;
    QHash<int, int> initialGameplayTimerValues() const;
    int selectTimerCacheFrame(bool liveClock) const;
    int cacheIndexForTimer(int timer, bool liveClock) const;
    void resetFrameCache(int cacheFrame) const;
    void notifyTimerFireTimesChanged();
    void notifySelectInfoTimerFireTimesChanged();
    void reconnectGameplayFrameState();
    bool setInt(int& field, int value);

    QPointer<Lr2SkinClock> clockValue;
    QMetaObject::Connection clockSelectInfoConnection;
    bool selectVisualMoveActiveValue = false;
    bool selectScrollFixedPointDraggingValue = false;
    int selectScrollDirectionValue = 0;
    int selectScrollUpValue = 1;
    int selectScrollDownValue = 2;
    int gameplayRhythmTimerSkinTimeValue = -1;
    QPointer<Lr2GameplayFrameState> gameplayFrameStateValue;
    QMetaObject::Connection gameplayFrameStateConnection;
    QMetaObject::Connection gameplayFrameStateDestroyedConnection;
    QHash<int, int> currentSelectHeldButtonTimerStarts;
    QString screenKeyValue;
    bool gameplayScreen = false;
    bool resultScreen = false;
    bool acceptsInputValue = false;
    int startInputValue = 0;
    int globalSkinTimeValue = 0;
    int renderSkinTimeValue = 0;
    int selectSourceSkinTimeValue = 0;
    int selectLiveSkinTimeValue = 0;
    int selectInfoElapsedValue = 0;
    int selectScrollStartSkinTimeValue = 0;
    int selectNoScrollStartSkinTimeValue = 0;
    int selectDatabaseLoadedSkinTimeValue = 0;
    int selectPanelValue = 0;
    int selectPanelStartSkinTimeValue = 0;
    int selectPanelClosingValue = 0;
    int selectPanelCloseStartSkinTimeValue = 0;
    int selectPanelHoldTimeValue = 0;
    int lr2ReadmeModeValue = 0;
    int lr2ReadmeElapsedValue = 0;
    int lr2RankingTransitionPhaseValue = 0;
    int lr2RankingTransitionElapsedValue = 0;
    int resultTimer151SkinTimeValue = -1;
    int resultTimer152SkinTimeValue = -1;
    int resultGraphStartSkinTimeValue = 0;
    int resultGraphEndSkinTimeValue = 0;
    QHash<int, int> gameplayTimerValues;
    bool gameplayTimerValuesDirty = false;
    bool pendingGameplayTimerFullRefresh = false;
    bool committedGameplayTimerFullRefresh = false;
    QSet<int> pendingGameplayTimerChanges;
    QSet<int> committedGameplayTimerChanges;
    int cacheEpoch = 0;
    mutable int cacheFrameValue = -1;
    mutable int cacheEpochSnapshot = -1;
    mutable std::array<int, 10> cacheValues{};
    mutable std::array<bool, 10> cacheValid{};
};
} // namespace qml::lr2
