//
// Created by bobini on 24.08.23.
//

#ifndef RHYTHMGAME_CHARTFACTORY_H
#define RHYTHMGAME_CHARTFACTORY_H

#include "charts/ChartDataFactory.h"
#include "charts/loadBmsSounds.h"
#include "gameplay/ChartRunner.h"
#include "input/InputTranslator.h"
#include "charts/BmsNotesData.h"
#include <QThreadPool>
#include <stop_token>
namespace audio {
class AudioEngine;
} // namespace audio
namespace profiles {
class ProfileList;
} // namespace profiles
namespace library {
class SongAssetStore;
} // namespace library

namespace gameplay {

auto
loadBmpVideo(const std::filesystem::path& path, const std::stop_token& stop)
  -> std::unique_ptr<QMediaPlayer>;

class SoundTask : public QObject
{
    Q_OBJECT
    std::filesystem::path path;
    std::unordered_map<uint64_t, std::filesystem::path> wavs;
    audio::AudioEngine* engine;
    library::SongAssetStore* assetStore;
    std::stop_token stop;

    // bmson-specific (empty for BMS)
    std::vector<charts::BmsNotesData::BmsonSliceInfo> bmsonSlices;
    std::unordered_map<uint64_t, std::vector<uint64_t>> bmsonFusions;

  public:
    SoundTask(audio::AudioEngine* initialEngine,
              library::SongAssetStore* initialAssetStore,
              std::filesystem::path pathArg,
              std::unordered_map<uint64_t, std::filesystem::path> channelPaths,
              std::vector<charts::BmsNotesData::BmsonSliceInfo> slices,
              std::unordered_map<uint64_t, std::vector<uint64_t>> fusions,
              std::stop_token initialStop);
    void run();
  signals:
    void soundsLoaded(
      std::unordered_map<uint64_t, std::shared_ptr<audio::Sound>> sounds);
};

class ChartFactory : public QObject
{
    audio::AudioEngine* engine;
    input::InputTranslator* inputTranslator;
    library::SongAssetStore* assetStore;
    QThreadPool loadingPool;
    QList<std::weak_ptr<std::stop_source>> pendingLoads;

    void cancelLoading();

  public:
    struct PlayerSpecificData
    {
        QPointer<profiles::Profile> profile;
        QList<gameplay::rules::BmsGauge*> gauges;
        gameplay::rules::HitRules hitRules;
        scores::BmsScore* replayedScore{};
        profiles::NoteOrderAlgorithm noteOrderAlgorithm{};
        profiles::NoteOrderAlgorithm noteOrderAlgorithmP2{};
        profiles::DpOptions dpOptions = profiles::DpOptions::Off;
        uint64_t randomSeed{};
        bool autoPlay = false;
        bool usePre130{};
    };
    ChartFactory(audio::AudioEngine* initialEngine,
                 input::InputTranslator* initialInputTranslator,
                 library::SongAssetStore* initialAssetStore);
    ~ChartFactory() override;
    auto createChart(charts::ChartDataFactory::ChartComponents chartComponents,
                     PlayerSpecificData player1,
                     std::optional<PlayerSpecificData> player2,
                     double maxHitValue)
      -> std::unique_ptr<gameplay::ChartRunner>;
};

} // namespace gameplay

#endif // RHYTHMGAME_CHARTFACTORY_H
