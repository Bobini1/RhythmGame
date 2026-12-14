#include <cstring>
#include "gameplay/ChartFactory.h"
#include "library/SongAssetStore.h"
#include "db/DefineDb.h"
#include "gameplay/ChartLoader.h"
#include "gameplay/CourseRunner.h"
#include "gameplay/BmsGameReferee.h"
#include "gameplay/BmsLiveScore.h"
#include "audio/AudioEngine.h"
#include "gameplay/rules/Lr2TimingWindows.h"
#include "support/QStringToPath.h"
#include "gameplay/rules/TimingWindowsFromHash.h"
#include "gameplay/GeneratePermutation.h"
#include "gameplay/rules/Lr2Gauge.h"
#include "gameplay/rules/Lr2HitValues.h"

#include <catch2/catch_test_macros.hpp>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QImage>
#include <QFile>
#include <QJsonArray>
#include <QScopeGuard>
#include <QThread>
#include <QTimer>
#include <QVideoFrameFormat>
#include <QUuid>
#include <QTest>
#include <atomic>

namespace {
void
ensureApplication()
{
    if (QCoreApplication::instance() == nullptr) {
        static int argc = 1;
        static char name[] = "ChartLoading.test";
        static char* argv[] = { name, nullptr };
        static QCoreApplication application(argc, argv);
    }
}

auto
playerData(scores::BmsScore* replay = nullptr)
  -> gameplay::ChartFactory::PlayerSpecificData
{
    return { .profile = nullptr,
             .gauges = {},
             .hitRules =
               gameplay::rules::HitRules{
                 gameplay::rules::lr2_timing_windows::judgeNormal(),
                 [](std::chrono::nanoseconds, gameplay::Judgement) {
                     return 2.0;
                 } },
             .replayedScore = replay,
             .noteOrderAlgorithm = profiles::NoteOrderAlgorithm::Normal,
             .noteOrderAlgorithmP2 = profiles::NoteOrderAlgorithm::Normal,
             .randomSeed = 0 };
}

auto
chart(const std::filesystem::path& directory)
  -> charts::ChartDataFactory::ChartComponents
{
    return charts::ChartDataFactory{}.loadChartData(
      "#TITLE Loading test\n#BPM 120\n#BMP01 image.png\n#00004:01\n#00111:01\n",
      directory / "chart.bms",
      [](auto range) { return range; });
}

template<typename Runner>
void
waitUntilReady(Runner& runner)
{
    QElapsedTimer timer;
    timer.start();
    while (runner.getStatus() == gameplay::ChartRunner::Loading &&
           timer.elapsed() < 5000) {
        QCoreApplication::processEvents();
        QThread::msleep(1);
    }
    REQUIRE(runner.getStatus() == gameplay::ChartRunner::Ready);
}
}

namespace audio {
struct AudioEngineTest
{
    static auto create(AudioEngine::InitContext init) -> AudioEngine
    {
        return AudioEngine(std::move(init));
    }

    static void checkOutput(AudioEngine& engine) { engine.checkOutput(); }
};
} // namespace audio

TEST_CASE("Audio selection keeps preferences and recovers during a chart",
          "[AudioEngine][ChartLoading]")
{
    ensureApplication();
    const auto organization = QCoreApplication::organizationName();
    const auto previous = qgetenv("RHYTHMGAME_AUDIO_BACKEND");
    QCoreApplication::setOrganizationName(QUuid::createUuid().toString());
    qunsetenv("RHYTHMGAME_AUDIO_BACKEND");
    const auto restore = qScopeGuard([&] {
        QSettings().clear();
        QCoreApplication::setOrganizationName(organization);
        if (previous.isNull()) {
            qunsetenv("RHYTHMGAME_AUDIO_BACKEND");
        } else {
            qputenv("RHYTHMGAME_AUDIO_BACKEND", previous);
        }
    });

    ma_backend enabled[MA_BACKEND_COUNT]{};
    size_t count{};
    REQUIRE(ma_get_enabled_backends(enabled, MA_BACKEND_COUNT, &count) ==
            MA_SUCCESS);
    std::vector<ma_backend> physical;
    for (size_t i = 0; i < count; ++i) {
        if (enabled[i] != ma_backend_null && enabled[i] != ma_backend_custom) {
            physical.push_back(enabled[i]);
        }
    }
    if (physical.empty()) {
        SKIP("No physical audio backend compiled in");
    }
    const auto preferred = physical.back();
    const auto name = QString::fromUtf8(ma_get_backend_name(preferred));
    const auto key = "audio/" + name + "/device";
    QSettings settings;
    settings.setValue("audio/backend", name);
    settings.setValue(key, "Headphones");

    // Use real miniaudio callbacks and clocks without needing host
    // hardware.
    std::atomic_bool available = false;
    std::atomic_int attempts = 0;
    struct Device
    {
        decltype(ma_context::callbacks.onDeviceInit) initialize{};
        std::atomic_bool connected = true;
        std::atomic_bool rejectNamed = false;
        std::atomic_int namedAttempts = 0;
        bool stallFirst = false;
        ma_device* opened = nullptr;
    } fake;
    bool allowOthers = false;
    auto init = [&](const ma_backend* backend,
                    ma_uint32,
                    const ma_context_config* config,
                    ma_context* context) -> ma_result {
        constexpr auto silent = ma_backend_null;
        if (*backend != silent) {
            ++attempts;
            if (*backend != preferred && !allowOthers) {
                return MA_NO_DEVICE;
            }
        }
        auto result = ma_context_init(&silent, 1, config, context);
        if (result == MA_SUCCESS && *backend == preferred) {
            context->pUserData = &fake;
            context->callbacks.onContextEnumerateDevices =
              [](ma_context* ctx,
                 ma_enum_devices_callback_proc callback,
                 void* data) {
                  ma_device_info speakers{};
                  std::memcpy(speakers.name, "Speakers", sizeof("Speakers"));
                  speakers.isDefault = MA_TRUE;
                  speakers.id.nullbackend = 1;
                  if (callback(ctx, ma_device_type_playback, &speakers, data) &&
                      static_cast<Device*>(ctx->pUserData)->connected) {
                      ma_device_info headphones{};
                      std::memcpy(
                        headphones.name, "Headphones", sizeof("Headphones"));
                      callback(ctx, ma_device_type_playback, &headphones, data);
                  }
                  return MA_SUCCESS;
              };
            if (!available) {
                context->callbacks.onDeviceInit = [](ma_device*,
                                                     const ma_device_config*,
                                                     ma_device_descriptor*,
                                                     ma_device_descriptor*) {
                    return MA_NO_DEVICE;
                };
            } else {
                fake.initialize = context->callbacks.onDeviceInit;
                context->callbacks.onDeviceInit =
                  [](ma_device* device,
                     const ma_device_config* cfg,
                     ma_device_descriptor* playback,
                     ma_device_descriptor* capture) {
                      auto* state =
                        static_cast<Device*>(device->pContext->pUserData);
                      if (cfg->playback.pDeviceID) {
                          ++state->namedAttempts;
                          if (state->rejectNamed) {
                              return MA_NO_DEVICE;
                          }
                      }
                      if (state->stallFirst && !state->opened) {
                          device->onData = [](ma_device* output,
                                              void* frames,
                                              const void*,
                                              ma_uint32 newCount) {
                              ma_silence_pcm_frames(frames,
                                                    newCount,
                                                    ma_format_f32,
                                                    output->playback.channels);
                          };
                      }
                      state->opened = device;
                      return state->initialize(device, cfg, playback, capture);
                  };
            }
        }
        return result;
    };

    SECTION("A rejected named device falls back to the same backend's default")
    {
        available = true;
        fake.rejectNamed = true;
        auto audio = audio::AudioEngineTest::create(init);
        CHECK(audio.getBackend() == name);
        CHECK(audio.getDevice().isEmpty());
        CHECK(attempts.load() == 1);
        CHECK(fake.namedAttempts.load() == 1);
        REQUIRE(
          QTest::qWaitFor([&] { return fake.namedAttempts.load() > 1; }, 3000));
        CHECK(audio.getDevice().isEmpty());
        fake.rejectNamed = false;
        CHECK(QTest::qWaitFor([&] { return audio.getDevice() == "Headphones"; },
                              3000));
    }
    SECTION("A working lower priority backend wins over silent playback")
    {
        if (physical.size() < 2) {
            SKIP("Only one physical backend compiled in");
        }
        allowOthers = true;
        auto audio = audio::AudioEngineTest::create(init);
        CHECK(audio.getBackend() == ma_get_backend_name(physical.front()));
        CHECK(attempts.load() == 2);
        available = true;
        REQUIRE(
          QTest::qWaitFor([&] { return audio.getBackend() == name; }, 3000));
        CHECK(audio.getDevice() == "Headphones");
    }
    SECTION("A named output can disconnect and return while the default works")
    {
        available = true;
        auto audio = audio::AudioEngineTest::create(init);
        REQUIRE(audio.getDevice() == "Headphones");
        auto* mixer = audio.getEngine();
        int changes = 0;
        QObject::connect(
          &audio, &audio::AudioEngine::deviceNamesChanged, [&] { ++changes; });
        fake.connected = false;
        REQUIRE(
          QTest::qWaitFor([&] { return audio.getDevice().isEmpty(); }, 3000));
        CHECK(audio.getBackend() == name);
        CHECK(audio.getDeviceNames() == QStringList{ "Speakers" });
        CHECK(changes == 1);
        CHECK(settings.value(key).toString() == "Headphones");
        fake.connected = true;
        REQUIRE(QTest::qWaitFor(
          [&] { return audio.getDevice() == "Headphones"; }, 3000));
        CHECK(audio.getEngine() == mixer);
        CHECK(audio.getDeviceNames().contains(audio.getDevice()));
        CHECK(changes == 2);
    }
    SECTION("A stopped device is reopened even when its name is unchanged")
    {
        available = true;
        auto audio = audio::AudioEngineTest::create(init);
        REQUIRE(fake.opened);
        REQUIRE(ma_device_stop(fake.opened) == MA_SUCCESS);
        REQUIRE(QTest::qWaitFor([&] { return fake.namedAttempts.load() >= 2; },
                                3000));
        CHECK(audio.getDevice() == "Headphones");
    }
    SECTION("A running device that stopped pulling mixer frames is replaced")
    {
        available = true;
        fake.stallFirst = true;
        auto audio = audio::AudioEngineTest::create(init);
        REQUIRE(audio.getDevice() == "Headphones");
        REQUIRE(QTest::qWaitFor([&] { return fake.namedAttempts.load() >= 2; },
                                4000));
        CHECK(audio.getDevice() == "Headphones");
    }
    SECTION("Adding an unrelated output refreshes the list without reopening")
    {
        available = true;
        fake.connected = false;
        settings.setValue(key, "");
        auto audio = audio::AudioEngineTest::create(init);
        REQUIRE(audio.getDeviceNames() == QStringList{ "Speakers" });
        fake.connected = true;
        REQUIRE(QTest::qWaitFor(
          [&] { return audio.getDeviceNames().contains("Headphones"); }, 3000));
        CHECK(audio.getDevice().isEmpty());
        CHECK(attempts.load() == 1);
        return;
    }
    SECTION("A device choice takes precedence over an in-flight restoration")
    {
        available = true;
        fake.connected = false;
        auto audio = audio::AudioEngineTest::create(init);
        REQUIRE(audio.getDevice().isEmpty());
        fake.connected = true;
        audio::AudioEngineTest::checkOutput(audio);
        audio.setDevice("");
        QCoreApplication::processEvents();
        CHECK(fake.namedAttempts.load() == 1);
        CHECK(audio.getDevice().isEmpty());
        CHECK(settings.value(key).toString().isEmpty());
        CHECK(audio.getDeviceNames().contains("Headphones"));
        QTest::qWait(1250);
        CHECK(fake.namedAttempts.load() == 1);
        CHECK(audio.getDevice().isEmpty());
        return;
    }
    SECTION("A manually enabled output can be lost and then recovered")
    {
        qputenv("RHYTHMGAME_AUDIO_BACKEND", "Null");
        available = true;
        auto audio = audio::AudioEngineTest::create(init);
        REQUIRE(audio.getBackend() == "Null");
        audio.setBackend(name);
        REQUIRE(audio.getBackend() == name);
        available = false;
        fake.connected = false;
        REQUIRE(
          QTest::qWaitFor([&] { return audio.getBackend() == "Null"; }, 3000));
        fake.connected = true;
        available = true;
        REQUIRE(
          QTest::qWaitFor([&] { return audio.getBackend() == name; }, 3000));
        CHECK(audio.getDevice() == "Headphones");
    }
    SECTION("A missing saved device stays saved")
    {
        settings.setValue(key, "Disconnected");
        available = true;
        auto audio = audio::AudioEngineTest::create(init);
        CHECK(audio.getBackend() == name);
        CHECK(audio.getDevice().isEmpty());
        CHECK(settings.value(key).toString() == "Disconnected");
        audio.setDevice("");
        CHECK(settings.value(key).toString().isEmpty());
        return;
    }
    SECTION("Selecting Null cancels automatic recovery")
    {
        auto audio = audio::AudioEngineTest::create(init);
        REQUIRE(audio.getBackend() == "Null");
        audio.setBackend("Null");
        const auto before = attempts.load();
        available = true;
        QTest::qWait(1250);
        CHECK(attempts.load() == before);
        CHECK(audio.getBackend() == "Null");
        CHECK(settings.value("audio/backend").toString() == "Null");
        return;
    }
    SECTION(
      "Playback recovers after a failed retry without restarting the chart")
    {
        auto audio = audio::AudioEngineTest::create(init);
        REQUIRE(audio.getBackend() == "Null");
        auto* mixer = audio.getEngine();
        const auto config =
          ma_waveform_config_init(ma_format_f32,
                                  2,
                                  static_cast<ma_uint32>(audio.getSampleRate()),
                                  ma_waveform_type_sine,
                                  0,
                                  440);
        ma_waveform wave{};
        REQUIRE(ma_waveform_init(&config, &wave) == MA_SUCCESS);
        const auto freeWave = qScopeGuard([&] { ma_waveform_uninit(&wave); });
        ma_sound sound{};
        REQUIRE(ma_sound_init_from_data_source(
                  mixer, &wave, 0, nullptr, &sound) == MA_SUCCESS);
        const auto freeSound = qScopeGuard([&] { ma_sound_uninit(&sound); });
        REQUIRE(ma_sound_start(&sound) == MA_SUCCESS);
        library::SongAssetStore assets;
        gameplay::ChartFactory factory(&audio, nullptr, &assets);
        QTemporaryDir directory;
        REQUIRE(directory.isValid());
        const auto runner =
          factory.createChart(chart(support::qStringToPath(directory.path())),
                              playerData(),
                              std::nullopt,
                              2.0);
        waitUntilReady(*runner);
        runner->start();
        const auto before = attempts.load();
        REQUIRE(
          QTest::qWaitFor([&] { return attempts.load() >= before * 2; }, 3000));
        CHECK(audio.getBackend() == "Null");
        const auto cursor = ma_engine_get_time_in_pcm_frames(mixer);
        REQUIRE(cursor > 0);
        available = true;
        REQUIRE(
          QTest::qWaitFor([&] { return audio.getBackend() == name; }, 3000));
        CHECK(audio.getDevice() == settings.value(key).toString());
        CHECK(audio.getEngine() == mixer);
        CHECK(ma_engine_get_time_in_pcm_frames(mixer) > cursor);
        const auto recovered = ma_engine_get_time_in_pcm_frames(mixer);
        CHECK(QTest::qWaitFor(
          [&] { return ma_engine_get_time_in_pcm_frames(mixer) > recovered; },
          1000));
        CHECK(runner->getStatus() == gameplay::ChartRunner::Running);
    }
    CHECK(settings.value("audio/backend").toString() == name);
    CHECK(settings.value(key).toString() == "Headphones");
}

TEST_CASE("Chart loading reaches ready with image BGA and both players",
          "[ChartLoading]")
{
    ensureApplication();
    qputenv("RHYTHMGAME_AUDIO_BACKEND", "Null");
    audio::AudioEngine engine;
    library::SongAssetStore assets;
    gameplay::ChartFactory factory(&engine, nullptr, &assets);
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    QImage image(256, 256, QImage::Format_RGBA8888);
    image.fill(Qt::blue);
    REQUIRE(image.save(directory.filePath("image.png")));
    const auto runner =
      factory.createChart(chart(support::qStringToPath(directory.path())),
                          playerData(),
                          playerData(),
                          2.0);
    waitUntilReady(*runner);
    REQUIRE(runner->getBga());
    CHECK(runner->getPlayer1()->getStatus() == gameplay::ChartRunner::Ready);
    CHECK(runner->getPlayer2()->getStatus() == gameplay::ChartRunner::Ready);
}

TEST_CASE("Keys held across chart start release without scoring",
          "[ChartLoading]")
{
    using gameplay::ChartRunner;
    using enum ChartRunner::EventType;
    ensureApplication();
    qputenv("RHYTHMGAME_AUDIO_BACKEND", "Null");
    audio::AudioEngine engine;
    library::SongAssetStore assets;
    gameplay::ChartFactory factory(&engine, nullptr, &assets);
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const auto runner =
      factory.createChart(chart(support::qStringToPath(directory.path())),
                          playerData(),
                          std::nullopt,
                          2.0);
    auto* player = runner->getPlayer1();
    const auto columns = player->getState()->getColumnStates();
    runner->passKey(input::BmsKey::Col11, KeyPress, 0);
    waitUntilReady(*runner);
    runner->passKey(input::BmsKey::Col12, KeyPress, 0);
    runner->start();
    REQUIRE(runner->getStatus() == ChartRunner::Running);
    REQUIRE(columns[0]->isPressed());
    REQUIRE(columns[1]->isPressed());

    runner->passKey(input::BmsKey::Col11, KeyRelease, 0);
    CHECK_FALSE(columns[0]->isPressed());
    CHECK(columns[1]->isPressed());
    runner->passKey(input::BmsKey::Col12, KeyRelease, 0);
    CHECK_FALSE(columns[1]->isPressed());
    CHECK(player->getScore()->getReplayData()->getHitEvents().isEmpty());

    const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now().time_since_epoch())
                       .count();
    runner->passKey(input::BmsKey::Col11, KeyPress, now);
    CHECK(columns[0]->isPressed());
    runner->passKey(input::BmsKey::Col11, KeyRelease, now + 1);
    CHECK_FALSE(columns[0]->isPressed());
    CHECK(player->getScore()->getReplayData()->getHitEvents().size() == 2);
}

TEST_CASE("Cancelling chart loading does not wait for GUI callbacks",
          "[ChartLoading]")
{
    ensureApplication();
    qputenv("RHYTHMGAME_AUDIO_BACKEND", "Null");
    audio::AudioEngine engine;
    library::SongAssetStore assets;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    QElapsedTimer elapsed;
    elapsed.start();
    {
        gameplay::ChartFactory factory(&engine, nullptr, &assets);
        auto runner =
          factory.createChart(chart(support::qStringToPath(directory.path())),
                              playerData(),
                              std::nullopt,
                              2.0);
        // Allow the worker to queue video setup without dispatching GUI
        // events.
        QThread::msleep(50);
        runner.reset();
    }
    CHECK(elapsed.elapsed() < 5000);
    QCoreApplication::processEvents();
}

TEST_CASE("Video BGA loading accepts cancellation during media setup",
          "[ChartLoading]")
{
    ensureApplication();
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    std::stop_source stop;
    QTimer cancellation;
    cancellation.setSingleShot(true);
    QObject::connect(
      &cancellation, &QTimer::timeout, [&] { stop.request_stop(); });
    cancellation.start(0);
    const auto video = gameplay::loadBmpVideo(
      support::qStringToPath(directory.filePath("missing.mp4")),
      stop.get_token());
    CHECK_FALSE(video);
    // FFmpeg loads asynchronously, so the timer fires in the media wait
    // loop.
    CHECK(stop.stop_requested());
}

TEST_CASE("Replay remains valid after its source score is destroyed",
          "[ChartLoading][BmsScore]")
{
    ensureApplication();
    qputenv("RHYTHMGAME_AUDIO_BACKEND", "Null");
    audio::AudioEngine engine;
    library::SongAssetStore assets;
    gameplay::ChartFactory factory(&engine, nullptr, &assets);
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const auto path = support::qStringToPath(directory.path());
    auto components = chart(path);
    components.bmps.clear();
    const auto original =
      factory.createChart(components, playerData(), std::nullopt, 2.0);
    auto* live = original->getPlayer1()->getScore();
    auto result = live->getResult();
    auto replay = std::make_unique<scores::BmsReplayData>(
      QList<gameplay::HitEvent>{
        gameplay::HitEvent{ 0,
                            input::BmsKey::Col11,
                            0,
                            2'000'000'000,
                            std::nullopt,
                            gameplay::HitEvent::Action::Press,
                            true } },
      result->getGuid());
    auto source = std::make_unique<scores::BmsScore>(
      std::move(result), std::move(replay), live->getGaugeHistory());
    source->setSubmissionState(scores::BmsScore::SubmissionState::Submitted);
    const auto expected = source->getReplayData()->toJsonArray();
    const auto runner = factory.createChart(
      components, playerData(source.get()), std::nullopt, 2.0);
    auto* player = qobject_cast<gameplay::RePlayer*>(runner->getPlayer1());
    REQUIRE(player);
    REQUIRE(player->getReplayedScore() != source.get());
    source.reset();
    waitUntilReady(*runner);
    CHECK(player->getReplayedScore()->getReplayData()->toJsonArray() ==
          expected);
    CHECK(player->getReplayedScore()->getSubmissionState() ==
          scores::BmsScore::SubmissionState::Submitted);
    player->update(std::chrono::seconds(2), false);
    CHECK(!player->getScore()->getReplayData()->getHitEvents().empty());
}

TEST_CASE("Course replay owns the scores for stages loaded later",
          "[ChartLoading][BmsScore]")
{
    ensureApplication();
    qputenv("RHYTHMGAME_AUDIO_BACKEND", "Null");
    audio::AudioEngine engine;
    library::SongAssetStore assets;
    gameplay::ChartFactory factory(&engine, nullptr, &assets);
    charts::ChartDataFactory dataFactory;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const auto root = support::qStringToPath(directory.path());
    db::SqliteCppDb database(root / "songs.sqlite");
    db::defineDb(database);
    QNetworkAccessManager network;
    profiles::Profile profile(root / "songs.sqlite",
                              root / "profile.sqlite",
                              {},
                              {},
                              &network,
                              &assets);
    QFile file(directory.filePath("course.bms"));
    REQUIRE(file.open(QIODevice::WriteOnly));
    REQUIRE(file.write("#TITLE Course replay\n#BPM 120\n#00111:01\n") > 0);
    file.close();
    auto components = dataFactory.loadChartData(
      root / "course.bms", [](auto range) { return range; });
    components.chartData->save(database);
    const auto seed =
      factory.createChart(components, playerData(), std::nullopt, 2.0);
    auto* live = seed->getPlayer1()->getScore();
    auto stages = QList<scores::BmsScore*>{};
    for (int stage = 0; stage < 2; ++stage) {
        stages.append(new scores::BmsScore(
          live->getResult(), live->getReplayData(), live->getGaugeHistory()));
    }
    library::Course course{ .db = &database,
                            .name = "Replay course",
                            .md5s = { components.chartData->getMd5(),
                                      components.chartData->getMd5() },
                            .paths = { directory.filePath("course.bms"),
                                       directory.filePath("course.bms") } };
    auto source = scores::BmsScoreCourse::fromScores(
      std::make_unique<scores::BmsResultCourse>(
        "course-guid", course.getIdentifier(), stages, "DAN", 0, QStringList{}),
      stages);
    gameplay::ChartLoader loader(
      nullptr,
      nullptr,
      &dataFactory,
      &assets,
      [](std::chrono::nanoseconds, gameplay::Judgement) { return 2.0; },
      [](auto*, double, int) { return QList<gameplay::rules::BmsGauge*>{}; },
      [](auto*, const auto&) { return QList<gameplay::rules::BmsGauge*>{}; },
      {},
      &factory,
      &database);
    SECTION("A saved partial course cannot supply a replay or note pattern")
    {
        QList<scores::BmsScore*> partialStages{
            source->getScores().front()->clone().release()
        };
        auto partial = scores::BmsScoreCourse::fromScores(
          std::make_unique<scores::BmsResultCourse>("partial",
                                                    course.getIdentifier(),
                                                    partialStages,
                                                    "FAILED",
                                                    0,
                                                    QStringList{}),
          partialStages);
        for (const bool replay : { false, true }) {
            CHECK_FALSE(loader.loadCourse(course,
                                          &profile,
                                          false,
                                          replay,
                                          partial.get(),
                                          nullptr,
                                          false,
                                          false,
                                          nullptr));
        }
        return;
    }
    SECTION("Course mirror constraint preserves only permitted Mirror")
    {
        profile.getVars()->getGeneralVars()->setNoteOrderAlgorithm(
          profiles::NoteOrderAlgorithm::Mirror);
        for (const bool allowed : { false, true }) {
            course.constraints =
              allowed ? QStringList{ "grade_mirror" } : QStringList{};
            auto manual = std::unique_ptr<gameplay::CourseRunner>(
              loader.loadCourse(course,
                                &profile,
                                false,
                                false,
                                nullptr,
                                nullptr,
                                false,
                                false,
                                nullptr));
            REQUIRE(manual);
            CHECK(manual->getPlayer1()->getScore()->getNoteOrderAlgorithm() ==
                  (allowed ? profiles::NoteOrderAlgorithm::Mirror
                           : profiles::NoteOrderAlgorithm::Normal));
        }
        return;
    }
    SECTION("A complete course retains the later stages") {}
    auto runner =
      std::unique_ptr<gameplay::CourseRunner>(loader.loadCourse(course,
                                                                &profile,
                                                                false,
                                                                true,
                                                                source.get(),
                                                                nullptr,
                                                                false,
                                                                false,
                                                                nullptr));
    REQUIRE(runner);
    source.reset();
    waitUntilReady(*runner);
    REQUIRE(qobject_cast<gameplay::RePlayer*>(runner->getPlayer1()));
    runner->proceed();
    CHECK(runner->getCurrentChartIndex() == 1);
    waitUntilReady(*runner);
    auto* second = qobject_cast<gameplay::RePlayer*>(runner->getPlayer1());
    REQUIRE(second);
    CHECK(second->getReplayedScore()->getResult()->getMd5() == course.md5s[1]);
    runner.reset();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

TEST_CASE("BGA restores its frame or movie when its video sink is replaced",
          "[ChartLoading][Bga]")
{
    ensureApplication();
    QVideoSink first;
    QVideoSink second;
    SECTION("Still image and detach")
    {
        QVideoFrame image(
          QVideoFrameFormat(QSize(8, 8), QVideoFrameFormat::Format_RGBA8888));
        gameplay::Bga bga({}, { { std::chrono::nanoseconds(0), &image } });
        bga.setVideoSink(&first);
        bga.update(std::chrono::nanoseconds(1));
        CHECK(first.videoFrame().isValid());
        bga.setVideoSink(nullptr);
        bga.setVideoSink(&second);
        CHECK(second.videoFrame().size() == QSize(8, 8));
    }
    SECTION("Multiple destinations share the current and subsequent frames")
    {
        QVideoFrame a(
          QVideoFrameFormat(QSize(8, 8), QVideoFrameFormat::Format_RGBA8888));
        QVideoFrame b(
          QVideoFrameFormat(QSize(16, 16), QVideoFrameFormat::Format_RGBA8888));
        gameplay::Bga bga({},
                          { { std::chrono::nanoseconds(0), &a },
                            { std::chrono::nanoseconds(10), &b } });
        bga.addVideoSink(&first);
        bga.update(std::chrono::nanoseconds(1));
        bga.addVideoSink(&second);
        CHECK(second.videoFrame().size() == a.size());
        bga.removeVideoSink(&first);
        bga.update(std::chrono::nanoseconds(11));
        CHECK(first.videoFrame().size() == a.size());
        CHECK(second.videoFrame().size() == b.size());
        bga.removeVideoSink(&second);
        CHECK_FALSE(bga.getVideoSink());
        {
            QVideoSink temporary;
            bga.addVideoSink(&temporary);
            CHECK(temporary.videoFrame().size() == b.size());
        }
        CHECK_FALSE(bga.getVideoSink());
    }
    SECTION("Movie playback keeps one decoder output while panels change")
    {
        QMediaPlayer movie;
        gameplay::Bga bga({ { std::chrono::nanoseconds(0), &movie } }, {});
        bga.addVideoSink(&first);
        bga.update(std::chrono::nanoseconds(1));
        auto* source = movie.videoSink();
        REQUIRE(source);
        bga.addVideoSink(&second);
        QVideoFrame frame(
          QVideoFrameFormat(QSize(12, 12), QVideoFrameFormat::Format_RGBA8888));
        source->setVideoFrame(frame);
        CHECK(first.videoFrame().size() == frame.size());
        CHECK(second.videoFrame().size() == frame.size());
        bga.removeVideoSink(&first);
        CHECK(movie.videoSink() == source);
        bga.removeVideoSink(&second);
        CHECK_FALSE(movie.videoSink());
    }
    SECTION("Current movie")
    {
        QMediaPlayer movie;
        gameplay::Bga bga({ { std::chrono::nanoseconds(0), &movie } }, {});
        bga.setVideoSink(&first);
        bga.update(std::chrono::nanoseconds(1));
        CHECK(movie.videoSink() == &first);
        bga.setVideoSink(&second);
        CHECK(movie.videoSink() == &second);
    }
}

TEST_CASE("Chart metadata lookup accepts MD5 and SHA256 identifiers together",
          "[ChartLoading][ChartLoader]")
{
    ensureApplication();
    QTemporaryDir directory;
    const auto root = support::qStringToPath(directory.path());
    db::SqliteCppDb database(root / "songs.sqlite");
    db::defineDb(database);
    charts::ChartDataFactory factory;
    library::SongAssetStore assets;
    const auto path = directory.filePath(QString::fromUtf8("chart # 音.bms"));
    QFile file(path);
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write("#TITLE Lookup\n#BPM 120\n#00111:01\n");
    file.close();
    auto chart = factory.loadChartData(support::qStringToPath(path),
                                       [](auto) { return 1; });
    chart.chartData->save(database);
    gameplay::ChartLoader loader(
      nullptr, nullptr, &factory, &assets, {}, {}, {}, {}, nullptr, &database);
    const auto md5 = chart.chartData->getMd5();
    const auto sha = chart.chartData->getSha256();
    const auto results = loader.loadChartDataFromDb(
      { md5.toLower(), "SHA256/" + sha.toLower(), "missing" });
    const auto cleanup = qScopeGuard([&] {
        for (const auto& result : results) {
            delete result.value<charts::ChartData*>();
        }
    });
    REQUIRE(results.size() == 2);
    CHECK(results.value(md5).value<charts::ChartData*>()->getSha256() == sha);
    CHECK(
      results.value("sha256/" + sha).value<charts::ChartData*>()->getMd5() ==
      md5);
    const std::unique_ptr<charts::ChartData> byFile(
      loader.loadChartData(QUrl::fromLocalFile(path).toString()));
    REQUIRE(byFile);
    CHECK(byFile->getMd5() == md5);
}

TEST_CASE("PMS maps nine buttons without a scratch, including sparse charts",
          "[pms]")
{
    using namespace charts;
    auto load = [](auto bytes, auto path) {
        return charts::ChartDataFactory{}.loadChartData(
          bytes, path, [](auto) { return 1; });
    };
    auto chart =
      load("#BPM 120\n#RANK 2\n#00111:01\n#00112:02\n#00113:03\n#00114:04\n"
           "#00115:05\n#00122:06\n#00123:07\n#00124:08\n#00125:09\n#00265:01\n#"
           "00365:01\n"
           "#004E4:02\n#00542:01\n#00616:01\n",
           "chart.PMS");
    CHECK(chart.chartData->getKeymode() == ChartData::Keymode::K9);
    CHECK(chart.chartData->getNormalNoteCount() == 9);
    CHECK(chart.chartData->getLnCount() == 1);
    CHECK(chart.chartData->getScratchCount() == 0);
    CHECK(chart.chartData->getMineCount() == 1);
    CHECK(chart.chartData->getTotal() == 260);
    auto& lanes = chart.notesData.notes;
    for (int i = 0; i < 9; ++i) {
        auto col = i < 7 ? i : i + 1;
        REQUIRE_FALSE(lanes[static_cast<std::size_t>(col)].empty());
        CHECK(lanes[static_cast<std::size_t>(col)].front().sound == i + 1);
    }
    CHECK(lanes[5].size() == 2);
    auto mirror = gameplay::shufflePopn(
      lanes, profiles::NoteOrderAlgorithm::Mirror, 0, nullptr);
    CHECK(mirror.columns == QList<int>{ 8, 7, 6, 5, 4, 3, 2, 1, 0 });
    CHECK(lanes[0].size() == 3);
    CHECK(lanes[7].empty());
    auto sparse = load("#BPM 120\n#RANK 4\n#00113:01\n", "sparse.pms");
    CHECK(sparse.chartData->getKeymode() == ChartData::Keymode::K9);
    CHECK(sparse.chartData->getRank() == 133);
    auto bmson = load(
      R"({"version":"1.0.0","info":{"mode_hint":"popn-9k","init_bpm":120,"resolution":240},"sound_channels":[{"name":"a.wav","notes":[{"x":8,"y":0,"l":0},{"x":9,"y":240,"l":0}]}]})",
      "chart.bmson");
    CHECK(bmson.chartData->getKeymode() == ChartData::Keymode::K9);
    CHECK(bmson.chartData->getRank() == 100);
    CHECK(bmson.notesData.notes[8].size() == 1);
    CHECK(bmson.notesData.notes[9].size() == 1);
}

TEST_CASE("PMS tap and release boundaries match beatoraja at every BMS rank",
          "[pms]")
{
    using namespace gameplay;
    using namespace std::chrono_literals;
    using rules::HitRules;
    // JudgeProperty.PMS.getJudgeWindow at 100% window rates, in
    // microseconds.
    struct Windows
    {
        int great, good, endGreat, endGood;
    };
    constexpr Windows expected[] = { { 20000, 38610, 120000, 120000 },
                                     { 25000, 58500, 120000, 120000 },
                                     { 35000, 81900, 120000, 151900 },
                                     { 50000, 117000, 150000, 217000 },
                                     { 66500, 155610, 199500, 283000 } };
    for (int rank = 0; rank < 5; ++rank) {
        CAPTURE(rank);
        const auto chart = charts::ChartDataFactory{}.loadChartData(
          "#BPM 120\n#RANK " + std::to_string(rank) + "\n#00111:01\n",
          "a.pms",
          [](auto) { return 1; });
        auto windows = gameplay::rules::timingWindowsFromHash(
          chart.chartData->getTimingWindowsHash());
        const auto [great, good, endGreat, endGood] = expected[rank];
        for (auto sign : { -1, 1 }) {
            for (auto us :
                 { 20000, 20001, great, great + 1, good, good + 1, 183000 }) {
                auto it = windows.find(sign * us * 1us);
                REQUIRE(it != windows.end());
                CHECK(it->second == (us <= 20000   ? Judgement::Perfect
                                     : us <= great ? Judgement::Great
                                     : us <= good  ? Judgement::Good
                                                   : Judgement::Bad));
            }
        }
        for (auto us :
             { 120000, 120001, endGreat, endGreat + 1, endGood, endGood + 1 }) {
            HitRules judge(windows,
                           rules::lr2_hit_values::getLr2HitValue,
                           chart.chartData->getRank());
            std::vector<HitRules::Note> notes{
                { nullptr, 1s, HitRules::NoteType::LnBegin, 0 },
                { nullptr, 2s, HitRules::NoteType::LnEnd, 1 }
            };
            judge.press(notes, 0, 1s);
            auto released = judge.release(notes, 0, 2s - us * 1us);
            auto end = judge.processMisses(notes, 0, 2001ms);
            if (us <= endGood) {
                CHECK(end.empty());
                CHECK(released.getJudgement() ==
                      int(us <= 120000     ? Judgement::Perfect
                          : us <= endGreat ? Judgement::Great
                                           : Judgement::Good));
            } else {
                CHECK_FALSE(released.getPointsOptional());
                REQUIRE(end.size() == 1);
                CHECK(end.front().getJudgement() ==
                      int(us < 200000 ? Judgement::Perfect : Judgement::Bad));
            }
        }
    }
}

TEST_CASE("PMS uses the last valid rank tag and scales DEFEXRANK from Normal",
          "[pms]")
{
    const auto load = [](const std::string& tags, const char* path = "a.pms") {
        return charts::ChartDataFactory{}.loadChartData(
          "#BPM 120\n" + tags + "\n#00111:01\n", path, [](auto) { return 1; });
    };
    CHECK(load("").chartData->getRank() == 70);
    CHECK(load("#DEFEXRANK 100").chartData->getRank() == 70);
    CHECK(load("#DEFEXRANK 115\n#RANK 3").chartData->getRank() == 100);
    CHECK(load("#RANK 3\n#DEFEXRANK 115").chartData->getRank() == 80);
    CHECK(load("#DEFEXRANK 1").chartData->getRank() == 0);
    for (auto invalid : { "#RANK 5",
                          "#RANK 2.5",
                          "#DEFEXRANK 0",
                          "#DEFEXRANK -1",
                          "#DEFEXRANK 115.5",
                          "#DEFEXRANK 100.0",
                          "#DEFEXRANK 115x" }) {
        CAPTURE(invalid);
        CHECK(load(std::string("#RANK 4\n") + invalid).chartData->getRank() ==
              133);
    }
    const auto chart = load("#DEFEXRANK 115");
    const auto windows = chart.chartData->getTimingWindowsHash();
    using gameplay::Judgement;
    CHECK(windows.value(Judgement::Great).second == 40'000'000);
    CHECK(windows.value(Judgement::Good).second == 93'600'000);
    CHECK(load("#DEFEXRANK 115.5", "a.bms").chartData->getRank() == 115);
}

TEST_CASE("Popn BMSON accepts legacy rank indices and direct percentages",
          "[pms]")
{
    const auto rank = [](const std::string& value) {
        const auto chart = charts::ChartDataFactory{}.loadChartData(
          R"({"version":"1.0.0","info":{"mode_hint":"popn-9k","judge_rank":)" +
            value +
            R"(,"init_bpm":120,"resolution":240},"sound_channels":[{"name":"a.wav","notes":[{"x":8,"y":0,"l":0}]}]})",
          "a.bmson",
          [](auto) { return 1; });
        return chart.chartData->getRank();
    };
    CHECK(rank("-1") == 70);
    CHECK(rank("0") == 33);
    CHECK(rank("1") == 50);
    CHECK(rank("2") == 70);
    CHECK(rank("3") == 100);
    CHECK(rank("4") == 133);
    CHECK(rank("5") == 5);
    CHECK(rank("100") == 100);
    CHECK(rank("115.5") == 115);
}

TEST_CASE("DEFEXRANK accepts full-width spaces in Shift-JIS and UTF-8", "[pms]")
{
    for (const auto separator : { " ", "\x81\x40", "\xe3\x80\x80" }) {
        const auto bytes = std::string("#BPM 120\n#RANK 3\n#DEFEXRANK") +
                           separator + "115\n#00111:01\n";
        auto chart = charts::ChartDataFactory{}.loadChartData(
          bytes, "a.pms", [](auto) { return 1; });
        CHECK(chart.chartData->getRank() == 80);
    }
}

TEST_CASE("OpenLR2 mines require a fresh press strictly inside GREAT",
          "[mines]")
{
    using namespace gameplay;
    using namespace std::chrono_literals;
    using rules::HitRules;
    constexpr auto great = std::array{ 24ms, 30ms, 40ms, 60ms };
    for (int rank = 0; rank < 4; ++rank) {
        CAPTURE(rank);
        const auto bytes = std::string("#BPM 120\n#RANK ") +
                           std::to_string(rank) + "\n#00111:01\n";
        auto chart = charts::ChartDataFactory{}.loadChartData(
          bytes, "a.bms", [](auto) { return 1; });
        HitRules judge(gameplay::rules::timingWindowsFromHash(
                         chart.chartData->getTimingWindowsHash()),
                       rules::lr2_hit_values::getLr2HitValue);
        std::vector<HitRules::Mine> mines{ { -0.03, 1s, 0 }, { -0.01, 2s, 2 } };
        std::vector<HitRules::Note> notes{
            { nullptr, 1001ms, HitRules::NoteType::Normal, 1 }
        };
        const auto press = [&](auto time) {
            return judge.press(notes, 0, time, input::BmsKey::Col11, mines)
              .front();
        };
        CHECK_FALSE(press(1s - great[static_cast<std::size_t>(rank)])
                      .getPointsOptional());
        CHECK(judge
                .processMines(mines,
                              0,
                              1s - great[static_cast<std::size_t>(rank)],
                              true,
                              nullptr,
                              notes)
                .empty());
        judge.release(
          notes, 0, 1s - great[static_cast<std::size_t>(rank)] + 1us);
        const auto hit =
          press(1s - great[static_cast<std::size_t>(rank)] + 2us);
        CHECK(hit.getJudgement() == int(Judgement::MineHit));
        CHECK(hit.getAction() == HitEvent::Action::Press);
        CHECK_FALSE(notes.front().hit);
        judge.release(notes, 0, 999ms);
        CHECK(
          judge.processMines(mines, 0, 1s + 1us, true, nullptr, notes).empty());
        CHECK(press(1001ms).getJudgement() == int(Judgement::Perfect));
        judge.release(notes, 0, 1010ms);
        judge.processMisses(notes, 0, 1100ms);
        CHECK(press(2s).getJudgement() == int(Judgement::MineHit));
    }
}

TEST_CASE("BMS mines resolve once and deduct raw points without breaking combo",
          "[mines]")
{
    using namespace gameplay;
    using namespace std::chrono_literals;
    auto chart = charts::ChartDataFactory{}.loadChartData(
      "#BPM 120\n#00011:0001\n#001D1:03\n#002D1:01\n#003D1:02\n"
      "#004D1:04\n#005D1:ZZ\n",
      "a.bms",
      [](auto) { return 1; });
    REQUIRE(chart.chartData->getMineCount() == 5);
    auto gauges = rules::Lr2Gauge::getGauges(200, 100);
    auto* normal = gauges[3].release();
    auto* hard = gauges[2].release();
    BmsLiveScore score(1,
                       0,
                       0,
                       0,
                       5,
                       1,
                       2,
                       { normal, hard },
                       {},
                       {},
                       {},
                       {},
                       {},
                       0,
                       0,
                       {},
                       {},
                       chart.chartData->getKeymode(),
                       0);
    BmsGameReferee referee(
      chart.notesData.notes,
      {},
      {},
      {},
      nullptr,
      &score,
      {},
      rules::HitRules(gameplay::rules::timingWindowsFromHash(
                        chart.chartData->getTimingWindowsHash()),
                      rules::lr2_hit_values::getLr2HitValue));
    constexpr auto key = input::BmsKey::Col11;
    referee.passPressed(1s, key);
    referee.passReleased(1010ms, key);
    CHECK(normal->getGauge() == 22);
    referee.passPressed(1850ms, key);
    referee.update(1950ms);
    referee.passReleased(1990ms, key);
    referee.passPressed(2010ms, key);
    referee.passReleased(2020ms, key);
    CHECK(score.getMineHits() == 0);
    referee.passPressed(3990ms, key);
    CHECK(normal->getGauge() == 21);
    referee.update(4050ms);
    referee.passReleased(4100ms, key);
    CHECK(score.getMineHits() == 1);
    referee.passPressed(5700ms, key);
    referee.update(5999ms);
    CHECK(normal->getGauge() == 21);
    referee.passReleased(6001ms, key);
    CHECK(normal->getGauge() == 19);
    referee.passPressed(8s, key);
    CHECK(normal->getGauge() == 15);
    referee.update(10001ms);
    CHECK(normal->getGauge() == 2);
    CHECK(hard->getGauge() == 0);
    CHECK(score.getMineHits() == 4);
    CHECK(score.judgementCount(int(Judgement::EmptyPoor)) == 4);
    CHECK(score.getCombo() == 1);
    CHECK(score.getPoints() == 2);
}

TEST_CASE("PMS mines sample the lane at passage and deduct raw damage", "[pms]")
{
    using namespace gameplay;
    using namespace charts;
    using namespace std::chrono_literals;
    auto chart = charts::ChartDataFactory{}.loadChartData(
      "#BPM 120\n#001D1:03\n#002D1:01\n#003D1:02\n#004D1:04\n#00512:01\n",
      "a.pms",
      [](auto) { return 1; });
    REQUIRE(chart.chartData->getMineCount() == 4);
    auto gauges = rules::Lr2Gauge::getPopnGauges(260, 1);
    auto* normal = gauges[3].release();
    BmsLiveScore score(1,
                       0,
                       0,
                       0,
                       4,
                       1,
                       2,
                       { normal },
                       {},
                       {},
                       {},
                       {},
                       {},
                       0,
                       0,
                       {},
                       {},
                       ChartData::Keymode::K9,
                       0);
    BmsGameReferee referee(
      chart.notesData.notes,
      {},
      {},
      {},
      nullptr,
      &score,
      {},
      rules::HitRules(gameplay::rules::timingWindowsFromHash(
                        chart.chartData->getTimingWindowsHash()),
                      rules::lr2_hit_values::getLr2HitValue,
                      chart.chartData->getRank()));
    constexpr auto key = input::BmsKey::Col11;
    referee.passPressed(1990ms, key);
    referee.passReleased(2010ms, key);
    CHECK(normal->getGauge() == 27);
    referee.update(4s);
    referee.passPressed(4s, key);
    referee.passReleased(4001ms, key);
    CHECK(normal->getGauge() == 26);
    referee.passPressed(5990ms, key);
    referee.update(6s);
    referee.passReleased(6s, key);
    referee.passPressed(8001ms, key);
    referee.update(8100ms);
    CHECK(normal->getGauge() == 26);
    CHECK(score.getMineHits() == 2);
    CHECK(score.judgementCount(int(Judgement::EmptyPoor)) == 0);
}

TEST_CASE("PMS scores an active LN independently of an earlier missed tap",
          "[pms]")
{
    using namespace gameplay;
    using namespace charts;
    using namespace std::chrono_literals;
    auto chart = charts::ChartDataFactory{}.loadChartData(
      "#BPM 120\n#00111:01\n#00251:01\n#00351:01\n", "a.pms", [](auto) {
          return 1;
      });
    auto& lane = chart.notesData.notes[0];
    REQUIRE(lane.size() == 3);
    lane[0].time.timestamp = 1s;
    lane[1].time.timestamp = 1100ms;
    auto gauges = rules::Lr2Gauge::getPopnGauges(260, 100);
    auto* normal = gauges[3].release();
    BmsLiveScore score(1,
                       0,
                       1,
                       0,
                       0,
                       2,
                       2,
                       { normal },
                       {},
                       {},
                       {},
                       {},
                       {},
                       0,
                       0,
                       {},
                       {},
                       ChartData::Keymode::K9,
                       0);
    auto start = [&](std::chrono::nanoseconds tail) {
        lane[2].time.timestamp = tail;
        BmsGameReferee referee(
          chart.notesData.notes,
          {},
          {},
          {},
          nullptr,
          &score,
          {},
          rules::HitRules(gameplay::rules::timingWindowsFromHash(
                            chart.chartData->getTimingWindowsHash()),
                          rules::lr2_hit_values::getLr2HitValue,
                          chart.chartData->getRank()));
        referee.passPressed(1100ms, input::BmsKey::Col11);
        CHECK(score.getPoints() == 0);
        CHECK(score.getCombo() == 0);
        CHECK(score.getMaxPointsNow() == 0);
        CHECK(normal->getGauge() == 30);
        return referee;
    };
    SECTION("dropping the hold before the tap times out still costs BAD")
    {
        auto referee = start(2100ms);
        referee.passReleased(1101ms, input::BmsKey::Col11);
        referee.update(1300ms);
        CHECK(normal->getGauge() == 24);
        referee.update(1301ms);
        CHECK(normal->getGauge() == 22);
        referee.update(2200ms);
        CHECK(score.getPoints() == 0);
        CHECK(score.getMaxPointsNow() == 4);
    }
    SECTION("a short hold resolves while the earlier tap is still pending")
    {
        auto referee = start(1150ms);
        referee.update(1151ms);
        CHECK(score.getPoints() == 2);
        CHECK(score.getCombo() == 1);
        CHECK(normal->getGauge() == 32.6);
        referee.update(1200ms);
        CHECK(score.getCombo() == 0);
        CHECK(score.getMaxPointsNow() == 4);
    }
    SECTION("a valid early release scores GOOD immediately in 0.8.9")
    {
        auto referee = start(2100ms);
        referee.update(1200ms);
        referee.passReleased(1960ms, input::BmsKey::Col11);
        CHECK(score.getCombo() == 1);
        CHECK(score.getMaxPointsNow() == 4);
        CHECK(normal->getGauge() == 25.3);
        referee.passPressed(1990ms, input::BmsKey::Col11);
        referee.update(2101ms);
        CHECK(score.getPoints() == 0);
        CHECK(score.getCombo() == 1);
    }
    SECTION("0.8.9 retains the head if the tail beats the BAD deadline")
    {
        auto referee = start(2100ms);
        referee.update(1200ms);
        referee.passReleased(1930ms, input::BmsKey::Col11);
        CHECK(score.getCombo() == 0);
        referee.update(2101ms);
        CHECK(score.getPoints() == 2);
        CHECK(score.getCombo() == 1);
        CHECK(normal->getGauge() == 26.6);
    }
    SECTION("batched judgements apply the miss before the later tail")
    {
        auto referee = start(1200ms);
        referee.update(1210ms);
        CHECK(score.getPoints() == 2);
        CHECK(score.getCombo() == 1);
        CHECK(score.getMaxPointsNow() == 4);
    }
}

TEST_CASE("PMS judgements permit recovery from one penalty and LN regrabs",
          "[pms]")
{
    using namespace gameplay;
    using namespace std::chrono_literals;
    using rules::HitRules;
    auto chart = charts::ChartDataFactory{}.loadChartData(
      "#BPM 120\n#RANK 2\n#00111:01\n", "a.pms", [](auto) { return 1; });
    auto windows = chart.chartData->getTimingWindowsHash();
    CHECK(windows[Judgement::Perfect].second == 20000000);
    CHECK(windows[Judgement::Great].second == 35000000);
    CHECK(windows[Judgement::Good].second == 81900000);
    HitRules judge(gameplay::rules::timingWindowsFromHash(windows),
                   rules::lr2_hit_values::getLr2HitValue,
                   70);
    std::vector<HitRules::Note> notes{
        { nullptr, 1s, HitRules::NoteType::Normal, 0 },
        { nullptr, 2s, HitRules::NoteType::Normal, 1 },
        { nullptr, 3s, HitRules::NoteType::LnBegin, 2 },
        { nullptr, 4s, HitRules::NoteType::LnEnd, 3 }
    };
    auto press = [&](auto t) { return judge.press(notes, 0, t).front(); };
    CHECK_FALSE(press(500ms).getPointsOptional());
    CHECK(press(500ms + 1us).getJudgement() == int(Judgement::EmptyPoor));
    CHECK_FALSE(press(900ms).getPointsOptional());
    CHECK(press(980ms).getJudgement() == int(Judgement::Perfect));
    CHECK_FALSE(press(1s).getPointsOptional());
    auto bad = press(1900ms);
    CHECK(bad.getJudgement() == int(Judgement::Bad));
    CHECK_FALSE(bad.getNoteRemoved());
    auto missed = judge.processMisses(notes, 0, 2200ms);
    REQUIRE(missed.size() == 1);
    CHECK_FALSE(missed.front().getPointsOptional());
    CHECK(press(3s).getJudgement() == int(Judgement::LnBeginHit));
    judge.release(notes, 0, 3500ms);
    CHECK(judge.processMisses(notes, 0, 3650ms).empty());
    press(3650ms);
    auto end = judge.release(notes, 0, 3860ms);
    CHECK(end.getJudgement() == int(Judgement::Good));
    CHECK(judge.processMisses(notes, 0, 4001ms).empty());
    notes.push_back({ nullptr, 5s, HitRules::NoteType::Normal, 4 });
    notes.push_back({ nullptr, 5050ms, HitRules::NoteType::Normal, 5 });
    CHECK(press(5150ms).getNoteIndex() == 5);
    judge.processMisses(notes, 0, 5300ms);
    notes.push_back({ nullptr, 6s, HitRules::NoteType::LnBegin, 6 });
    notes.push_back({ nullptr, 7s, HitRules::NoteType::LnEnd, 7 });
    press(6030ms);
    auto released = judge.release(notes, 0, 6990ms);
    REQUIRE(released.getPointsOptional());
    CHECK(released.getJudgement() == int(Judgement::Great));
    CHECK(released.getPointsOptional()->getDeviation() == 30000000);
    notes.push_back({ nullptr, 8s, HitRules::NoteType::LnBegin, 8 });
    notes.push_back({ nullptr, 9s, HitRules::NoteType::LnEnd, 9 });
    press(7970ms);
    auto held = judge.processMisses(notes, 0, 9001ms);
    REQUIRE(held.size() == 1);
    REQUIRE(held.front().getPointsOptional());
    CHECK(held.front().getPointsOptional()->getDeviation() == -30000000);
    notes.push_back({ nullptr, 10s, HitRules::NoteType::LnBegin, 10 });
    notes.push_back({ nullptr, 10040ms, HitRules::NoteType::LnEnd, 11 });
    auto late = judge.press(notes, 0, 10080ms);
    REQUIRE(late.size() == 2);
    CHECK(late.front().getJudgement() == int(Judgement::LnBeginHit));
    CHECK(late.back().getJudgement() == int(Judgement::Good));
    CHECK(late.back().getOffsetFromStart() ==
          late.front().getOffsetFromStart());
    CHECK(late.back().getPointsOptional()->getDeviation() == 80000000);
    CHECK_FALSE(judge.release(notes, 0, 10081ms).getPointsOptional());
    CHECK(judge.processMisses(notes, 0, 11s).empty());
    auto gauges = rules::Lr2Gauge::getPopnGauges(260, 100);
    auto& normal = gauges.at(3);
    CHECK(normal->getGaugeMax() == 120);
    CHECK(normal->getThreshold() == 85);
    normal->addHit(1s, 0ns, Judgement::EmptyPoor);
    CHECK(normal->getGauge() == 24);
    normal->addHit(2s, 0ns, Judgement::Great);
    CHECK(normal->getGauge() == 26.6);
}
