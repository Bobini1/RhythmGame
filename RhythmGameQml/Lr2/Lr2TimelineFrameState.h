#pragma once

#include "Lr2TimelineState.h"
#include "Lr2TimelineStateValue.h"

#include <QColor>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QVariant>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace qml::lr2 {
class Lr2SkinClock;
class Lr2SkinElementActiveOptionsState;
class Lr2GameplayFrameState;

class Lr2TimelineFrameState : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QVariantList dsts READ dsts WRITE setDsts NOTIFY dstsChanged)
    Q_PROPERTY(
      int skinTime READ skinTime WRITE setSkinTime NOTIFY skinTimeChanged)
    Q_PROPERTY(qml::lr2::Lr2SkinClock* skinClock READ skinClock WRITE
                 setSkinClock NOTIFY skinClockChanged)
    Q_PROPERTY(int skinClockMode READ skinClockMode WRITE setSkinClockMode
                 NOTIFY skinClockModeChanged)
    Q_PROPERTY(qml::lr2::Lr2SkinElementActiveOptionsState* activeOptionsState
                 READ activeOptionsState WRITE setActiveOptionsState NOTIFY
                   activeOptionsStateChanged)
    Q_PROPERTY(QVariant activeOptions READ activeOptions WRITE setActiveOptions
                 NOTIFY activeOptionsChanged)
    Q_PROPERTY(QVariant timers READ timers WRITE setTimers NOTIFY timersChanged)
    Q_PROPERTY(
      int timerFire READ timerFire WRITE setTimerFire NOTIFY timerFireChanged)
    Q_PROPERTY(qml::lr2::Lr2GameplayFrameState* gameplayFrameState READ
                 gameplayFrameState WRITE setGameplayFrameState NOTIFY
                   gameplayFrameStateChanged)
    Q_PROPERTY(bool useGameplayRhythmTimer READ useGameplayRhythmTimer WRITE
                 setUseGameplayRhythmTimer NOTIFY useGameplayRhythmTimerChanged)
    Q_PROPERTY(QVariant stateOverride READ stateOverride WRITE setStateOverride
                 NOTIFY stateOverrideChanged)
    Q_PROPERTY(
      qml::lr2::Lr2TimelineState* stateOverrideSource READ stateOverrideSource
        WRITE setStateOverrideSource NOTIFY stateOverrideSourceChanged)
    Q_PROPERTY(bool stateOverrideEnabled READ stateOverrideEnabled WRITE
                 setStateOverrideEnabled NOTIFY stateOverrideChanged)
    Q_PROPERTY(
      qml::lr2::Lr2TimelineStateValue stateOverrideValue READ stateOverrideValue
        WRITE setStateOverrideValue NOTIFY stateOverrideChanged)
    Q_PROPERTY(bool forceHidden READ forceHidden WRITE setForceHidden NOTIFY
                 forceHiddenChanged)
    Q_PROPERTY(bool sliderTranslationEnabled READ sliderTranslationEnabled WRITE
                 setSliderTranslationEnabled NOTIFY sliderTranslationChanged)
    Q_PROPERTY(qreal sliderPosition READ sliderPosition WRITE setSliderPosition
                 NOTIFY sliderTranslationChanged)
    Q_PROPERTY(int sliderRange READ sliderRange WRITE setSliderRange NOTIFY
                 sliderTranslationChanged)
    Q_PROPERTY(int sliderDirection READ sliderDirection WRITE setSliderDirection
                 NOTIFY sliderTranslationChanged)
    Q_PROPERTY(bool dstOffsetsEnabled READ dstOffsetsEnabled WRITE
                 setDstOffsetsEnabled NOTIFY dstOffsetsChanged)
    Q_PROPERTY(qreal dstOffsetLiftY READ dstOffsetLiftY WRITE setDstOffsetLiftY
                 NOTIFY dstOffsetsChanged)
    Q_PROPERTY(qreal dstOffsetLaneCoverY READ dstOffsetLaneCoverY WRITE
                 setDstOffsetLaneCoverY NOTIFY dstOffsetsChanged)
    Q_PROPERTY(qreal dstOffsetHiddenY READ dstOffsetHiddenY WRITE
                 setDstOffsetHiddenY NOTIFY dstOffsetsChanged)
    Q_PROPERTY(qreal dstOffsetHiddenA READ dstOffsetHiddenA WRITE
                 setDstOffsetHiddenA NOTIFY dstOffsetsChanged)
    Q_PROPERTY(bool colorKeyEnabled READ colorKeyEnabled WRITE
                 setColorKeyEnabled NOTIFY colorKeyEnabledChanged)
    Q_PROPERTY(bool supportsInvertedBlend READ supportsInvertedBlend WRITE
                 setSupportsInvertedBlend NOTIFY supportsInvertedBlendChanged)
    Q_PROPERTY(
      bool canUseStaticState READ canUseStaticState NOTIFY staticStateChanged)
    Q_PROPERTY(qml::lr2::Lr2TimelineStateValue staticState READ staticState
                 NOTIFY staticStateChanged)
    Q_PROPERTY(
      QVariant timelineTimers READ timelineTimers NOTIFY timelineTimersChanged)
    Q_PROPERTY(qml::lr2::Lr2TimelineStateValue directState READ directState
                 NOTIFY directStateChanged)
    Q_PROPERTY(
      bool hasDirectState READ hasDirectState NOTIFY directStateChanged)
    Q_PROPERTY(bool hasTimelineState READ hasTimelineState NOTIFY
                 hasTimelineStateChanged)
    Q_PROPERTY(qml::lr2::Lr2TimelineStateValue state READ state NOTIFY
                 directStateChanged)
    Q_PROPERTY(bool hasState READ hasState NOTIFY hasStateChanged)
    Q_PROPERTY(bool renderable READ isRenderable NOTIFY renderableChanged)
    Q_PROPERTY(qreal x READ x NOTIFY geometryChanged)
    Q_PROPERTY(qreal y READ y NOTIFY geometryChanged)
    Q_PROPERTY(qreal w READ w NOTIFY geometryChanged)
    Q_PROPERTY(qreal h READ h NOTIFY geometryChanged)
    Q_PROPERTY(qreal a READ a NOTIFY alphaChanged)
    Q_PROPERTY(qreal r READ r NOTIFY colorChanged)
    Q_PROPERTY(qreal g READ g NOTIFY colorChanged)
    Q_PROPERTY(qreal b READ b NOTIFY colorChanged)
    Q_PROPERTY(qreal angle READ angle NOTIFY geometryChanged)
    Q_PROPERTY(int center READ center NOTIFY geometryChanged)
    Q_PROPERTY(int blend READ blend NOTIFY blendChanged)
    Q_PROPERTY(int filter READ filter NOTIFY filterChanged)
    Q_PROPERTY(int op4 READ op4 NOTIFY op4Changed)
    Q_PROPERTY(int rawBlendMode READ rawBlendMode NOTIFY blendChanged)
    Q_PROPERTY(int blendMode READ blendMode NOTIFY blendChanged)
    Q_PROPERTY(qreal tintR READ tintR NOTIFY colorChanged)
    Q_PROPERTY(qreal tintG READ tintG NOTIFY colorChanged)
    Q_PROPERTY(qreal tintB READ tintB NOTIFY colorChanged)
    Q_PROPERTY(bool hasColorTint READ hasColorTint NOTIFY colorChanged)
    Q_PROPERTY(QColor tintColor READ tintColor NOTIFY colorChanged)
    Q_PROPERTY(qreal opacity READ opacity NOTIFY alphaChanged)
    Q_PROPERTY(
      qml::lr2::Lr2TimelineState* timelineState READ timelineState CONSTANT)

  public:
    explicit Lr2TimelineFrameState(QObject* parent = nullptr);

    QVariantList dsts() const;
    void setDsts(const QVariantList& dsts);
    int skinTime() const;
    void setSkinTime(int skinTime);
    Lr2SkinClock* skinClock() const;
    void setSkinClock(Lr2SkinClock* skinClock);
    int skinClockMode() const;
    void setSkinClockMode(int skinClockMode);
    Lr2SkinElementActiveOptionsState* activeOptionsState() const;
    void setActiveOptionsState(
      Lr2SkinElementActiveOptionsState* activeOptionsState);
    QVariant activeOptions() const;
    void setActiveOptions(const QVariant& activeOptions);
    QVariant timers() const;
    void setTimers(const QVariant& timers);
    int timerFire() const;
    void setTimerFire(int timerFire);
    Lr2GameplayFrameState* gameplayFrameState() const;
    void setGameplayFrameState(Lr2GameplayFrameState* state);
    bool useGameplayRhythmTimer() const;
    void setUseGameplayRhythmTimer(bool enabled);
    QVariant stateOverride() const;
    void setStateOverride(const QVariant& stateOverride);
    Lr2TimelineState* stateOverrideSource() const;
    void setStateOverrideSource(Lr2TimelineState* source);
    bool stateOverrideEnabled() const;
    void setStateOverrideEnabled(bool enabled);
    Lr2TimelineStateValue stateOverrideValue() const;
    void setStateOverrideValue(const Lr2TimelineStateValue& stateOverride);
    bool forceHidden() const;
    void setForceHidden(bool forceHidden);
    bool sliderTranslationEnabled() const;
    void setSliderTranslationEnabled(bool enabled);
    qreal sliderPosition() const;
    void setSliderPosition(qreal position);
    int sliderRange() const;
    void setSliderRange(int range);
    int sliderDirection() const;
    void setSliderDirection(int direction);
    bool dstOffsetsEnabled() const;
    void setDstOffsetsEnabled(bool enabled);
    qreal dstOffsetLiftY() const;
    void setDstOffsetLiftY(qreal value);
    qreal dstOffsetLaneCoverY() const;
    void setDstOffsetLaneCoverY(qreal value);
    qreal dstOffsetHiddenY() const;
    void setDstOffsetHiddenY(qreal value);
    qreal dstOffsetHiddenA() const;
    void setDstOffsetHiddenA(qreal value);
    bool colorKeyEnabled() const;
    void setColorKeyEnabled(bool enabled);
    bool supportsInvertedBlend() const;
    void setSupportsInvertedBlend(bool supported);

    bool canUseStaticState() const;
    Lr2TimelineStateValue staticState() const;
    QVariant timelineTimers() const;
    Lr2TimelineStateValue directState() const;
    bool hasDirectState() const;
    bool hasTimelineState() const;
    Lr2TimelineStateValue state() const;
    bool hasState() const;
    bool isRenderable() const;
    qreal x() const;
    qreal y() const;
    qreal w() const;
    qreal h() const;
    qreal a() const;
    qreal r() const;
    qreal g() const;
    qreal b() const;
    qreal angle() const;
    int center() const;
    int blend() const;
    int filter() const;
    int op4() const;
    int rawBlendMode() const;
    int blendMode() const;
    qreal tintR() const;
    qreal tintG() const;
    qreal tintB() const;
    bool hasColorTint() const;
    QColor tintColor() const;
    qreal opacity() const;
    Lr2TimelineState* timelineState();

  signals:
    void dstsChanged();
    void skinTimeChanged();
    void skinClockChanged();
    void skinClockModeChanged();
    void activeOptionsStateChanged();
    void activeOptionsChanged();
    void timersChanged();
    void timerFireChanged();
    void gameplayFrameStateChanged();
    void useGameplayRhythmTimerChanged();
    void stateOverrideChanged();
    void stateOverrideSourceChanged();
    void forceHiddenChanged();
    void sliderTranslationChanged();
    void dstOffsetsChanged();
    void colorKeyEnabledChanged();
    void supportsInvertedBlendChanged();
    void staticStateChanged();
    void timelineTimersChanged();
    void directStateChanged();
    void hasTimelineStateChanged();
    void hasStateChanged();
    void renderableChanged();
    void geometryChanged();
    void alphaChanged();
    void colorChanged();
    void blendChanged();
    void filterChanged();
    void op4Changed();

  private:
    struct StateFields
    {
        qreal x = 0.0;
        qreal y = 0.0;
        qreal w = 0.0;
        qreal h = 0.0;
        qreal a = 255.0;
        qreal r = 255.0;
        qreal g = 255.0;
        qreal b = 255.0;
        qreal angle = 0.0;
        int center = 0;
        int blend = 0;
        int filter = 0;
        int op4 = 0;
    };

    static bool sameReal(qreal left, qreal right);
    static bool sameStateValue(const Lr2TimelineStateValue& left,
                               const Lr2TimelineStateValue& right);
    static StateFields fieldsFromState(const Lr2TimelineStateValue& state);
    static qreal clampedTint(qreal value);

    void refreshEffectiveStateOverride();
    void updateTimelineConfiguration();
    void updateTimelineTimers();
    void reconnectGameplayFrameState();
    void updateEffectiveTimerFire();
    int effectiveTimerFire() const;
    int normalizedBlendMode(int rawBlendMode) const;

  private slots:
    void updateFrame();

  private:
    Lr2TimelineState timeline;
    QVariantList currentDsts;
    int skinTimeValue = 0;
    Lr2SkinClock* skinClockValue = nullptr;
    int skinClockModeValue = 0;
    Lr2SkinElementActiveOptionsState* activeOptionsStateValue = nullptr;
    QVariant currentActiveOptions = QVariantList{};
    QVariant currentTimers = QVariantMap{ { QStringLiteral("0"), 0 } };
    int timerFireValue = -2147483648;
    QPointer<Lr2GameplayFrameState> gameplayFrameStateValue;
    QMetaObject::Connection gameplayFrameStateConnection;
    QMetaObject::Connection gameplayFrameStateDestroyedConnection;
    bool useGameplayRhythmTimerValue = false;
    bool directStateOverrideEnabled = false;
    Lr2TimelineStateValue directStateOverrideValue;
    QPointer<Lr2TimelineState> stateOverrideSourceValue;
    QMetaObject::Connection stateOverrideSourceConnection;
    bool stateOverrideEnabledValue = false;
    Lr2TimelineStateValue currentStateOverrideValue;
    bool forceHiddenValue = false;
    bool sliderTranslationEnabledValue = false;
    qreal sliderPositionValue = 0.0;
    int sliderRangeValue = 0;
    int sliderDirectionValue = 0;
    bool dstOffsetsEnabledValue = false;
    qreal dstOffsetLiftYValue = 0.0;
    qreal dstOffsetLaneCoverYValue = 0.0;
    qreal dstOffsetHiddenYValue = 0.0;
    qreal dstOffsetHiddenAValue = 0.0;
    bool colorKeyEnabledValue = false;
    bool supportsInvertedBlendValue = true;

    bool canUseStaticStateValue = false;
    bool staticStateValid = false;
    Lr2TimelineStateValue staticStateValue;
    QVariant currentTimelineTimers;
    Lr2TimelineStateValue directStateValue;
    bool hasDirectStateValue = false;
    bool hasTimelineStateValue = false;
    bool hasStateValue = false;
    bool renderable = false;
    StateFields currentFields;
    int rawBlendModeValue = 1;
    int blendModeValue = 1;
    qreal tintRValue = 1.0;
    qreal tintGValue = 1.0;
    qreal tintBValue = 1.0;
    bool hasColorTintValue = false;
    QColor tintColorValue = QColor::fromRgbF(1.0, 1.0, 1.0, 1.0);
    qreal opacityValue = 0.0;
};
} // namespace qml::lr2
