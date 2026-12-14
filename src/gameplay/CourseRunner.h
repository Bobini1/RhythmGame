//
// Created by PC on 21/06/2025.
//

#ifndef CHARTGROUP_H
#define CHARTGROUP_H
#include "scores/BmsScoreCourse.h"
#include "charts/ChartData.h"

#include <QObject>
#include "ChartRunner.h"

namespace gameplay {

/**
 * @brief Contains course-related data for a player.
 * @see Player
 */
class CoursePlayer final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString guid READ getGuid CONSTANT)
    Q_PROPERTY(int combo READ getCombo NOTIFY comboChanged)
    Q_PROPERTY(int maxCombo READ getMaxCombo NOTIFY maxComboChanged)
    QString guid{};
    int combo{};
    int maxCombo{};

  public:
    explicit CoursePlayer(QString guid, QObject* parent = nullptr);
    QString getGuid() const;
    int getCombo() const;
    int getMaxCombo() const;
    void setCombo(int combo);
  signals:
    void comboChanged();
    void maxComboChanged();
};

/**
 * @brief Like a ChartRunner, but for courses.
 * @see ChartRunner
 */
class CourseRunner final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(library::Course course READ getCourse CONSTANT)
    Q_PROPERTY(QList<charts::ChartData*> chartDatas READ getChartDatas CONSTANT)
    Q_PROPERTY(int currentChartIndex READ getCurrentChartIndex NOTIFY
                 currentChartIndexChanged)
    Q_PROPERTY(gameplay::BgaContainer* bga READ getBga NOTIFY bgaChanged)
    Q_PROPERTY(gameplay::ChartRunner::Status status READ getStatus NOTIFY
                 statusChanged)
    Q_PROPERTY(
      gameplay::Player* player1 READ getPlayer1 NOTIFY player1Changed)
    Q_PROPERTY(
      gameplay::Player* player2 READ getPlayer2 NOTIFY player2Changed)
    Q_PROPERTY(gameplay::CoursePlayer* coursePlayer1 READ getCoursePlayer1
                 CONSTANT)
    Q_PROPERTY(gameplay::CoursePlayer* coursePlayer2 READ getCoursePlayer2
                 CONSTANT)
    Q_PROPERTY(
      charts::ChartData::Keymode keymode READ getKeymode CONSTANT)
    Q_PROPERTY(QList<int> inputMapping READ getInputMapping WRITE
                 setInputMapping NOTIFY inputMappingChanged)
    QList<charts::ChartData*> chartDatas;
    int currentChartIndex{ 0 };
    ChartRunner::Status status{ ChartRunner::Status::Loading };
    QList<scores::BmsScore*> scores1;
    QList<scores::BmsScore*> scores2;
    QList<scores::BmsScore*> stageScores;
    QList<scores::BmsScoreCourse*> courseScores;
    bool finishingStage{};
    bool finishingCourse{};
    library::Course course;
    CoursePlayer* coursePlayer1;
    CoursePlayer* coursePlayer2;
    QString clear1 = QStringLiteral("FAILED");
    QString clear2 = QStringLiteral("FAILED");
    void onStatusChanged();
    void connectChart();

  public:
    using LoadChart = std::function<std::unique_ptr<ChartRunner>()>;

  private:
    LoadChart loadChart;
    std::unique_ptr<ChartRunner> currentChart;

  public:
    explicit CourseRunner(CoursePlayer* coursePlayer1,
                          CoursePlayer* coursePlayer2,
                          library::Course course,
                          QList<charts::ChartData*> chartDatas,
                          LoadChart loadChart,
                          QObject* parent = nullptr);

    auto getChartDatas() const -> QList<charts::ChartData*>;
    auto getCurrentChartIndex() const -> int;
    auto getBga() const -> gameplay::BgaContainer*;
    auto getStatus() const -> ChartRunner::Status;
    auto getPlayer1() const -> Player*;
    auto getPlayer2() const -> Player*;
    auto getCoursePlayer1() const -> CoursePlayer*;
    auto getCoursePlayer2() const -> CoursePlayer*;
    auto getCourse() const -> const library::Course&;
    auto getKeymode() const -> charts::ChartData::Keymode;
    auto getInputMapping() const -> QList<int>;
    void setInputMapping(QList<int> inputMapping);
    Q_INVOKABLE QList<scores::BmsScore*> proceed();
    QList<scores::BmsScore*> finishStage();
    bool nextStage();
    Q_INVOKABLE QList<scores::BmsScoreCourse*> finish();
    Q_INVOKABLE void start() const;

  signals:
    void currentChartIndexChanged();
    void bgaChanged();
    void statusChanged();
    void player1Changed();
    void player2Changed();
    void inputMappingChanged();
};

} // namespace gameplay

#endif // CHARTGROUP_H
