//
// Created by PC on 21/06/2025.
//

#include "CourseRunner.h"
#include <QScopedValueRollback>
#include <ranges>
#include <spdlog/spdlog.h>
namespace gameplay {
CoursePlayer::CoursePlayer(QString initialGuid, QObject* parent)
  : QObject(parent)
  , guid(std::move(initialGuid))
{
}
QString
CoursePlayer::getGuid() const
{
    return guid;
}
int
CoursePlayer::getCombo() const
{
    return combo;
}
int
CoursePlayer::getMaxCombo() const
{
    return maxCombo;
}
void
CoursePlayer::setCombo(int newCombo)
{
    if (combo != newCombo) {
        combo = newCombo;
        emit comboChanged();
        if (combo > maxCombo) {
            maxCombo = combo;
            emit maxComboChanged();
        }
    }
}
void
CourseRunner::onStatusChanged()
{
    status = currentChart->getStatus();
    emit statusChanged();
}
void
CourseRunner::connectChart()
{
    connect(currentChart.get(),
            &ChartRunner::statusChanged,
            this,
            &CourseRunner::onStatusChanged);
    connect(currentChart.get(),
            &ChartRunner::bgaLoaded,
            this,
            &CourseRunner::bgaChanged);
    connect(currentChart->getPlayer1()->getScore(),
            &BmsLiveScore::comboIncreased,
            this,
            [this] {
                auto combo = coursePlayer1->getCombo();
                combo++;
                coursePlayer1->setCombo(combo);
            });
    connect(currentChart->getPlayer1()->getScore(),
            &BmsLiveScore::comboDropped,
            this,
            [this] { coursePlayer1->setCombo(0); });
    if (coursePlayer2 != nullptr) {
        connect(currentChart->getPlayer2()->getScore(),
                &BmsLiveScore::comboIncreased,
                this,
                [this] {
                    auto combo = coursePlayer2->getCombo();
                    combo++;
                    coursePlayer2->setCombo(combo);
                });
        connect(currentChart->getPlayer2()->getScore(),
                &BmsLiveScore::comboDropped,
                this,
                [this] { coursePlayer2->setCombo(0); });
    }
    connect(currentChart.get(),
            &ChartRunner::inputMappingChanged,
            this,
            [this] { emit inputMappingChanged(); });
}
CourseRunner::CourseRunner(CoursePlayer* initialCoursePlayer1,
                           CoursePlayer* initialCoursePlayer2,
                           library::Course initialCourse,
                           QList<charts::ChartData*> initialChartDatas,
                           LoadChart initialLoadChart,
                           QObject* parent)
  : QObject(parent)
  , chartDatas(std::move(initialChartDatas))
  , course(std::move(initialCourse))
  , coursePlayer1(initialCoursePlayer1)
  , coursePlayer2(initialCoursePlayer2)
  , loadChart(std::move(initialLoadChart))
  , currentChart(this->loadChart())
{
    for (const auto& chartData : this->chartDatas) {
        chartData->setParent(this);
    }
    initialCoursePlayer1->setParent(this);
    if (initialCoursePlayer2 != nullptr) {
        initialCoursePlayer2->setParent(this);
    }
    connectChart();
}
auto
CourseRunner::getChartDatas() const -> QList<charts::ChartData*>
{
    return chartDatas;
}
auto
CourseRunner::getCurrentChartIndex() const -> int
{
    return std::min(currentChartIndex, static_cast<int>(chartDatas.size() - 1));
}
auto
CourseRunner::getBga() const -> gameplay::BgaContainer*
{
    return currentChart ? currentChart->getBga() : nullptr;
}
auto
CourseRunner::getStatus() const -> ChartRunner::Status
{
    return status;
}
auto
CourseRunner::getPlayer1() const -> Player*
{
    return currentChart ? currentChart->getPlayer1() : nullptr;
}
auto
CourseRunner::getPlayer2() const -> Player*
{
    return currentChart ? currentChart->getPlayer2() : nullptr;
}
auto
CourseRunner::getCoursePlayer1() const -> CoursePlayer*
{
    return coursePlayer1;
}
auto
CourseRunner::getCoursePlayer2() const -> CoursePlayer*
{
    return coursePlayer2;
}
auto
CourseRunner::getCourse() const -> const library::Course&
{
    return course;
}
auto
CourseRunner::getKeymode() const -> charts::ChartData::Keymode
{
    return currentChart ? currentChart->getKeymode()
                        : charts::ChartData::Keymode::K7;
}
auto
CourseRunner::getInputMapping() const -> QList<int>
{
    return currentChart ? currentChart->getInputMapping() : QList<int>();
}
void
CourseRunner::setInputMapping(QList<int> inputMapping)
{
    if (currentChart) {
        currentChart->setInputMapping(std::move(inputMapping));
    }
}
auto
CourseRunner::proceed() -> QList<scores::BmsScore*>
{
    const auto scores = finishStage();
    nextStage();
    return scores;
}

auto
CourseRunner::finishStage() -> QList<scores::BmsScore*>
{
    if (finishingStage) {
        return {};
    }
    if (!stageScores.isEmpty()) {
        return stageScores;
    }
    QScopedValueRollback busy(finishingStage, true);
    auto scores = QList<scores::BmsScore*>{};
    if (currentChart) {
        scores = currentChart->finish();
        clear1 = QStringLiteral("FAILED");
        if (!scores.empty()) {
            scores1.append(scores[0]);
            for (const auto* gauge :
                 currentChart->getPlayer1()->getScore()->getGauges()) {
                if (gauge->getGauge() > gauge->getThreshold()) {
                    clear1 = gauge->getName();
                    break;
                }
            }
        }
        clear2 = QStringLiteral("FAILED");
        if (scores.size() > 1) {
            scores2.append(scores[1]);
            for (const auto* gauge :
                 currentChart->getPlayer2()->getScore()->getGauges()) {
                if (gauge->getGauge() > gauge->getThreshold()) {
                    clear2 = gauge->getName();
                    break;
                }
            }
        }
        for (auto* score : scores) {
            if (score != nullptr) {
                score->setParent(this);
            }
        }
    }
    stageScores = scores;
    return stageScores;
}

bool
CourseRunner::nextStage()
{
    if (finishingStage || stageScores.isEmpty() ||
        currentChartIndex + 1 >= chartDatas.size()) {
        return false;
    }
    const auto* p1 = getPlayer1();
    const auto* p2 = getPlayer2();
    if (p1 == nullptr || p1->getProfile() == nullptr ||
        ((p2 != nullptr) && (p2->getProfile() == nullptr))) {
        return false;
    }
    auto next = loadChart();
    if (!next || (next->getPlayer1() == nullptr) ||
        (p2 != nullptr) != (next->getPlayer2() != nullptr)) {
        return false;
    }
    auto currentInputMapping = currentChart->getInputMapping();
    ++currentChartIndex;
    stageScores.clear();
    {
        emit currentChartIndexChanged();
        currentChart.release()->deleteLater();
        currentChart = std::move(next);
        if (!currentInputMapping.isEmpty()) {
            currentChart->setInputMapping(std::move(currentInputMapping));
        }
        emit bgaChanged();
        emit player1Changed();
        if (p2 != getPlayer2()) {
            emit player2Changed();
        }
        if (status != currentChart->getStatus()) {
            status = currentChart->getStatus();
            emit statusChanged();
        }
        connectChart();
    }
    return true;
}
auto
CourseRunner::finish() -> QList<scores::BmsScoreCourse*>
{
    if (finishingStage || finishingCourse) {
        return {};
    }
    if (!courseScores.isEmpty()) {
        return courseScores;
    }
    QScopedValueRollback busy(finishingCourse, true);
    while (currentChartIndex < chartDatas.size() - 1) {
        finishStage();
        if (!nextStage()) {
            return {};
        }
    }
    finishStage();
    auto scores = QList<scores::BmsScoreCourse*>{};
    if (scores1.contains(nullptr) || scores2.contains(nullptr) ||
        scores1.isEmpty()) {
        return { nullptr };
    }
    auto satisfiesFc = [](const scores::BmsScore* score) {
        return score->getResult()->getMaxCombo() ==
               score->getResult()->getMaxHits();
    };
    auto satisfiesPerfect = [](const scores::BmsScore* score) {
        return score->getResult()->getJudgementCounts()[static_cast<int>(
                 Judgement::Perfect)] +
                 score->getResult()
                   ->getJudgementCounts()[static_cast<int>(Judgement::Great)] ==
               score->getResult()->getMaxHits();
    };
    auto satisfiesMax = [](const scores::BmsScore* score) {
        return score->getResult()->getMaxPoints() ==
               score->getResult()->getPoints();
    };
    if (std::ranges::all_of(scores1, satisfiesMax)) {
        clear1 = QStringLiteral("MAX");
    } else if (std::ranges::all_of(scores1, satisfiesPerfect)) {
        clear1 = QStringLiteral("PERFECT");
    } else if (std::ranges::all_of(scores1, satisfiesFc)) {
        clear1 = QStringLiteral("FC");
    }

    auto result1 =
      std::make_unique<scores::BmsResultCourse>(coursePlayer1->getGuid(),
                                                course.getIdentifier(),
                                                scores1,
                                                clear1,
                                                coursePlayer1->getMaxCombo(),
                                                course.constraints);
    auto score1 =
      scores::BmsScoreCourse::fromScores(std::move(result1), scores1, this);
    try {
        auto* player = getPlayer1();
        if (auto* profile =
              player != nullptr ? player->getProfile() : nullptr) {
            score1->save(profile->getDb());
            profile->getScoreDb()->rememberCourseScore(score1.get());
        }
    } catch (const std::exception& e) {
        spdlog::error("Failed to save course result for player 1: {}",
                      e.what());
    }
    scores.append(score1.release());

    if (coursePlayer2 != nullptr) {
        if (std::ranges::all_of(scores2, satisfiesMax)) {
            clear2 = QStringLiteral("MAX");
        } else if (std::ranges::all_of(scores2, satisfiesPerfect)) {
            clear2 = QStringLiteral("PERFECT");
        } else if (std::ranges::all_of(scores2, satisfiesFc)) {
            clear2 = QStringLiteral("FC");
        }
        auto result2 = std::make_unique<scores::BmsResultCourse>(
          coursePlayer2->getGuid(),
          course.getIdentifier(),
          scores2,
          clear2,
          coursePlayer2->getMaxCombo(),
          course.constraints);
        auto score2 =
          scores::BmsScoreCourse::fromScores(std::move(result2), scores2, this);
        try {
            auto* player = getPlayer2();
            if (auto* profile =
                  player != nullptr ? player->getProfile() : nullptr) {
                score2->save(profile->getDb());
                profile->getScoreDb()->rememberCourseScore(score2.get());
            }
        } catch (const std::exception& e) {
            spdlog::error("Failed to save course result for player 2: {}",
                          e.what());
        }
        scores.append(score2.release());
    }
    scores1.clear();
    scores2.clear();
    courseScores = scores;
    return scores;
}
void
CourseRunner::start() const
{
    if (currentChart) {
        currentChart->start();
    }
}
} // namespace gameplay
