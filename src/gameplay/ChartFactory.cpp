//
// Created by bobini on 24.08.23.
//

#include <QtConcurrent>
#include <QObject>
#include "ChartFactory.h"

#include "charts/loadBmsSounds.h"
#include "library/SongAssetStore.h"
#include "profiles/ProfileList.h"
#include "gameplay/GeneratePermutation.h"
#include "support/QStringToPath.h"
#include "support/PathToQString.h"
#include "support/PathToUtfString.h"
#include <QByteArrayView>
#include <QImageReader>
#include <QVideoFrame>
#include <QGuiApplication>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace gameplay {

auto
prepareBmp(QImage image) -> QImage
{
    if (image.isNull()) {
        return {};
    }
    image.convertTo(QImage::Format_RGBA8888);
    auto size = image.size();
    // if smaller than 256x256, center on x axis and put on top
    if (size.height() < 256) {
        size.setHeight(256);
    }
    auto widthDiff = size.width() - image.width();
    if (widthDiff < 0) {
        widthDiff = 0;
    }
    if (size.width() < 256) {
        size.setWidth(256);
    }
    if (size != image.size()) {
        return image.copy(
          QRect{ -widthDiff / 2, 0, size.width(), size.height() });
    }
    return image;
}

auto
loadBmp(std::filesystem::path path) -> QImage
{
    auto original = path;
    // remove extension
    const auto pathQString = support::pathToQString(path.replace_extension());
    // QImage will try out a few different extensions
    auto image = QImage(pathQString);
    if (image.isNull()) {
        // try the EXACT extension that was declared. Helps with uppercase
        // extensions on Linux
        image = QImage(support::pathToQString(original));
        if (image.isNull()) {
            return {};
        }
    }
    return prepareBmp(std::move(image));
}

auto
loadBmp(const QByteArrayView encoded) -> QImage
{
    return prepareBmp(
      QImage::fromData(reinterpret_cast<const uchar*>(encoded.data()),
                       static_cast<int>(encoded.size())));
}

auto
loadBmpVideo(const std::filesystem::path& path, const std::stop_token& stop)
  -> std::unique_ptr<QMediaPlayer>
{
    if (stop.stop_requested()) {
        return nullptr;
    }
    auto player = std::make_unique<QMediaPlayer>();
    QObject::connect(player.get(),
                     &QMediaPlayer::errorOccurred,
                     player.get(),
                     [](QMediaPlayer::Error error, const QString& message) {
                         spdlog::warn("Error loading video: ({}) {}",
                                      static_cast<int>(error),
                                      message.toStdString());
                     });
    QEventLoop loop;
    QObject::connect(player.get(),
                     &QMediaPlayer::mediaStatusChanged,
                     &loop,
                     &QEventLoop::quit);
    std::stop_callback cancelled(stop, [&loop] {
        QMetaObject::invokeMethod(
          &loop, &QEventLoop::quit, Qt::QueuedConnection);
    });
    player->setSource(QUrl::fromLocalFile(support::pathToQString(path)));
    if (!stop.stop_requested() &&
        player->mediaStatus() == QMediaPlayer::LoadingMedia) {
        loop.exec();
    }
    if (stop.stop_requested() ||
        player->mediaStatus() == QMediaPlayer::InvalidMedia ||
        player->mediaStatus() == QMediaPlayer::LoadingMedia) {
        return nullptr;
    }
    player->pause();
    return player;
}

struct BgaResources
{
    using Track = std::vector<std::pair<charts::BmsNotesData::Time, uint64_t>>;
    struct Frame
    {
        uint64_t id;
        QVideoFrame image;
        std::filesystem::path videoPath;
    };
    std::array<Track, 4> tracks;
    QList<Frame> frames;
};

auto
prepareBga(std::array<BgaResources::Track, 4> tracks,
           std::unordered_map<uint64_t, std::filesystem::path> bmps,
           const std::filesystem::path& path,
           library::SongAssetStore* assetStore,
           const std::stop_token& stop) -> BgaResources
{
    if (stop.stop_requested()) {
        return {};
    }
    auto cancelled = std::atomic_bool{ stop.stop_requested() };
    std::stop_callback onStop(stop, [&] { cancelled.store(true); });
    auto requested = std::unordered_map<uint64_t, std::filesystem::path>{};
    for (const auto& track : tracks) {
        for (const auto& [time, id] : track) {
            if (const auto found = bmps.find(id); found != bmps.end()) {
                requested.emplace(id, found->second);
            }
        }
    }
    auto frames = QtConcurrent::blockingMapped<QList<BgaResources::Frame>>(
      requested, [&, path, assetStore](const auto& bmp) -> BgaResources::Frame {
          auto result = BgaResources::Frame{ bmp.first, {}, {} };
          if (cancelled.load()) {
              return result;
          }
          const auto filePath = path / bmp.second;
          try {
              const auto archived =
                assetStore && assetStore->isVirtual(filePath);
              auto image = archived
                             ? loadBmp(assetStore->read(filePath, &cancelled))
                             : loadBmp(filePath);
              if (cancelled.load()) {
                  return result;
              }
              if (!image.isNull()) {
                  result.image = QVideoFrame{ image };
              } else {
                  result.videoPath =
                    archived ? assetStore->materialize(filePath, &cancelled)
                             : filePath;
              }
          } catch (const std::exception& error) {
              if (!cancelled.load()) {
                  spdlog::warn("Could not load BGA {}: {}",
                               support::pathToUtfString(filePath),
                               error.what());
              }
          }
          return result;
      });
    return { std::move(tracks), std::move(frames) };
}

auto
finishBga(BgaResources resources, const std::stop_token& stop)
  -> std::unique_ptr<gameplay::BgaContainer>
{
    // Only this GUI-thread continuation constructs video players and QObjects.
    // Workers never wait for the GUI, including during shutdown.
    auto frames = std::vector<std::unique_ptr<QVideoFrame>>{};
    auto videos = std::vector<std::unique_ptr<QMediaPlayer>>{};
    auto frameById = std::unordered_map<uint64_t, QVideoFrame*>{};
    auto videoById = std::unordered_map<uint64_t, QMediaPlayer*>{};
    for (auto& resource : resources.frames) {
        if (stop.stop_requested()) {
            return nullptr;
        }
        if (resource.image.isValid()) {
            auto frame =
              std::make_unique<QVideoFrame>(std::move(resource.image));
            frameById.emplace(resource.id, frame.get());
            frames.push_back(std::move(frame));
        } else if (!resource.videoPath.empty()) {
            if (auto video = loadBmpVideo(resource.videoPath, stop)) {
                videoById.emplace(resource.id, video.get());
                videos.push_back(std::move(video));
            }
        }
    }
    if (stop.stop_requested()) {
        return nullptr;
    }
    auto layers = QList<gameplay::Bga*>{};
    for (const auto& track : resources.tracks) {
        auto images =
          std::vector<std::pair<std::chrono::nanoseconds, QVideoFrame*>>{};
        auto movies =
          std::vector<std::pair<std::chrono::nanoseconds, QMediaPlayer*>>{};
        for (const auto& [time, id] : track) {
            if (const auto frame = frameById.find(id);
                frame != frameById.end()) {
                images.emplace_back(time.timestamp, frame->second);
            } else if (const auto video = videoById.find(id);
                       video != videoById.end()) {
                movies.emplace_back(time.timestamp, video->second);
            } else {
                images.emplace_back(time.timestamp, nullptr);
            }
        }
        layers.append(new gameplay::Bga(std::move(movies), std::move(images)));
    }
    auto videoPointers = std::vector<QMediaPlayer*>{};
    videoPointers.reserve(videos.size());
    for (const auto& video : videos) {
        videoPointers.push_back(video.get());
    }
    auto container = std::make_unique<gameplay::BgaContainer>(
      std::move(layers), std::move(videoPointers), std::move(frames));
    for (auto& video : videos) {
        // BgaContainer now owns each player through QObject parenting.
        // NOLINTNEXTLINE(bugprone-unused-return-value)
        video.release();
    }
    return container;
}

struct RandomizedData
{
    std::unique_ptr<charts::BmsNotes> notes;
    std::unique_ptr<gameplay::GameplayState> state;
    std::array<gameplay::ShuffleResult, 2> shuffleResults;
    std::unique_ptr<gameplay::BmsLiveScore> score;
    std::array<std::vector<charts::BmsNotesData::Note>, 16> rawNotes;
};

auto
createAutoplayFromNotes(const charts::BmsNotes& notes)
  -> std::vector<gameplay::HitEvent>
{
    auto events = std::vector<gameplay::HitEvent>{};
    const auto& noteArr = notes.getNotes();
    for (const auto& [columnIndex, column] :
         std::ranges::views::enumerate(noteArr)) {
        for (const auto& [noteIndex, note] :
             std::ranges::views::enumerate(column)) {
            if (note.type == charts::Note::Type::Normal) {
                events.emplace_back(
                  columnIndex,
                  noteIndex,
                  note.time.timestamp,
                  gameplay::BmsPoints{ 0.0, gameplay::Judgement::Perfect, 0 },
                  gameplay::HitEvent::Action::Press,
                  /*initialNoteRemoved=*/true);

                qint64 heldTime = 50'000'000;
                auto releaseTime = note.time.timestamp + heldTime;

                if (auto nextNote = std::next(column.begin(), noteIndex + 1);
                    nextNote != column.end()) {
                    if (nextNote->time.timestamp < releaseTime) {
                        heldTime =
                          (nextNote->time.timestamp - note.time.timestamp) / 2;
                        releaseTime = note.time.timestamp + heldTime;
                    }
                    if (nextNote->type == charts::Note::Type::Landmine) {
                        releaseTime = note.time.timestamp;
                    }
                }
                events.emplace_back(columnIndex,
                                    -1,
                                    releaseTime,
                                    std::nullopt,
                                    gameplay::HitEvent::Action::Release,
                                    /*initialNoteRemoved=*/true);
            } else if (note.type == charts::Note::Type::LongNoteBegin) {
                events.emplace_back(
                  columnIndex,
                  noteIndex,
                  note.time.timestamp,
                  gameplay::BmsPoints{ 0.0, gameplay::Judgement::Perfect, 0 },
                  gameplay::HitEvent::Action::Press,
                  /*initialNoteRemoved=*/false);
            } else if (note.type == charts::Note::Type::LongNoteEnd) {
                events.emplace_back(
                  columnIndex,
                  noteIndex,
                  note.time.timestamp,
                  gameplay::BmsPoints{ 0.0, gameplay::Judgement::Perfect, 0 },
                  gameplay::HitEvent::Action::Release,
                  /*initialNoteRemoved=*/true);
            }
        }
    }
    std::ranges::stable_sort(events, [](const auto& left, const auto& right) {
        return left.getOffsetFromStart() < right.getOffsetFromStart();
    });
    return events;
}
namespace {
auto
applyBeatorajaOrder(std::span<std::vector<charts::BmsNotesData::Note>>& notes,
                    profiles::NoteOrderAlgorithm algorithm,
                    uint64_t seed,
                    bool k5) -> gameplay::ShuffleResult
{
    auto originalSpan = notes;
    auto workingNotes = notes;
    if (k5) {
        notes[5].swap(notes[7]);
        workingNotes = notes.subspan(0, 6);
    }

    const auto result = gameplay::generateBeatorajaLanePermutation(
      workingNotes, algorithm, static_cast<int64_t>(seed));

    if (k5) {
        notes[5].swap(notes[7]);
        notes = originalSpan;
    }
    return result;
}

auto
applyLr2Order(std::span<std::vector<charts::BmsNotesData::Note>>& notes,
              profiles::NoteOrderAlgorithm algorithm,
              gameplay::Lr2Random& randomGenerator,
              bool k5) -> gameplay::ShuffleResult
{
    auto originalSpan = notes;
    auto workingNotes = notes;
    if (k5) {
        notes[5].swap(notes[7]);
        workingNotes = notes.subspan(0, 6);
    }

    const auto result = gameplay::generateLr2LanePermutation(
      workingNotes, algorithm, randomGenerator);

    if (k5) {
        notes[5].swap(notes[7]);
        notes = originalSpan;
    }
    return result;
}

auto
applyOrder(std::span<std::vector<charts::BmsNotesData::Note>>& notes,
           profiles::NoteOrderAlgorithm algorithm,
           uint64_t seed,
           bool k5,
           bool usePre130,
           gameplay::Lr2Random* lr2RandomGenerator) -> gameplay::ShuffleResult
{
    if (gameplay::isBeatorajaNoteOrderAlgorithm(algorithm)) {
        return applyBeatorajaOrder(notes, algorithm, seed, k5);
    }
    if (gameplay::isLr2NoteOrderAlgorithm(algorithm)) {
        if (lr2RandomGenerator == nullptr) {
            auto randomGenerator =
              gameplay::Lr2Random{ static_cast<uint32_t>(seed) };
            return applyLr2Order(notes, algorithm, randomGenerator, k5);
        }
        return applyLr2Order(notes, algorithm, *lr2RandomGenerator, k5);
    }
    return gameplay::generatePermutation(notes, algorithm, seed, k5, usePre130);
}

auto
getComponentsForPlayer(const ChartFactory::PlayerSpecificData& player,
                       const charts::BmsNotesData& notesData,
                       const charts::ChartData& chartData,
                       const double maxHitValue,
                       profiles::DpOptions dpOptions,
                       const bool usePre130) -> RandomizedData
{
    auto visibleNotes = notesData.notes;
    const auto isDpFlip = dpOptions == profiles::DpOptions::Flip ||
                          dpOptions == profiles::DpOptions::Lr2Flip;
    if (chartData.getKeymode() == charts::ChartData::Keymode::K9 ||
        (dpOptions == profiles::DpOptions::Battle &&
         isDp(chartData.getKeymode())) ||
        (isDpFlip && !isDp(chartData.getKeymode()))) {
        dpOptions = profiles::DpOptions::Off;
    }
    auto keymode = chartData.getKeymode();
    if (dpOptions == profiles::DpOptions::Battle) {
        switch (keymode) {
            case charts::ChartData::Keymode::K5:
                keymode = charts::ChartData::Keymode::K10;
                break;
            case charts::ChartData::Keymode::K7:
                keymode = charts::ChartData::Keymode::K14;
                break;
            case charts::ChartData::Keymode::K9:
            case charts::ChartData::Keymode::K10:
            case charts::ChartData::Keymode::K14:
                break;
        }
    }
    // We used to treat 5k as 7k. Reproduce that when generating replays.
    auto randomIs5k =
      !usePre130 && (keymode == charts::ChartData::Keymode::K5 ||
                     keymode == charts::ChartData::Keymode::K10);

    if (dpOptions == profiles::DpOptions::Flip) {
        gameplay::flipBeatorajaDpPlayfields(visibleNotes);
    }
    if (dpOptions == profiles::DpOptions::Lr2Flip) {
        gameplay::flipLr2DpPlayfields(visibleNotes);
    }
    if (dpOptions == profiles::DpOptions::Battle) {
        for (int i = 0; i < 7; i += 1) {
            visibleNotes[static_cast<std::size_t>(14 - i)] =
              visibleNotes[static_cast<std::size_t>(i)];
        }
        visibleNotes[15] = visibleNotes[7];
    }
    auto results = [&]() -> std::array<gameplay::ShuffleResult, 2> {
        auto lr2RandomGenerator =
          gameplay::isLr2NoteOrderAlgorithm(player.noteOrderAlgorithm) ||
              gameplay::isLr2NoteOrderAlgorithm(player.noteOrderAlgorithmP2)
            ? std::optional<gameplay::Lr2Random>{ static_cast<uint32_t>(
                player.randomSeed) }
            : std::nullopt;
        if (lr2RandomGenerator) {
            lr2RandomGenerator->discard(
              static_cast<std::size_t>(chartData.getRandomSequence().size()));
        }
        auto* lr2RandomGeneratorPtr =
          lr2RandomGenerator ? &*lr2RandomGenerator : nullptr;
        if (keymode == charts::ChartData::Keymode::K9) {
            auto result = gameplay::shufflePopn(visibleNotes,
                                                player.noteOrderAlgorithm,
                                                player.randomSeed,
                                                lr2RandomGeneratorPtr);
            return { result, gameplay::ShuffleResult{} };
        }
        if (isDp(keymode)) {
            auto notes1 =
              std::span{ visibleNotes.data(), visibleNotes.size() / 2 };
            auto result1 = applyOrder(notes1,
                                      player.noteOrderAlgorithm,
                                      player.randomSeed,
                                      randomIs5k,
                                      usePre130,
                                      lr2RandomGeneratorPtr);
            auto notes2 =
              std::span{ visibleNotes.data() + visibleNotes.size() / 2,
                         visibleNotes.size() / 2 };
            auto result2 = applyOrder(notes2,
                                      player.noteOrderAlgorithmP2,
                                      result1.seed + 1,
                                      randomIs5k,
                                      usePre130,
                                      lr2RandomGeneratorPtr);
            return { result1, result2 };
        }
        auto notes1 = std::span{ visibleNotes.data(), visibleNotes.size() / 2 };
        return { applyOrder(notes1,
                            player.noteOrderAlgorithm,
                            player.randomSeed,
                            randomIs5k,
                            usePre130,
                            lr2RandomGeneratorPtr),
                 gameplay::ShuffleResult{} };
    }();
    auto notes =
      charts::ChartDataFactory::makeNotes(visibleNotes, notesData.barLines);
    auto guid = [&] {
        if (player.replayedScore) {
            return player.replayedScore->getResult()->getGuid();
        }
        if (player.autoPlay) {
            return QStringLiteral("");
        }
        return QUuid::createUuid().toString();
    }();
    auto multiplier = 1;
    if (dpOptions == profiles::DpOptions::Battle) {
        multiplier = 2;
    }
    auto score = std::make_unique<gameplay::BmsLiveScore>(
      chartData.getNormalNoteCount() * multiplier,
      chartData.getScratchCount() * multiplier,
      chartData.getLnCount() * multiplier,
      chartData.getBssCount() * multiplier,
      chartData.getMineCount() * multiplier,
      (chartData.getLnCount() + chartData.getNormalNoteCount() +
       chartData.getBssCount() + chartData.getScratchCount()) *
        multiplier,
      maxHitValue,
      player.gauges,
      chartData.getRandomSequence(),
      player.noteOrderAlgorithm,
      isDp(keymode) ? player.noteOrderAlgorithmP2
                    : profiles::NoteOrderAlgorithm::Normal,
      dpOptions,
      results[0].columns + results[1].columns,
      results[0].seed,
      chartData.getLength(),
      chartData.getSha256(),
      chartData.getMd5(),
      keymode,
      player.replayedScore != nullptr
        ? player.replayedScore->getResult()->getUnixTimestamp()
        : 0,
      guid,
      player.replayedScore != nullptr
        ? player.replayedScore->getSubmissionState()
        : scores::BmsScore::SubmissionState::NotSubmitted);
    auto notesStates = QList<gameplay::ColumnState*>{};
    for (const auto& column : notes->getNotes()) {
        auto columnNotes = QList<gameplay::NoteState>{};
        columnNotes.reserve(column.size());
        for (const auto& [i, note] : std::ranges::views::enumerate(column)) {
            columnNotes.append({ note, i });
        }
        notesStates.append(new gameplay::ColumnState(std::move(columnNotes)));
    }
    auto barLineStates = QList<gameplay::BarLineState>{};
    barLineStates.reserve(notes->getBarLines().size());
    for (const auto& [i, barLine] :
         std::ranges::views::enumerate(notes->getBarLines())) {
        barLineStates.append({ barLine, i });
    }
    auto* barLinesState = new gameplay::BarLinesState(std::move(barLineStates));
    auto state = std::make_unique<gameplay::GameplayState>(
      std::move(notesStates), barLinesState);
    return { std::move(notes),
             std::move(state),
             results,
             std::move(score),
             std::move(visibleNotes) };
}

auto
getLength(const charts::BmsNotes& notes) -> std::chrono::nanoseconds
{
    auto max = int64_t{ 0 };
    for (const auto& column : notes.getNotes()) {
        for (const auto& note : column) {
            if (note.time.timestamp > max) {
                max = note.time.timestamp;
            }
        }
    }
    return std::chrono::nanoseconds{ max };
}
} // namespace

auto
ChartFactory::createChart(
  charts::ChartDataFactory::ChartComponents chartComponents,
  PlayerSpecificData player1,
  std::optional<PlayerSpecificData> player2,
  const double maxHitValue) -> std::unique_ptr<gameplay::ChartRunner>
{
    auto& [chartData, notesData, wavs, bmps] = chartComponents;
    auto path = support::qStringToPath(chartData->getChartDirectory());
    pendingLoads.removeIf([](const auto& load) { return load.expired(); });
    auto cancellation = std::make_shared<std::stop_source>();
    pendingLoads.append(cancellation);
    const auto stop = cancellation->get_token();
    auto components1 = getComponentsForPlayer(player1,
                                              notesData,
                                              *chartData,
                                              maxHitValue,
                                              player1.dpOptions,
                                              player1.usePre130);
    auto components2 = player2.transform([&](auto& player) {
        return getComponentsForPlayer(player,
                                      notesData,
                                      *chartData,
                                      maxHitValue,
                                      profiles::DpOptions::Off,
                                      player.usePre130);
    });
    auto keymode = chartData->getKeymode();
    if (player1.dpOptions == profiles::DpOptions::Battle && !player2) {
        if (keymode == charts::ChartData::Keymode::K5) {
            keymode = charts::ChartData::Keymode::K10;
        } else if (keymode == charts::ChartData::Keymode::K7) {
            keymode = charts::ChartData::Keymode::K14;
        }
    }

    auto soundTask =
      std::make_unique<SoundTask>(engine,
                                  assetStore,
                                  path,
                                  std::move(wavs),
                                  std::move(notesData.bmsonSlices),
                                  std::move(notesData.bmsonFusions),
                                  stop);
    soundTask->moveToThread(nullptr);
    auto bgaTask = [bgaBase = std::move(notesData.bgaBase),
                    bgaPoor = std::move(notesData.bgaPoor),
                    bgaLayer = std::move(notesData.bgaLayer),
                    bgaLayer2 = std::move(notesData.bgaLayer2),
                    bmps = std::move(bmps),
                    path,
                    stop,
                    store = assetStore]() mutable {
        try {
            return prepareBga({ std::move(bgaBase),
                                std::move(bgaLayer),
                                std::move(bgaLayer2),
                                std::move(bgaPoor) },
                              std::move(bmps),
                              path,
                              store,
                              stop);
        } catch (const std::exception& error) {
            if (!stop.stop_requested()) {
                spdlog::warn("Could not load chart BGA: {}", error.what());
            }
            return BgaResources{};
        }
    };
    auto bga = QtConcurrent::run(&loadingPool, std::move(bgaTask))
                 .then(this, [stop](BgaResources resources) {
                     return finishBga(std::move(resources), stop);
                 });
    auto* player1Object = [&]() -> gameplay::Player* {
        auto soundFuture =
          QtFuture::connect(soundTask.get(), &SoundTask::soundsLoaded);
        auto refereeFuture = soundFuture.then(
          [rawNotes = std::move(components1.rawNotes),
           hitRules = std::move(player1.hitRules),
           score = components1.score.get(),
           bpmChanges = notesData.bpmChanges,
           speedChanges = notesData.speedChanges,
           bgmNotes = std::move(notesData.bgmNotes)](
            std::unordered_map<uint64_t, std::shared_ptr<audio::Sound>>
              sounds) mutable {
              std::shared_ptr<audio::Sound> mineHitSound = nullptr;
              if (const auto sound = sounds.find(0); sound != sounds.end()) {
                  mineHitSound = sound->second;
              }
              return gameplay::BmsGameReferee{
                  std::move(rawNotes), bgmNotes,           bpmChanges,
                  speedChanges,        mineHitSound,       score,
                  std::move(sounds),   std::move(hitRules)
              };
          });
        auto chartLength = getLength(*components1.notes);
        if (player1.replayedScore) {
            return new gameplay::RePlayer{
                components1.notes.release(), components1.score.release(),
                components1.state.release(), player1.profile,
                std::move(refereeFuture),    chartLength,
                notesData.bpmChanges[0].bpm, player1.replayedScore,
            };
        }
        if (player1.autoPlay) {
            auto events = createAutoplayFromNotes(*components1.notes);
            return new gameplay::AutoPlayer{
                components1.notes.release(), components1.score.release(),
                components1.state.release(), player1.profile,
                std::move(refereeFuture),    chartLength,
                notesData.bpmChanges[0].bpm, std::move(events),
            };
        }
        return new gameplay::Player{
            components1.notes.release(), components1.score.release(),
            components1.state.release(), player1.profile,
            std::move(refereeFuture),    chartLength,
            notesData.bpmChanges[0].bpm,
        };
    }();
    auto player2Object =
      components2.transform([&](auto& player) -> gameplay::Player* {
          auto soundFuture =
            QtFuture::connect(soundTask.get(), &SoundTask::soundsLoaded);
          auto refereeFuture = soundFuture.then(
            [rawNotes = std::move(player.rawNotes),
             hitRules = std::move(player2->hitRules),
             score = player.score.get(),
             bpmChanges = notesData.bpmChanges,
             speedChanges = notesData.speedChanges,
             bgmNotes = std::move(notesData.bgmNotes)](
              std::unordered_map<uint64_t, std::shared_ptr<audio::Sound>>
                sounds) mutable {
                std::shared_ptr<audio::Sound> mineHitSound = nullptr;
                if (const auto sound = sounds.find(0); sound != sounds.end()) {
                    mineHitSound = sound->second;
                }
                return gameplay::BmsGameReferee{
                    std::move(rawNotes), {},
                    bpmChanges,          speedChanges,
                    mineHitSound,        score,
                    std::move(sounds),   std::move(hitRules)
                };
            });
          auto chartLength = getLength(*player.notes);
          if (player2->replayedScore) {
              return new gameplay::RePlayer{
                  player.notes.release(),      player.score.release(),
                  player.state.release(),      player2->profile,
                  std::move(refereeFuture),    chartLength,
                  notesData.bpmChanges[0].bpm, player2->replayedScore,
              };
          }
          if (player2->autoPlay) {
              auto events = createAutoplayFromNotes(*player.notes);
              return new gameplay::AutoPlayer{
                  player.notes.release(),      player.score.release(),
                  player.state.release(),      player2->profile,
                  std::move(refereeFuture),    chartLength,
                  notesData.bpmChanges[0].bpm, std::move(events),
              };
          }
          return new gameplay::Player{
              player.notes.release(),     player.score.release(),
              player.state.release(),     player2->profile,
              std::move(refereeFuture),   chartLength,
              notesData.bpmChanges[0].bpm
          };
      });
    loadingPool.start([task = std::move(soundTask)] {
        task->moveToThread(QThread::currentThread());
        task->run();
    });
    auto chart =
      std::make_unique<gameplay::ChartRunner>(chartData.release(),
                                              std::move(bga),
                                              keymode,
                                              player1Object,
                                              player2Object.value_or(nullptr));
    QObject::connect(chart.get(), &QObject::destroyed, [cancellation] {
        cancellation->request_stop();
    });
    QObject::connect(chart.get(),
                     &gameplay::ChartRunner::statusChanged,
                     chart.get(),
                     [cancellation, runner = chart.get()] {
                         if (runner->getStatus() ==
                             gameplay::ChartRunner::Finished) {
                             cancellation->request_stop();
                         }
                     });
    QObject::connect(
      inputTranslator,
      &input::InputTranslator::buttonPressed,
      chart.get(),
      [chart = chart.get()](const input::BmsKey button, const int64_t time) {
          chart->passKey(
            button, gameplay::ChartRunner::EventType::KeyPress, time);
      });
    QObject::connect(
      inputTranslator,
      &input::InputTranslator::buttonReleased,
      chart.get(),
      [chart = chart.get()](input::BmsKey button, int64_t time) {
          chart->passKey(
            button, gameplay::ChartRunner::EventType::KeyRelease, time);
      });
    return chart;
}
SoundTask::SoundTask(
  audio::AudioEngine* initialEngine,
  library::SongAssetStore* initialAssetStore,
  std::filesystem::path pathArg,
  std::unordered_map<uint64_t, std::filesystem::path> channelPaths,
  std::vector<charts::BmsNotesData::BmsonSliceInfo> slices,
  std::unordered_map<uint64_t, std::vector<uint64_t>> fusions,
  std::stop_token initialStop)
  : path(std::move(pathArg))
  , wavs(std::move(channelPaths))
  , engine(initialEngine)
  , assetStore(initialAssetStore)
  , stop(std::move(initialStop))
  , bmsonSlices(std::move(slices))
  , bmsonFusions(std::move(fusions))
{
}

void
SoundTask::run()
{
    auto cancelled = std::atomic_bool{ stop.stop_requested() };
    std::stop_callback onStop(stop, [&] { cancelled.store(true); });
    auto sounds = std::unordered_map<uint64_t, std::shared_ptr<audio::Sound>>{};
    try {
        if (!cancelled.load()) {
            if (assetStore->isVirtual(path)) {
                const auto encoded = charts::loadArchivedSoundData(
                  assetStore, path, wavs, &cancelled);
                sounds =
                  bmsonSlices.empty()
                    ? charts::loadBmsSounds(engine, encoded, &cancelled)
                    : charts::loadBmsonSounds(
                        engine, encoded, bmsonSlices, bmsonFusions, &cancelled);
            } else {
                sounds =
                  bmsonSlices.empty()
                    ? charts::loadBmsSounds(engine, wavs, path, &cancelled)
                    : charts::loadBmsonSounds(engine,
                                              wavs,
                                              bmsonSlices,
                                              bmsonFusions,
                                              path,
                                              &cancelled);
            }
        }
    } catch (const std::exception& error) {
        if (!cancelled.load()) {
            spdlog::warn("Could not load chart sounds: {}", error.what());
        }
    }
    if (cancelled.load()) {
        sounds.clear();
    }
    emit soundsLoaded(std::move(sounds));
}

ChartFactory::ChartFactory(audio::AudioEngine* initialEngine,
                           input::InputTranslator* initialInputTranslator,
                           library::SongAssetStore* initialAssetStore)
  : engine(initialEngine)
  , inputTranslator(initialInputTranslator)
  , assetStore(initialAssetStore)
{
    connect(QCoreApplication::instance(),
            &QCoreApplication::aboutToQuit,
            this,
            &ChartFactory::cancelLoading);
}

ChartFactory::~ChartFactory()
{
    cancelLoading();
    loadingPool.waitForDone();
}

void
ChartFactory::cancelLoading()
{
    for (const auto& pending : pendingLoads) {
        if (const auto stop = pending.lock()) {
            stop->request_stop();
        }
    }
}
} // namespace gameplay
