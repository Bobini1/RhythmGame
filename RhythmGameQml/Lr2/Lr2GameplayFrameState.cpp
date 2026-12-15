#include "Lr2GameplayFrameState.h"

#include "gameplay/BmsLiveScore.h"
#include "gameplay/ChartRunner.h"
#include "gameplay/CourseRunner.h"
#include "gameplay/rules/BmsGauge.h"

#include <QSet>

#include <algorithm>
#include <cmath>
#include <utility>

namespace qml::lr2 {
using gameplay::ChartRunner;
using gameplay::CourseRunner;
using gameplay::Player;

Lr2GameplayFrameState::Lr2GameplayFrameState(QObject* parent)
  : QObject(parent)
{
}

QObject*
Lr2GameplayFrameState::chart() const
{
    return chartObject;
}

void
Lr2GameplayFrameState::setChart(QObject* chart)
{
    if (chartObject == chart) {
        return;
    }

    chartObject = chart;
    cacheChartObjects();
    emit chartChanged();

    if (!chartObject) {
        reset();
    }
}

qreal
Lr2GameplayFrameState::progressPosition() const
{
    return progressPositionValue;
}

qreal
Lr2GameplayFrameState::position1() const
{
    return position1Value;
}

qreal
Lr2GameplayFrameState::position2() const
{
    return position2Value;
}

qreal
Lr2GameplayFrameState::beatAt(int side, qint64 timestamp) const
{
    const auto* player = side == 2 && player2 ? player2.data() : player1.data();
    return (player != nullptr)
             ? player->beatPositionAt(std::chrono::nanoseconds(timestamp))
             : 0;
}

qreal
Lr2GameplayFrameState::positionAtRenderTime(int side) const
{
    Player* player =
      side == 2 ? (player2 ? player2.data()
                           : (useDoublePlayLanes ? player1.data() : nullptr))
                : player1.data();
    if (player == nullptr) {
        return 0.0;
    }
    if (player->hasSpeedChanges()) {
        // QML placed notes using this frame's SPEED sample. Keep translation
        // on that same sample instead of combining it with a later position.
        return side == 2 ? position2Value : position1Value;
    }
    if (const auto* activeChart = chartValue.data();
        activeChart != nullptr &&
        activeChart->getStatus() == ChartRunner::Running) {
        return player->positionAt(activeChart->currentOffsetFromStart());
    }
    return player->getPosition();
}

qreal
Lr2GameplayFrameState::gaugeValue1() const
{
    return gaugeValue1Value;
}

qreal
Lr2GameplayFrameState::gaugeValue2() const
{
    return gaugeValue2Value;
}

QString
Lr2GameplayFrameState::activeGaugeName1() const
{
    return activeGaugeName1Value;
}

QString
Lr2GameplayFrameState::activeGaugeName2() const
{
    return activeGaugeName2Value;
}

int
Lr2GameplayFrameState::rhythmTimerSkinTime() const
{
    return rhythmTimerSkinTimeValue;
}

void
Lr2GameplayFrameState::refresh(int frameSkinTime)
{
    if (!chartObject) {
        reset();
        return;
    }

    if (!player1 && !player2) {
        cacheChartObjects();
    }

    Player* progressPlayer = player1;
    Player* lanePlayer1 = player1;
    Player* lanePlayer2 = player2
                            ? player2.data()
                            : (useDoublePlayLanes ? player1.data() : nullptr);
    const auto* activeChart = chartValue.data();
    const bool useLiveSample = activeChart != nullptr &&
                               activeChart->getStatus() == ChartRunner::Running;
    const auto liveOffset = useLiveSample
                              ? activeChart->currentOffsetFromStart()
                              : std::chrono::nanoseconds::zero();

    const qreal elapsed =
      (progressPlayer != nullptr)
        ? std::max<qreal>(0.0,
                          useLiveSample
                            ? static_cast<qreal>(liveOffset.count())
                            : static_cast<qreal>(progressPlayer->getElapsed()))
        : 0.0;
    const qreal length =
      (progressPlayer != nullptr)
        ? std::max<qreal>(0.0,
                          static_cast<qreal>(progressPlayer->getChartLength()))
        : 0.0;
    const qreal progress =
      length > 0.0 ? std::clamp(elapsed / length, 0.0, 1.0) : 0.0;
    if (lastProgressFrameSkinTime < 0 ||
        frameSkinTime < lastProgressFrameSkinTime ||
        frameSkinTime - lastProgressFrameSkinTime >= 16 || progress <= 0.0 ||
        progress >= 1.0) {
        lastProgressFrameSkinTime = frameSkinTime;
        setProgressPosition(progress);
    }

    setPosition1((lanePlayer1 != nullptr)
                   ? (useLiveSample ? lanePlayer1->positionAt(liveOffset)
                                    : lanePlayer1->getPosition())
                   : 0.0);
    setPosition2((lanePlayer2 != nullptr)
                   ? (useLiveSample ? lanePlayer2->positionAt(liveOffset)
                                    : lanePlayer2->getPosition())
                   : 0.0);
    const auto speed1 =
      (lanePlayer1 != nullptr)
        ? (useLiveSample ? lanePlayer1->speedMultiplierAt(liveOffset)
                         : lanePlayer1->getSpeedMultiplier())
        : 1.0;
    const auto speed2 =
      (lanePlayer2 != nullptr)
        ? (useLiveSample ? lanePlayer2->speedMultiplierAt(liveOffset)
                         : lanePlayer2->getSpeedMultiplier())
        : 1.0;
    if (speedMultiplier1Value != speed1 || speedMultiplier2Value != speed2) {
        speedMultiplier1Value = speed1;
        speedMultiplier2Value = speed2;
        emit speedMultipliersChanged();
    }
    Player* rhythmPlayer =
      (progressPlayer != nullptr) ? progressPlayer : player2.data();
    int rhythmTimer = -1;
    if (rhythmPlayer != nullptr) {
        const qreal beatPosition = useLiveSample
                                     ? rhythmPlayer->beatPositionAt(liveOffset)
                                     : rhythmPlayer->getBeatPosition();
        if (beatPosition > 0.0) {
            const qreal rhythm =
              (beatPosition - std::floor(beatPosition)) * 1000.0;
            rhythmTimer = std::max(
              0, static_cast<int>(std::llround(frameSkinTime - rhythm)));
        } else {
            const qreal bpm = std::max<qreal>(1.0, rhythmPlayer->getBpm());
            const qreal elapsedMs =
              std::max<qreal>(
                0.0,
                useLiveSample
                  ? static_cast<qreal>(liveOffset.count())
                  : static_cast<qreal>(rhythmPlayer->getElapsed())) /
              1000000.0;
            const qreal beatMs = 60000.0 / bpm;
            const qreal rhythm =
              beatMs > 0.0 ? std::fmod(elapsedMs, beatMs) * 1000.0 / beatMs
                           : 0.0;
            rhythmTimer = std::max(
              0, static_cast<int>(std::llround(frameSkinTime - rhythm)));
        }
    }
    setRhythmTimerSkinTime(rhythmTimer);
}

void
Lr2GameplayFrameState::reset()
{
    lastProgressFrameSkinTime = -1;
    setProgressPosition(0.0);
    setPosition1(0.0);
    setPosition2(0.0);
    speedMultiplier1Value = 1.0;
    speedMultiplier2Value = 1.0;
    emit speedMultipliersChanged();
    setGaugeState1({});
    setGaugeState2({});
    setRhythmTimerSkinTime(-1);
}

void
Lr2GameplayFrameState::cacheChartObjects()
{
    chartValue = qobject_cast<ChartRunner*>(chartObject);
    course = nullptr;
    if (auto* cachedChart = chartValue.data()) {
        player1 = cachedChart->getPlayer1();
        player2 = cachedChart->getPlayer2();
        useDoublePlayLanes = charts::isDp(cachedChart->getKeymode());
        reconnectGaugeSignals();
        return;
    }

    course = qobject_cast<CourseRunner*>(chartObject);
    if (auto* cachedCourse = course.data()) {
        player1 = cachedCourse->getPlayer1();
        player2 = cachedCourse->getPlayer2();
        useDoublePlayLanes = charts::isDp(cachedCourse->getKeymode());
        reconnectGaugeSignals();
        return;
    }

    player1 = nullptr;
    player2 = nullptr;
    useDoublePlayLanes = false;
    reconnectGaugeSignals();
}

void
Lr2GameplayFrameState::reconnectGaugeSignals()
{
    for (const auto& connection : std::as_const(gaugeConnections)) {
        QObject::disconnect(connection);
    }
    gaugeConnections.clear();

    QSet<gameplay::rules::BmsGauge*> gauges;
    const Player* players[] = { player1.data(), player2.data() };
    for (const Player* player : players) {
        if ((player == nullptr) || (player->getScore() == nullptr)) {
            continue;
        }
        for (auto* gauge : player->getScore()->getGauges()) {
            if (gauge != nullptr) {
                gauges.insert(gauge);
            }
        }
    }
    for (auto* gauge : std::as_const(gauges)) {
        gaugeConnections.append(
          QObject::connect(gauge,
                           &gameplay::rules::BmsGauge::gaugeChanged,
                           this,
                           &Lr2GameplayFrameState::refreshGaugeStates));
    }
    refreshGaugeStates();
}

void
Lr2GameplayFrameState::refreshGaugeStates()
{
    Player* lanePlayer2 = player2
                            ? player2.data()
                            : (useDoublePlayLanes ? player1.data() : nullptr);
    setGaugeState1(activeGaugeForPlayer(player1));
    setGaugeState2(activeGaugeForPlayer(lanePlayer2));
}

Lr2GameplayFrameState::GaugeSnapshot
Lr2GameplayFrameState::activeGaugeForPlayer(const Player* player)
{
    if ((player == nullptr) || (player->getScore() == nullptr)) {
        return {};
    }

    const auto gauges = player->getScore()->getGauges();
    if (gauges.empty()) {
        return {};
    }

    const gameplay::rules::BmsGauge* selected = nullptr;
    for (const auto* gauge : gauges) {
        if (gauge == nullptr) {
            continue;
        }
        if (gauge->getGauge() > gauge->getThreshold() ||
            (gauge->getGaugeMax() == 120 &&
             gauge->getGauge() == gauge->getThreshold())) {
            selected = gauge;
            break;
        }
    }
    if (selected == nullptr) {
        selected = gauges.back();
    }
    return (selected != nullptr)
             ? GaugeSnapshot{ selected->getGauge(),
                              selected->getName().toUpper() }
             : GaugeSnapshot{};
}

void
Lr2GameplayFrameState::setProgressPosition(qreal value)
{
    if (sameReal(progressPositionValue, value)) {
        return;
    }
    progressPositionValue = value;
    emit progressPositionChanged();
}

void
Lr2GameplayFrameState::setPosition1(qreal value)
{
    if (sameReal(position1Value, value)) {
        return;
    }
    position1Value = value;
    emit position1Changed();
}

void
Lr2GameplayFrameState::setPosition2(qreal value)
{
    if (sameReal(position2Value, value)) {
        return;
    }
    position2Value = value;
    emit position2Changed();
}

void
Lr2GameplayFrameState::setGaugeValue1(qreal value)
{
    if (sameReal(gaugeValue1Value, value)) {
        return;
    }
    gaugeValue1Value = value;
    emit gaugeValue1Changed();
}

void
Lr2GameplayFrameState::setGaugeValue2(qreal value)
{
    if (sameReal(gaugeValue2Value, value)) {
        return;
    }
    gaugeValue2Value = value;
    emit gaugeValue2Changed();
}

void
Lr2GameplayFrameState::setActiveGaugeName1(const QString& value)
{
    if (activeGaugeName1Value == value) {
        return;
    }
    activeGaugeName1Value = value;
    emit activeGaugeName1Changed();
}

void
Lr2GameplayFrameState::setActiveGaugeName2(const QString& value)
{
    if (activeGaugeName2Value == value) {
        return;
    }
    activeGaugeName2Value = value;
    emit activeGaugeName2Changed();
}

void
Lr2GameplayFrameState::setGaugeState1(const GaugeSnapshot& state)
{
    setGaugeValue1(state.value);
    setActiveGaugeName1(state.name);
}

void
Lr2GameplayFrameState::setGaugeState2(const GaugeSnapshot& state)
{
    setGaugeValue2(state.value);
    setActiveGaugeName2(state.name);
}

void
Lr2GameplayFrameState::setRhythmTimerSkinTime(int value)
{
    if (rhythmTimerSkinTimeValue == value) {
        return;
    }
    rhythmTimerSkinTimeValue = value;
    emit rhythmTimerSkinTimeChanged();
}

bool
Lr2GameplayFrameState::sameReal(qreal lhs, qreal rhs)
{
    return std::abs(lhs - rhs) < 0.000001;
}
} // namespace qml::lr2
