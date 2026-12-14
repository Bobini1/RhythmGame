//
// Created by bobini on 14.08.23.
//

#ifndef RHYTHMGAME_CHARTLOADER_H
#define RHYTHMGAME_CHARTLOADER_H

#include "profiles/ProfileList.h"
#include "scores/BmsResultCourse.h"
#include "scores/BmsScoreCourse.h"

#include <memory>
#include "charts/ChartData.h"
#include "gameplay/ChartRunner.h"
#include "gameplay/ChartFactory.h"
#include "gameplay/ChartPlayConfig.h"
#include "library/SongAssetStore.h"
#include "gameplay/rules/TimingWindows.h"
#include "gameplay/rules/BmsRanks.h"
#include "library/Tables.h"

#include <functional>

#include <QtQmlIntegration/qqmlintegration.h>

namespace gameplay {
class CourseRunner;

/**
 * @brief Loads charts and courses with the given parameters.
 * @details This class is how a theme to load charts and courses.
 */
class ChartLoader : public QObject
{
    Q_OBJECT

  public:
    using GaugeFactory = std::function<QList<gameplay::rules::BmsGauge*>(
      profiles::Profile* profile,
      double total,
      int noteCount)>;
    using GaugeFactoryCourse = std::function<QList<gameplay::rules::BmsGauge*>(
      profiles::Profile* profile,
      const QHash<QString, double>& initialValues)>;
    using HitValueFactory =
      std::function<double(std::chrono::nanoseconds, gameplay::Judgement)>;
    using FindChartPath = std::function<std::optional<std::filesystem::path>(
      const QString& hash,
      const std::filesystem::path& hint)>;

  private:
    charts::ChartDataFactory* chartDataFactory;
    library::SongAssetStore* assetStore;
    HitValueFactory hitValueFactory;
    GaugeFactory gaugeFactory;
    GaugeFactoryCourse gaugeFactoryCourse;
    FindChartPath findChartPath;
    gameplay::ChartFactory* chartFactory;
    profiles::ProfileList* profileList;
    input::InputTranslator* inputTranslator;
    db::SqliteCppDb* db;

    auto createChart(profiles::Profile* player1,
                     bool player1AutoPlay,
                     bool player1Replay,
                     scores::BmsScore* replayedScore1,
                     profiles::Profile* player2,
                     bool player2AutoPlay,
                     bool player2Replay,
                     scores::BmsScore* replayedScore2,
                     charts::ChartDataFactory::ChartComponents chartComponents,
                     const gameplay::ChartPlayConfig* playConfig =
                       nullptr) const -> std::unique_ptr<gameplay::ChartRunner>;

    auto loadCourseChart(
      charts::ChartDataFactory::ChartComponents chartComponents,
      profiles::Profile* player1,
      bool player1AutoPlay,
      scores::BmsScore* score1,
      profiles::Profile* player2,
      bool player2AutoPlay,
      scores::BmsScore* score2,
      QList<gameplay::rules::BmsGauge*> gauges1,
      QList<gameplay::rules::BmsGauge*> gauges2,
      profiles::NoteOrderAlgorithm p1NoteOrderAlgorithm,
      profiles::NoteOrderAlgorithm p1NoteOrderAlgorithmP2,
      profiles::DpOptions p1DpOptions,
      profiles::NoteOrderAlgorithm p2NoteOrderAlgorithm,
      bool p1Pre130,
      bool p2Pre130) const -> std::unique_ptr<gameplay::ChartRunner>;

  public:
    ChartLoader(profiles::ProfileList* initialProfileList,
                input::InputTranslator* initialInputTranslator,
                charts::ChartDataFactory* initialChartDataFactory,
                library::SongAssetStore* initialAssetStore,
                HitValueFactory initialHitValueFactory,
                GaugeFactory initialGaugeFactory,
                GaugeFactoryCourse initialGaugeFactoryCourse,
                FindChartPath initialFindChartPath,
                gameplay::ChartFactory* initialChartFactory,
                db::SqliteCppDb* dbArg,
                QObject* parent = nullptr);

    /**
     * @brief Loads a chart with the given parameters.
     * @param filename The path to the chart file.
     * @param player1 The first player profile.
     * @param player1AutoPlay Whether the first player is in auto-play mode.
     * @param player1Replay Whether the first player is in replay mode.
     * @param score1 The score to replay for the first player, optional.
     * Incompatible with auto-play.
     * @param player2 The second player profile, can be nullptr for
     * single-player.
     * @param player2AutoPlay Whether the second player is in auto-play mode.
     * @param player2Replay Whether the second player is in replay mode.
     * @param score2 The score to replay for the second player. Incompatible
     * with auto-play.
     * @return A pointer to the loaded chart, or nullptr on failure.
     * @details If score is not null and replay is false, the game will load the
     * chart with the same settings the score (G-Battle).
     */
    Q_INVOKABLE gameplay::ChartRunner* loadChart(
      const QString& filename,
      profiles::Profile* player1,
      bool player1AutoPlay,
      bool player1Replay,
      scores::BmsScore* score1,
      profiles::Profile* player2,
      bool player2AutoPlay,
      bool player2Replay,
      scores::BmsScore* score2) const;

    /**
     * Loads a single-player chart with an explicit immutable transformation.
     * This path never reads or writes the profile's note-order/DP options.
     */
    auto loadChartWithConfig(const QString& filename,
                             profiles::Profile* player,
                             const gameplay::ChartPlayConfig& playConfig) const
      -> gameplay::ChartRunner*;

    /** Whether this is a single-player chart without autoplay or replay. */
    Q_INVOKABLE bool canRetry(gameplay::ChartRunner* current) const;

    /**
     * Creates a new runner without stopping, finishing or saving
     * current.
     * Same-pattern retry preserves the chart's random branches
     * and lane
     * transformation. Otherwise the current profile options are
     * used.
     * Returns nullptr when unsupported or loading fails. The
     * caller owns the
     * new runner; Arena eligibility and screen
     * navigation are caller policies.
     */
    Q_INVOKABLE gameplay::ChartRunner* retryChart(
      gameplay::ChartRunner* current,
      bool samePattern) const;

    /**
     * @brief Loads a course with the given parameters.
     * @param course The course to load.
     * @param player1 The first player profile.
     * @param player1AutoPlay Whether the first player is in auto-play mode.
     * @param score1 The score to replay for the first player, optional.
     * Incompatible with auto-play.
     * @param player2 The second player profile, can be nullptr for
     * single-player.
     * @param player2AutoPlay Whether the second player is in auto-play mode.
     * @param score2 The score to replay for the second player. Incompatible
     * with auto-play.
     * @return A pointer to the loaded course, or nullptr on failure.
     */
    Q_INVOKABLE gameplay::CourseRunner* loadCourse(
      const library::Course& course,
      profiles::Profile* player1,
      bool player1AutoPlay,
      bool player1Replay,
      scores::BmsScoreCourse* score1,
      profiles::Profile* player2,
      bool player2AutoPlay,
      bool player2Replay,
      scores::BmsScoreCourse* score2) const;

    /**
     *
     * @param filename The path to the chart file, optional if identifier is
     * given.
     * @param identifier An MD5 hash or sha256/<hash>, optional if filename is
     * given.
     * @param randomSequence The #RANDOM sequence to use for the chart,
     * optional.
     * @return The chart data, loaded from the BMS file, or nullptr on failure.
     */
    Q_INVOKABLE charts::ChartData* loadChartData(
      const QString& filename,
      const QString& identifier = "",
      QList<int64_t> randomSequence = {}) const;
    /**
     * @brief Loads chart datas for multiple charts from the database.
     * @param identifiers MD5 hashes or sha256/<hash> identifiers.
     * @return A map from identifier to chart data. Hashes are uppercase and the
     * SHA256 prefix is lowercase. If an identifier was not in
     * the database, it will not be present in the map.
     */
    Q_INVOKABLE QVariantMap
    loadChartDataFromDb(const QList<QString>& identifiers) const;
};

} // namespace gameplay

#endif // RHYTHMGAME_CHARTLOADER_H
