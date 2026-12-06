//
// Created by bobini on 14.08.23.
//

#include "ChartLoader.h"

#include <utility>
#include "gameplay_logic/ChartRunner.h"
#include "support/PathToQString.h"
#include "support/QStringToPath.h"
#include "gameplay_logic/Judgement.h"
#include <QDir>
#include "gameplay_logic/CourseRunner.h"
#include "support/TimingWindowsFromHash.h"
#include "resource_managers/GaugeFactory.h"
#include "gameplay_logic/rules/Lr2Gauge.h"

#include <ranges>
#include <stdexcept>

#include <QPointer>
#include <spdlog/spdlog.h>

namespace qml_components {
auto
ChartLoader::createChart(
  resource_managers::Profile* player1,
  bool player1AutoPlay,
  bool player1Replay,
  gameplay_logic::BmsScore* replayedScore1,
  resource_managers::Profile* player2,
  bool player2AutoPlay,
  bool player2Replay,
  gameplay_logic::BmsScore* replayedScore2,
  resource_managers::ChartDataFactory::ChartComponents chartComponents,
  const resource_managers::ChartPlayConfig* playConfig) const
  -> std::unique_ptr<gameplay_logic::ChartRunner>
{
    if ((isDp(chartComponents.chartData->getKeymode()) ||
         chartComponents.chartData->getKeymode() ==
           gameplay_logic::ChartData::Keymode::K9) &&
        player2) {
        player2 = nullptr;
        player2AutoPlay = false;
        player2Replay = false;
        replayedScore2 = nullptr;
    }
    auto hitRules =
      std::vector<std::unique_ptr<gameplay_logic::rules::HitRules>>{};
    const auto popnRank =
      chartComponents.chartData->getKeymode() ==
          gameplay_logic::ChartData::Keymode::K9
        ? std::optional{ chartComponents.chartData->getRank() }
        : std::nullopt;
    auto timingWindows = support::timingWindowsFromHash(
      chartComponents.chartData->getTimingWindowsHash());
    auto maxHitValue = hitValueFactory(std::chrono::nanoseconds{ 0 },
                                       gameplay_logic::Judgement::Perfect);
    // Determine NoteOrderAlgorithm and DpOptions. Prefer values from a
    // replayed score when available. If either player's DpOptions is
    // Battle, disable player2 entirely.
    auto p1NoteOrderAlgorithm = resource_managers::NoteOrderAlgorithm::Normal;
    auto p1NoteOrderAlgorithmP2 = resource_managers::NoteOrderAlgorithm::Normal;
    auto p1DpOptions = resource_managers::DpOptions::Off;
    auto p1Pre130 = replayedScore1
                      ? support::unpackVersion(
                          replayedScore1->getResult()->getGameVersion()) <
                          std::tuple{ 1, 3, 0 }
                      : false;

    auto p2NoteOrderAlgorithm = resource_managers::NoteOrderAlgorithm::Normal;
    auto p2NoteOrderAlgorithmP2 = resource_managers::NoteOrderAlgorithm::Normal;
    auto p2DpOptions = resource_managers::DpOptions::Off;
    auto p2Pre130 = replayedScore2
                      ? support::unpackVersion(
                          replayedScore2->getResult()->getGameVersion()) <
                          std::tuple{ 1, 3, 0 }
                      : false;

    if (replayedScore1) {
        // prefer settings stored in the replay
        p1NoteOrderAlgorithm =
          replayedScore1->getResult()->getNoteOrderAlgorithm();
        p1NoteOrderAlgorithmP2 =
          replayedScore1->getResult()->getNoteOrderAlgorithmP2();
        p1DpOptions = replayedScore1->getResult()->getDpOptions();
    } else {
        p1NoteOrderAlgorithm =
          player1->getVars()->getGeneralVars()->getNoteOrderAlgorithm();
        p1NoteOrderAlgorithmP2 =
          player2
            ? resource_managers::NoteOrderAlgorithm::Normal
            : player1->getVars()->getGeneralVars()->getNoteOrderAlgorithmP2();
        p1DpOptions = player2
                        ? resource_managers::DpOptions::Off
                        : player1->getVars()->getGeneralVars()->getDpOptions();
    }

    if (replayedScore2) {
        p2NoteOrderAlgorithm =
          replayedScore2->getResult()->getNoteOrderAlgorithm();
        p2NoteOrderAlgorithmP2 =
          replayedScore2->getResult()->getNoteOrderAlgorithmP2();
        p2DpOptions = replayedScore2->getResult()->getDpOptions();
    } else if (player2) {
        p2NoteOrderAlgorithm =
          player2->getVars()->getGeneralVars()->getNoteOrderAlgorithm();
        p2NoteOrderAlgorithmP2 = resource_managers::NoteOrderAlgorithm::Normal;
        p2DpOptions = resource_managers::DpOptions::Off;
    }

    if (playConfig != nullptr) {
        p1NoteOrderAlgorithm = playConfig->noteOrderP1;
        p1NoteOrderAlgorithmP2 = playConfig->noteOrderP2;
        p1DpOptions = playConfig->dpMode;
        p1Pre130 = false;
        player2 = nullptr;
    }

    // If either player's dp option is Battle, we must not use player2
    if (p1DpOptions == resource_managers::DpOptions::Battle ||
        p2DpOptions == resource_managers::DpOptions::Battle) {
        player2 = nullptr;
    }
    const auto randomSeed1 = [&] {
        if (playConfig != nullptr) {
            return playConfig->laneSeed;
        }
        if (replayedScore1) {
            return replayedScore1->getResult()->getRandomSeed();
        }
        if (replayedScore2) {
            return replayedScore2->getResult()->getRandomSeed();
        }
        thread_local auto rd = std::random_device{};
        thread_local auto mt = std::mt19937_64(rd());
        return mt();
    }();
    const auto getStandardGaugeNoteCount =
      [&](resource_managers::DpOptions dpOptions) {
          const auto multiplier =
            dpOptions == resource_managers::DpOptions::Battle ? 2 : 1;
          return (chartComponents.chartData->getNormalNoteCount() +
                  chartComponents.chartData->getLnCount() +
                  chartComponents.chartData->getBssCount() +
                  chartComponents.chartData->getScratchCount()) *
                 multiplier;
      };
    if (popnRank)
        p1DpOptions = resource_managers::DpOptions::Off;
    const auto player1GaugeNoteCount = getStandardGaugeNoteCount(p1DpOptions);

    auto player1data = resource_managers::ChartFactory::PlayerSpecificData{
        player1,
        popnRank
          ? resource_managers::selectGauges(
              player1,
              gameplay_logic::rules::Lr2Gauge::getPopnGauges(
                chartComponents.chartData->getTotal(), player1GaugeNoteCount))
          : gaugeFactory(player1,
                         chartComponents.chartData->getTotal(),
                         player1GaugeNoteCount),
        gameplay_logic::rules::HitRules(
          timingWindows, hitValueFactory, popnRank),
        player1Replay ? replayedScore1 : nullptr,
        p1NoteOrderAlgorithm,
        p1NoteOrderAlgorithmP2,
        p1DpOptions,
        randomSeed1,
        player1AutoPlay,
        p1Pre130
    };
    const auto randomSeed2 = [&] {
        if (replayedScore2) {
            return replayedScore2->getResult()->getRandomSeed();
        }
        return randomSeed1;
    }();
    const auto player2GaugeNoteCount = getStandardGaugeNoteCount(p2DpOptions);
    auto player2data =
      player2
        ? std::make_optional<
            resource_managers::ChartFactory::PlayerSpecificData>(
            player2,
            gaugeFactory(player2,
                         chartComponents.chartData->getTotal(),
                         player2GaugeNoteCount),
            gameplay_logic::rules::HitRules(timingWindows, hitValueFactory),
            player2Replay ? replayedScore2 : nullptr,
            p2NoteOrderAlgorithm,
            p2NoteOrderAlgorithmP2,
            p2DpOptions,
            randomSeed2,
            player2AutoPlay,
            p2Pre130)
        : std::nullopt;
    return chartFactory->createChart(std::move(chartComponents),
                                     std::move(player1data),
                                     std::move(player2data),
                                     maxHitValue);
}

template<typename Score>
bool
validateParams(resource_managers::Profile* player1,
               bool player1AutoPlay,
               bool player1Replay,
               Score* score1,
               resource_managers::Profile* player2,
               bool player2AutoPlay,
               bool player2Replay,
               Score* score2)
{
    if (!player1) {
        spdlog::error("Player 1 is null");
        return false;
    }
    if (!player2 && player2AutoPlay) {
        spdlog::error("Player 2 autoplay requested but player 2 is null");
        return false;
    }
    if (!player2 && score2) {
        spdlog::error("Player 2 replay requested but player 2 is null");
        return false;
    }
    if (player1Replay && score1 == nullptr) {
        spdlog::error("Player 1 replay requested but score 1 is null");
        return false;
    }
    if (player2Replay && score2 == nullptr) {
        spdlog::error("Player 2 replay requested but score 2 is null");
        return false;
    }
    if constexpr (std::is_same_v<Score, gameplay_logic::BmsScore>) {
        if (player1Replay && score1->getReplayData() == nullptr) {
            spdlog::error(
              "Player 1 replay requested but score has no replay data");
            return false;
        }
        if (player2Replay && score2->getReplayData() == nullptr) {
            spdlog::error(
              "Player 2 replay requested but score has no replay data");
            return false;
        }
    }
    if (player1Replay && player1AutoPlay) {
        spdlog::error("Player 1 autoplay and replay both requested");
        return false;
    }
    if (player2Replay && player2AutoPlay) {
        spdlog::error("Player 2 autoplay and replay both requested");
        return false;
    }
    if constexpr (std::is_same_v<Score, gameplay_logic::BmsScoreCourse>) {
        if (score1 && score2) {
            if (score1->getResult()->getIdentifier() !=
                score2->getResult()->getIdentifier()) {
                spdlog::error("Score 1 and score 2 aren't for the same course");
                return false;
            }
            for (auto i = 0; i < score1->getScores().size(); ++i) {
                if (score1->getScores()[i]->getResult()->getRandomSequence() !=
                    score2->getScores()[i]->getResult()->getRandomSequence()) {
                    spdlog::error("Score 1 and score 2 have different #RANDOM "
                                  "sequences for course");
                    return false;
                }
            }
        }
    } else {
        if (score1 && score2) {
            if (score1->getResult()->getSha256() !=
                score2->getResult()->getSha256()) {
                spdlog::error("Score 1 and score 2 have different sha256");
                return false;
            }
            if (score1->getResult()->getRandomSequence() !=
                score2->getResult()->getRandomSequence()) {
                spdlog::error(
                  "Score 1 and score 2 have different #RANDOM sequences");
                return false;
            }
        }
    }
    return true;
}
auto
ChartLoader::loadChart(const QString& filename,
                       resource_managers::Profile* player1,
                       bool player1AutoPlay,
                       bool player1Replay,
                       gameplay_logic::BmsScore* score1,
                       resource_managers::Profile* player2,
                       bool player2AutoPlay,
                       bool player2Replay,
                       gameplay_logic::BmsScore* score2) const
  -> gameplay_logic::ChartRunner*
{
    if (!validateParams(player1,
                        player1AutoPlay,
                        player1Replay,
                        score1,
                        player2,
                        player2AutoPlay,
                        player2Replay,
                        score2)) {
        return nullptr;
    }
    auto randomSequence = score1   ? score1->getResult()->getRandomSequence()
                          : score2 ? score2->getResult()->getRandomSequence()
                                   : QList<qint64>{};
    auto randomGenerator =
      [randomSequence = std::move(randomSequence), counter = 0](
        const charts::ParsedBmsChart::RandomRange randomRange) mutable {
          thread_local auto randomEngine =
            std::default_random_engine{ std::random_device{}() };
          if (counter < randomSequence.size()) {
              return static_cast<charts::ParsedBmsChart::RandomRange>(
                randomSequence[counter++]);
          }
          if (randomRange <= 1) {
              return charts::ParsedBmsChart::RandomRange{ 1 };
          }
          return std::uniform_int_distribution{
              charts::ParsedBmsChart::RandomRange{ 1 }, randomRange
          }(randomEngine);
      };
    try {
        const auto requestedPath = support::qStringToPath(filename);
        const auto fileAbsolute =
          assetStore->isVirtual(requestedPath)
            ? requestedPath
            : support::qStringToPath(QFileInfo(filename).absoluteFilePath());
        const auto file = [&] {
            if (score1 || score2) {
                return findChartPath(
                  (score1 ? score1 : score2)->getResult()->getMd5(),
                  fileAbsolute);
            }
            return !filename.isEmpty()
                     ? std::optional{ support::qStringToPath(filename) }
                     : std::nullopt;
        }();
        if (!file) {
            spdlog::error("Failed to find chart path to load replay");
            return nullptr;
        }
        auto chartComponents = chartDataFactory->loadChartData(
          *assetStore, *file, std::move(randomGenerator));
        return createChart(player1,
                           player1AutoPlay,
                           player1Replay,
                           score1,
                           player2,
                           player2AutoPlay,
                           player2Replay,
                           score2,
                           std::move(chartComponents))
          .release();
    } catch (const std::exception& e) {
        spdlog::error("Failed to load chart: {}", e.what());
        return nullptr;
    }
}

auto
ChartLoader::loadChartWithConfig(
  const QString& filename,
  resource_managers::Profile* player,
  const resource_managers::ChartPlayConfig& playConfig) const
  -> gameplay_logic::ChartRunner*
{
    if (player == nullptr || !playConfig.isSupported() || filename.isEmpty()) {
        return nullptr;
    }

    try {
        const auto file = support::qStringToPath(filename);
        auto exactRandom =
          resource_managers::ExactRandomSequence(playConfig.randomSequence);
        if (file.extension() == ".bmson" &&
            !playConfig.randomSequence.isEmpty()) {
            throw std::invalid_argument(
              "bmson cannot consume a BMS random sequence");
        }
        auto randomGenerator =
          [&exactRandom](charts::ParsedBmsChart::RandomRange range) {
              return static_cast<charts::ParsedBmsChart::RandomRange>(
                exactRandom.next(static_cast<qint64>(range)));
          };
        auto chartComponents = chartDataFactory->loadChartData(
          *assetStore, file, std::move(randomGenerator));
        if (!exactRandom.complete()) {
            return nullptr;
        }
        return createChart(player,
                           false,
                           false,
                           nullptr,
                           nullptr,
                           false,
                           false,
                           nullptr,
                           std::move(chartComponents),
                           &playConfig)
          .release();
    } catch (const std::exception&) {
        spdlog::error("Failed to load chart with explicit play configuration");
        return nullptr;
    }
}

auto
ChartLoader::canRetry(gameplay_logic::ChartRunner* current) const -> bool
{
    return current != nullptr && current->getPlayer2() == nullptr &&
           current->getPlayer1()->getProfile() != nullptr &&
           qobject_cast<gameplay_logic::RePlayer*>(current->getPlayer1()) ==
             nullptr &&
           qobject_cast<gameplay_logic::AutoPlayer*>(current->getPlayer1()) ==
             nullptr;
}

auto
ChartLoader::retryChart(gameplay_logic::ChartRunner* current,
                        bool samePattern) const -> gameplay_logic::ChartRunner*
{
    if (!canRetry(current)) {
        return nullptr;
    }
    auto* player = current->getPlayer1()->getProfile();
    const auto filename = current->getChartData()->getPath();
    if (!samePattern) {
        return loadChart(filename,
                         player,
                         false,
                         false,
                         nullptr,
                         nullptr,
                         false,
                         false,
                         nullptr);
    }
    const auto* score = current->getPlayer1()->getScore();
    const auto playConfig = resource_managers::ChartPlayConfig{
        .randomSequence = score->getRandomSequence(),
        .noteOrderP1 = score->getNoteOrderAlgorithm(),
        .noteOrderP2 = score->getNoteOrderAlgorithmP2(),
        .dpMode = score->getDpOptions(),
        .laneSeed = score->getRandomSeed(),
    };
    return loadChartWithConfig(filename, player, playConfig);
}

auto
constrainNoteOrderAlgorithm(resource_managers::NoteOrderAlgorithm algo,
                            bool mirror)
  -> resource_managers::NoteOrderAlgorithm
{
    if (mirror && algo == resource_managers::NoteOrderAlgorithm::Mirror) {
        return resource_managers::NoteOrderAlgorithm::Mirror;
    }
    return resource_managers::NoteOrderAlgorithm::Normal;
}

gameplay_logic::CourseRunner*
ChartLoader::loadCourse(const resource_managers::Course& course,
                        resource_managers::Profile* player1,
                        bool player1AutoPlay,
                        bool player1Replay,
                        gameplay_logic::BmsScoreCourse* score1,
                        resource_managers::Profile* player2,
                        bool player2AutoPlay,
                        bool player2Replay,
                        gameplay_logic::BmsScoreCourse* score2) const
{
    const auto usableScore =
      [&course](const gameplay_logic::BmsScoreCourse* score, bool replay) {
          if (!score)
              return true;
          if (score->getResult()->getIdentifier() != course.getIdentifier() ||
              score->getScores().size() != course.getChartIds().size()) {
              spdlog::error(
                "Saved score does not contain every stage of this course");
              return false;
          }
          return std::ranges::all_of(
            score->getScores(), [replay](const auto* stage) {
                return stage && (!replay || stage->getReplayData());
            });
      };
    if (!usableScore(score1, player1Replay) ||
        !usableScore(score2, player2Replay))
        return nullptr;
    if (!validateParams(player1,
                        player1AutoPlay,
                        player1Replay,
                        score1,
                        player2,
                        player2AutoPlay,
                        player2Replay,
                        score2)) {
        return nullptr;
    }
    if (!course.unavailableReason.isEmpty() || course.getChartIds().isEmpty()) {
        spdlog::warn("Cannot play course: {}",
                     course.unavailableReason.toStdString());
        return nullptr;
    }
    auto chartComponents =
      QList<resource_managers::ChartDataFactory::ChartComponents>{};
    for (const auto& [i, identifier] :
         std::ranges::views::enumerate(course.getChartIds())) {
        try {
            const auto path = course.chartPath(i);
            if (path.isEmpty()) {
                spdlog::error("Failed to find chart path for course: {}",
                              identifier.toStdString());
                return nullptr;
            }
            auto randomSequence =
              score1 ? score1->getScores()[i]->getResult()->getRandomSequence()
              : score2
                ? score2->getScores()[i]->getResult()->getRandomSequence()
                : QList<qint64>{};

            auto randomGenerator =
              [randomSequence = std::move(randomSequence), counter = 0](
                const charts::ParsedBmsChart::RandomRange randomRange) mutable {
                  thread_local auto randomEngine =
                    std::default_random_engine{ std::random_device{}() };
                  if (counter < randomSequence.size()) {
                      return static_cast<charts::ParsedBmsChart::RandomRange>(
                        randomSequence[counter++]);
                  }
                  if (randomRange <= 1) {
                      return charts::ParsedBmsChart::RandomRange{ 1 };
                  }
                  return std::uniform_int_distribution{
                      charts::ParsedBmsChart::RandomRange{ 1 }, randomRange
                  }(randomEngine);
              };
            auto components = chartDataFactory->loadChartData(
              *assetStore, support::qStringToPath(path), randomGenerator);
            chartComponents.append(std::move(components));
        } catch (const std::exception& e) {
            spdlog::error("Failed to load chart: {}", e.what());
            return nullptr;
        }
    }
    if (isDp(chartComponents[0].chartData->getKeymode()) && player1 &&
        player2) {
        spdlog::error("Can't launch DP for two players");
        return nullptr;
    }
    if (chartComponents[0].chartData->getKeymode() ==
        gameplay_logic::ChartData::Keymode::K9)
        player2 = nullptr;
    // check if keymode is the same for all charts
    const auto keymode = chartComponents[0].chartData->getKeymode();
    for (const auto& chartComponent : chartComponents) {
        if (chartComponent.chartData->getKeymode() != keymode) {
            spdlog::error("Keymode mismatch in course charts");
            return nullptr;
        }
    }
    // Prefer settings from a replayed course score when available.
    auto p1NoteOrderAlgorithm = resource_managers::NoteOrderAlgorithm::Normal;
    auto p1NoteOrderAlgorithmP2 = resource_managers::NoteOrderAlgorithm::Normal;
    auto p1DpOptions = resource_managers::DpOptions::Off;
    auto p1Pre130 = [&] {
        if (score1 && !score1->getScores().isEmpty()) {
            const auto* first = score1->getScores().first();
            if (first) {
                return support::unpackVersion(
                         first->getResult()->getGameVersion()) <
                       std::tuple{ 1, 3, 0 };
            }
        }
        return false;
    }();

    auto p2NoteOrderAlgorithm = resource_managers::NoteOrderAlgorithm::Normal;
    auto p2NoteOrderAlgorithmP2 = resource_managers::NoteOrderAlgorithm::Normal;
    auto p2DpOptions = resource_managers::DpOptions::Off;
    auto p2Pre130 = [&] {
        if (score2 && !score2->getScores().isEmpty()) {
            const auto* first = score2->getScores().first();
            if (first) {
                return support::unpackVersion(
                         first->getResult()->getGameVersion()) <
                       std::tuple{ 1, 3, 0 };
            }
        }
        return false;
    }();

    if (score1 && !score1->getScores().isEmpty()) {
        // Use the first score's result as representative for course-level
        // playback options when a replay is provided.
        const auto* first = score1->getScores().first();
        if (first) {
            p1NoteOrderAlgorithm = first->getResult()->getNoteOrderAlgorithm();
            p1NoteOrderAlgorithmP2 =
              first->getResult()->getNoteOrderAlgorithmP2();
            p1DpOptions = first->getResult()->getDpOptions();
        }
    } else {
        p1NoteOrderAlgorithm =
          player1->getVars()->getGeneralVars()->getNoteOrderAlgorithm();
        p1NoteOrderAlgorithmP2 =
          player2
            ? resource_managers::NoteOrderAlgorithm::Normal
            : player1->getVars()->getGeneralVars()->getNoteOrderAlgorithmP2();
        p1DpOptions = player2
                        ? resource_managers::DpOptions::Off
                        : player1->getVars()->getGeneralVars()->getDpOptions();
    }

    if (score2 && !score2->getScores().isEmpty()) {
        const auto* first = score2->getScores().first();
        if (first) {
            p2NoteOrderAlgorithm = first->getResult()->getNoteOrderAlgorithm();
            p2NoteOrderAlgorithmP2 =
              first->getResult()->getNoteOrderAlgorithmP2();
            p2DpOptions = first->getResult()->getDpOptions();
        }
    } else if (player2) {
        p2NoteOrderAlgorithm =
          player2->getVars()->getGeneralVars()->getNoteOrderAlgorithm();
        p2NoteOrderAlgorithmP2 = resource_managers::NoteOrderAlgorithm::Normal;
        p2DpOptions = resource_managers::DpOptions::Off;
    }

    // If either player's dp option is Battle, we must not use player2
    if (p1DpOptions == resource_managers::DpOptions::Battle ||
        p2DpOptions == resource_managers::DpOptions::Battle) {
        player2 = nullptr;
    }

    const auto mirror = course.constraints.contains("grade_mirror");
    p1NoteOrderAlgorithm =
      constrainNoteOrderAlgorithm(p1NoteOrderAlgorithm, mirror);
    p1NoteOrderAlgorithmP2 =
      constrainNoteOrderAlgorithm(p1NoteOrderAlgorithmP2, mirror);
    p2NoteOrderAlgorithm =
      constrainNoteOrderAlgorithm(p2NoteOrderAlgorithm, mirror);
    // Later stages can start after the original QML score has been collected.
    auto snapshotReplays = [](const gameplay_logic::BmsScoreCourse* score,
                              bool replay) {
        auto snapshots = QList<std::shared_ptr<gameplay_logic::BmsScore>>{};
        if (replay && score) {
            for (const auto* stage : score->getScores()) {
                snapshots.append(
                  std::shared_ptr<gameplay_logic::BmsScore>(stage->clone()));
            }
        }
        return snapshots;
    };
    auto loadCourseChartPartial =
      [=,
       this,
       replays1 = snapshotReplays(score1, player1Replay),
       replays2 = snapshotReplays(score2, player2Replay),
       player1 = QPointer(player1),
       player2 = QPointer(player2),
       previous1 = QList<gameplay_logic::rules::BmsGauge*>{},
       previous2 = QList<gameplay_logic::rules::BmsGauge*>{},
       index = 0]() mutable -> std::unique_ptr<gameplay_logic::ChartRunner> {
        if (!player1) {
            return nullptr;
        }
        if (index >= chartComponents.size()) {
            return nullptr;
        }
        auto previous1Vals = QHash<QString, double>{};
        for (const auto& gauge : previous1) {
            previous1Vals[gauge->getName()] = gauge->getGauge();
        }
        auto popn = chartComponents[index].chartData->getKeymode() ==
                    gameplay_logic::ChartData::Keymode::K9;
        auto gauges1 = popn ? resource_managers::selectGauges(
                                player1,
                                gameplay_logic::rules::Lr2Gauge::getPopnGauges(
                                  0, 0, &previous1Vals))
                            : gaugeFactoryCourse(player1, previous1Vals);
        auto gauges2 = QList<gameplay_logic::rules::BmsGauge*>{};
        if (player2) {
            auto previous2Vals = QHash<QString, double>{};
            for (const auto& gauge : previous2) {
                previous2Vals[gauge->getName()] = gauge->getGauge();
            }
            gauges2 = gaugeFactoryCourse(player2, previous2Vals);
        }
        auto course = loadCourseChart(chartComponents[index],
                                      player1,
                                      player1AutoPlay,
                                      replays1.value(index).get(),
                                      player2,
                                      player2AutoPlay,
                                      replays2.value(index).get(),
                                      gauges1,
                                      gauges2,
                                      p1NoteOrderAlgorithm,
                                      p1NoteOrderAlgorithmP2,
                                      p1DpOptions,
                                      p2NoteOrderAlgorithm,
                                      p1Pre130,
                                      p2Pre130);
        previous1 = std::move(gauges1);
        previous2 = std::move(gauges2);
        index++;
        return course;
    };
    auto chartDatas = QList<gameplay_logic::ChartData*>{};
    chartDatas.reserve(chartComponents.size());
    for (const auto& components : chartComponents) {
        chartDatas.append(components.chartData->clone().release());
    }
    auto guid1 = [&]() -> QString {
        if (score1) {
            return score1->getResult()->getGuid();
        }
        if (player1AutoPlay) {
            return QStringLiteral("");
        }
        return QUuid::createUuid().toString();
    }();
    auto guid2 = [&]() -> QString {
        if (score2) {
            return score2->getResult()->getGuid();
        }
        if (player2AutoPlay) {
            return QStringLiteral("");
        }
        return QUuid::createUuid().toString();
    }();

    auto* coursePlayer1 = new gameplay_logic::CoursePlayer(guid1);
    auto* coursePlayer2 =
      player2 ? new gameplay_logic::CoursePlayer(guid2) : nullptr;
    return new gameplay_logic::CourseRunner{ coursePlayer1,
                                             coursePlayer2,
                                             course,
                                             std::move(chartDatas),
                                             loadCourseChartPartial };
}
gameplay_logic::ChartData*
ChartLoader::loadChartData(const QString& filename,
                           const QString& identifier,
                           QList<int64_t> randomSequence) const
{
    try {
        const auto url = QUrl(filename);
        const auto hint = support::qStringToPath(
          url.isLocalFile() ? url.toLocalFile() : filename);
        auto path = identifier.isEmpty() && !hint.empty()
                      ? std::optional{ hint }
                      : findChartPath(identifier.toUpper(), hint);
        if (!path) {
            spdlog::error("Failed to find chart path for course: {}",
                          identifier.toStdString());
            return nullptr;
        }

        auto randomGenerator =
          [randomSequence = std::move(randomSequence), counter = 0](
            const charts::ParsedBmsChart::RandomRange randomRange) mutable {
              thread_local auto randomEngine =
                std::default_random_engine{ std::random_device{}() };
              if (counter < randomSequence.size()) {
                  return static_cast<charts::ParsedBmsChart::RandomRange>(
                    randomSequence[counter++]);
              }
              if (randomRange <= 1) {
                  return charts::ParsedBmsChart::RandomRange{ 1 };
              }
              return std::uniform_int_distribution{
                  charts::ParsedBmsChart::RandomRange{ 1 }, randomRange
              }(randomEngine);
          };
        auto components =
          chartDataFactory->loadChartData(*assetStore, *path, randomGenerator);
        return components.chartData.release();
    } catch (const std::exception& e) {
        spdlog::error("Failed to load chart: {}", e.what());
        return nullptr;
    }
}
constexpr int maxVariables = 999;
auto
ChartLoader::loadChartDataFromDb(QList<QString> identifiers) const
  -> QVariantMap
{
    auto uniqueIds = QSet<QString>{};
    for (const auto& id : identifiers) {
        uniqueIds.insert(id.toUpper());
    }
    const auto idsToFetch = uniqueIds.values();
    std::vector<gameplay_logic::ChartData::DTO> allResults;

    auto ret = QVariantMap{};
    for (const bool sha256 : { false, true }) {
        QList<QString> hashes;
        for (const auto& id : idsToFetch)
            if (id.startsWith("SHA256/") == sha256)
                hashes.append(sha256 ? id.mid(7) : id);
        allResults.clear();
        for (int i = 0; i < hashes.size(); i += maxVariables) {
            auto chunk = hashes.mid(i, maxVariables);
            auto statement = db->createStatement(
              "SELECT c.id, c.title, c.artist, c.subtitle, c.subartist, "
              "c.genre, c.stage_file, c.banner, c.back_bmp, c.rank, c.total, "
              "c.play_level, c.difficulty, c.is_random, c.random_sequence, "
              "c.normal_note_count, c.scratch_count, c.ln_count, c.bss_count, "
              "c.mine_count, c.length, c.initial_bpm, "
              "c.max_bpm, c.min_bpm, c.main_bpm, c.avg_bpm, c.peak_density, "
              "c.avg_density, c.end_density, c.path, c.directory, "
              "c.sha256, c.md5, "
              "c.keymode, c.game_version, h.bpms, h.histogram_data "
              "FROM charts c "
              "LEFT JOIN histogram_data h ON h.chart_id = c.id "
              "WHERE " +
              std::string(sha256 ? "c.sha256" : "c.md5") + " IN (" +
              QString("?, ").repeated(chunk.size()).chopped(2).toStdString() +
              ") ORDER BY c.title, c.subtitle ASC");

            for (int j = 0; j < chunk.size(); ++j) {
                statement.bind(j + 1, chunk[j].toStdString());
            }

            const auto result =
              statement.executeAndGetAll<gameplay_logic::ChartData::DTO>();
            allResults.insert(allResults.end(), result.begin(), result.end());
        }
        for (const auto& result : allResults) {
            ret[sha256 ? "sha256/" + QString::fromStdString(result.sha256)
                       : QString::fromStdString(result.md5)] =
              QVariant::fromValue(
                gameplay_logic::ChartData::load(result).release());
        }
    }
    return ret;
}
auto
ChartLoader::loadCourseChart(
  resource_managers::ChartDataFactory::ChartComponents chartComponents,
  resource_managers::Profile* player1,
  bool player1AutoPlay,
  gameplay_logic::BmsScore* score1,
  resource_managers::Profile* player2,
  bool player2AutoPlay,
  gameplay_logic::BmsScore* score2,
  QList<gameplay_logic::rules::BmsGauge*> gauges1,
  QList<gameplay_logic::rules::BmsGauge*> gauges2,
  resource_managers::NoteOrderAlgorithm p1NoteOrderAlgorithm,
  resource_managers::NoteOrderAlgorithm p1NoteOrderAlgorithmP2,
  resource_managers::DpOptions p1DpOptions,
  resource_managers::NoteOrderAlgorithm p2NoteOrderAlgorithm,
  bool p1Pre130,
  bool p2Pre130) const -> std::unique_ptr<gameplay_logic::ChartRunner>
{
    auto hitRules =
      std::vector<std::unique_ptr<gameplay_logic::rules::HitRules>>{};
    // Use ChartData's timing windows (new scheme) and convert to TimingWindows
    const auto popnRank =
      chartComponents.chartData->getKeymode() ==
          gameplay_logic::ChartData::Keymode::K9
        ? std::optional{ chartComponents.chartData->getRank() }
        : std::nullopt;
    auto timingWindows = support::timingWindowsFromHash(
      chartComponents.chartData->getTimingWindowsHash());
    auto maxHitValue = hitValueFactory(std::chrono::nanoseconds{ 0 },
                                       gameplay_logic::Judgement::Perfect);
    const auto randomSeed1 = [&] {
        if (score1) {
            return score1->getResult()->getRandomSeed();
        }
        if (score2) {
            return score2->getResult()->getRandomSeed();
        }
        thread_local auto rd = std::random_device{};
        thread_local auto mt = std::mt19937_64(rd());
        return mt();
    }();
    auto player1data = resource_managers::ChartFactory::PlayerSpecificData{
        player1,
        std::move(gauges1),
        gameplay_logic::rules::HitRules(
          timingWindows, hitValueFactory, popnRank),
        score1,
        p1NoteOrderAlgorithm,
        p1NoteOrderAlgorithmP2,
        p1DpOptions,
        randomSeed1,
        player1AutoPlay,
        p1Pre130
    };
    const auto randomSeed2 = [&] {
        if (score2) {
            return score2->getResult()->getRandomSeed();
        }
        return randomSeed1;
    }();
    auto player2data =
      player2
        ? std::make_optional<
            resource_managers::ChartFactory::PlayerSpecificData>(
            player2,
            std::move(gauges2),
            gameplay_logic::rules::HitRules(timingWindows, hitValueFactory),
            score2,
            p2NoteOrderAlgorithm,
            resource_managers::NoteOrderAlgorithm::Normal,
            resource_managers::DpOptions::Off,
            randomSeed2,
            player2AutoPlay,
            p2Pre130)
        : std::nullopt;
    return chartFactory->createChart(std::move(chartComponents),
                                     std::move(player1data),
                                     std::move(player2data),
                                     maxHitValue);
}
ChartLoader::ChartLoader(ProfileList* profileList,
                         input::InputTranslator* inputTranslator,
                         resource_managers::ChartDataFactory* chartDataFactory,
                         resource_managers::SongAssetStore* assetStore,
                         HitValueFactory hitValueFactory,
                         GaugeFactory gaugeFactory,
                         GaugeFactoryCourse gaugeFactoryCourse,
                         FindChartPath findChartPath,
                         resource_managers::ChartFactory* chartFactory,
                         db::SqliteCppDb* db,
                         QObject* parent)
  : QObject(parent)
  , chartDataFactory(chartDataFactory)
  , assetStore(assetStore)
  , hitValueFactory(std::move(hitValueFactory))
  , gaugeFactory(std::move(gaugeFactory))
  , gaugeFactoryCourse(std::move(gaugeFactoryCourse))
  , findChartPath(std::move(findChartPath))
  , chartFactory(chartFactory)
  , profileList(profileList)
  , inputTranslator(inputTranslator)
  , db(db)
{
}
} // namespace qml_components
