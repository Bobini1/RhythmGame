//
// Created by bobini on 05.02.23.
//

#include <catch2/catch_test_macros.hpp>

#include "findTestAssetsFolder.h"
#include "audio/AudioPlayer.h"
#include "audio/NormalSoundBuffer.h"
#include "audio/NormalSound.h"
#include "audio/SoundBuffer.h"
#include "support/PathToQString.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QFile>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>
#include <QUrl>
#include <latch>
#include <optional>
#include <thread>

TEST_CASE("Chart sounds only occupy the mixer during playback",
          "[sounds][AudioEngine]")
{
    int argc = 1;
    char name[] = "RhythmGame_test";
    char* argv[] = { name, nullptr };
    std::optional<QCoreApplication> application;
    if (QCoreApplication::instance() == nullptr) {
        application.emplace(argc, argv);
    }

    qputenv("RHYTHMGAME_AUDIO_BACKEND", "Null");
    audio::AudioEngine engine;
    const auto buffer = std::make_shared<audio::NormalSoundBuffer>(
      &engine,
      findTestAssetsFolder() / "supportedSoundFormats" /
        "audiocheck.net_sin_1000Hz_-3dBFS_0.2s_44.1k.ogg");
    const auto attachedCount = [&] {
        const auto& input =
          engine.getEngine()->nodeGraph.endpoint.pInputBuses[0];
        size_t count = 0;
        for (auto* bus = input.head.pNext; bus; bus = bus->pNext) {
            ++count;
        }
        return count;
    };
    audio::NormalSound first(&engine, buffer);
    {
        audio::NormalSound second(&engine, buffer);
        REQUIRE(attachedCount() == 0);
        std::thread worker([&] { first.play(); });
        worker.join();
        second.play();
        first.play();
        REQUIRE(attachedCount() == 2);
    }
    REQUIRE(attachedCount() == 1);
    REQUIRE(QTest::qWaitFor([&] { return attachedCount() == 0; }, 2000));
    first.play();
    REQUIRE(first.isPlaying());
    REQUIRE(attachedCount() == 1);
    first.stop();
    CHECK(attachedCount() == 0);
}

TEST_CASE(
  "Audio startup preserves the preferred backend until a user selects one",
  "[sounds][AudioEngine]")
{
    const auto previousOrganization = QCoreApplication::organizationName();
    const auto previousOverride = qgetenv("RHYTHMGAME_AUDIO_BACKEND");
    QCoreApplication::setOrganizationName(
      QUuid::createUuid().toString(QUuid::WithoutBraces));
    const auto restore = qScopeGuard([&] {
        QSettings().clear();
        QCoreApplication::setOrganizationName(previousOrganization);
        if (previousOverride.isNull()) {
            qunsetenv("RHYTHMGAME_AUDIO_BACKEND");
        } else {
            qputenv("RHYTHMGAME_AUDIO_BACKEND", previousOverride);
        }
    });
    QSettings settings;
    settings.setValue("audio/backend", "JACK");
    qputenv("RHYTHMGAME_AUDIO_BACKEND", "Null");
    audio::AudioEngine engine;
    REQUIRE(engine.getBackend() == "Null");
    CHECK(settings.value("audio/backend").toString() == "JACK");
    engine.setBackend("Null");
    CHECK(settings.value("audio/backend").toString() == "Null");
}

TEST_CASE("Selecting JACK preserves playback with or without a server",
          "[sounds][AudioEngine]")
{
    qputenv("RHYTHMGAME_AUDIO_BACKEND", "Null");
    audio::AudioEngine engine;
    if (!engine.getBackendNames().contains("JACK")) {
        SKIP("JACK is disabled in this build");
    }

    auto* mixer = engine.getEngine();
    const auto config =
      ma_waveform_config_init(ma_format_f32,
                              2,
                              static_cast<ma_uint32>(engine.getSampleRate()),
                              ma_waveform_type_sine,
                              0,
                              440);
    ma_waveform silence{};
    REQUIRE(ma_waveform_init(&config, &silence) == MA_SUCCESS);
    const auto freeWaveform =
      qScopeGuard([&] { ma_waveform_uninit(&silence); });
    ma_sound sound{};
    REQUIRE(ma_sound_init_from_data_source(
              mixer, &silence, 0, nullptr, &sound) == MA_SUCCESS);
    const auto freeSound = qScopeGuard([&] { ma_sound_uninit(&sound); });
    REQUIRE(ma_sound_start(&sound) == MA_SUCCESS);

    engine.setBackend("JACK");
    CAPTURE(engine.getBackend().toStdString());
    REQUIRE((engine.getBackend() == "JACK" || engine.getBackend() == "Null"));
    REQUIRE(engine.getEngine() == mixer);
    const auto start = ma_engine_get_time_in_pcm_frames(mixer);
    CHECK(QTest::qWaitFor(
      [&] { return ma_engine_get_time_in_pcm_frames(mixer) > start; }, 2000));
    engine.setBackend("Null");
    CHECK(engine.getBackend() == "Null");
}

TEST_CASE("Changing the audio device preserves the mixer and sound cursor",
          "[sounds][AudioEngine]")
{
    qputenv("RHYTHMGAME_AUDIO_BACKEND", "Null");
    audio::AudioEngine engine;
    REQUIRE(engine.getBackend() == "Null");
    REQUIRE_FALSE(engine.getDeviceNames().isEmpty());
    auto* mixer = engine.getEngine();
    auto* resources = engine.getResourceManager();
    std::vector<float> samples(8192, 0.0f);
    auto config = ma_audio_buffer_config_init(
      ma_format_f32, 2, 4096, samples.data(), nullptr);
    ma_audio_buffer buffer{};
    REQUIRE(ma_audio_buffer_init(&config, &buffer) == MA_SUCCESS);
    const auto freeBuffer =
      qScopeGuard([&] { ma_audio_buffer_uninit(&buffer); });
    ma_sound sound{};
    REQUIRE(ma_sound_init_from_data_source(
              mixer, &buffer, 0, nullptr, &sound) == MA_SUCCESS);
    const auto freeSound = qScopeGuard([&] { ma_sound_uninit(&sound); });
    REQUIRE(ma_sound_seek_to_pcm_frame(&sound, 1234) == MA_SUCCESS);
    ma_sound_set_volume(&sound, 0.25f);
    for (const auto& device : { engine.getDeviceNames().first(), QString{} }) {
        engine.setDevice(device);
        CHECK(engine.getDevice() == device);
        CHECK(engine.getEngine() == mixer);
        CHECK(engine.getResourceManager() == resources);
        ma_uint64 cursor{};
        REQUIRE(ma_sound_get_cursor_in_pcm_frames(&sound, &cursor) ==
                MA_SUCCESS);
        CHECK(cursor == 1234);
        CHECK(ma_sound_get_volume(&sound) == 0.25f);
    }
}

TEST_CASE("Worker-owned chart sounds survive audio device changes",
          "[sounds][AudioEngine]")
{
    qputenv("RHYTHMGAME_AUDIO_BACKEND", "Null");
    audio::AudioEngine engine;
    REQUIRE_FALSE(engine.getDeviceNames().isEmpty());
    const auto buffer = std::make_shared<audio::NormalSoundBuffer>(
      &engine,
      findTestAssetsFolder() / "supportedSoundFormats" /
        "audiocheck.net_sin_1000Hz_-3dBFS_0.2s_44.1k.ogg");
    std::latch ready(1);
    std::latch changed(1);
    bool playedAfterChange = false;
    std::jthread worker([&] {
        audio::NormalSound sound(&engine, buffer);
        ready.count_down();
        changed.wait();
        sound.play();
        playedAfterChange = sound.isPlaying();
        sound.stop();
    });
    ready.wait();
    engine.setDevice(engine.getDeviceNames().first());
    engine.setDevice("");
    changed.count_down();
    worker.join();
    CHECK(playedAfterChange);
}

TEST_CASE("OpenAlSound supports formats", "[sounds][FFmpegOpenAlSound]")
{
    qputenv("RHYTHMGAME_AUDIO_BACKEND", QByteArrayLiteral("Null"));
    auto engine = audio::AudioEngine{};
    for (const auto soundFolder =
           findTestAssetsFolder() / "supportedSoundFormats";
         const auto& entry : std::filesystem::directory_iterator(soundFolder)) {
        auto filename = entry.path().string();
        auto sound =
          audio::NormalSoundBuffer(&engine, std::filesystem::path{ filename });
    }
}

TEST_CASE("NormalSoundBuffer decodes an encoded sound from memory",
          "[sounds][NormalSoundBuffer]")
{
    qputenv("RHYTHMGAME_AUDIO_BACKEND", QByteArrayLiteral("Null"));
    auto engine = audio::AudioEngine{};
    const auto path = findTestAssetsFolder() / "supportedSoundFormats" /
                      "audiocheck.net_sin_1000Hz_-3dBFS_0.2s_44.1k.ogg";
    auto file = QFile{ support::pathToQString(path) };
    REQUIRE(file.open(QIODevice::ReadOnly));
    const auto encoded = file.readAll();

    const auto fromFile = audio::NormalSoundBuffer{ &engine, path };
    const auto fromMemory = audio::NormalSoundBuffer{ &engine, encoded };

    CHECK(fromMemory.getFrames() == fromFile.getFrames());
    CHECK(fromMemory.getSamples().size() == fromFile.getSamples().size());
}

TEST_CASE("AudioPlayer converts QML fade durations to whole milliseconds",
          "[sounds][AudioPlayer]")
{
    audio::AudioPlayer player;
    REQUIRE(player.setProperty("fadeInMillis", 123.75));
    CHECK(player.getFadeInMillis() == 123);
    CHECK(player.property("fadeInMillis").toDouble() == 123.0);
    REQUIRE(player.setProperty("fadeInMillis", -1.0));
    CHECK(player.getFadeInMillis() == 123);
}

TEST_CASE("AudioPlayer distinguishes playback intent from a loaded sound",
          "[sounds][AudioPlayer]")
{
    qputenv("RHYTHMGAME_AUDIO_BACKEND", QByteArrayLiteral("Null"));
    auto engine = audio::AudioEngine{};
    audio::AudioPlayer::engine = &engine;
    {
        auto player = audio::AudioPlayer{};

        player.setSource(QStringLiteral("missing-preview.ogg"));
        player.play();

        CHECK(player.isPlaying());
        CHECK_FALSE(player.property("loaded").toBool());

        const auto preview = findTestAssetsFolder() / "supportedSoundFormats" /
                             "audiocheck.net_sin_1000Hz_-3dBFS_0.2s_44.1k.ogg";
        player.setSource(QString::fromStdWString(preview.wstring()));

        CHECK(player.property("loaded").toBool());
    }
    audio::AudioPlayer::engine = nullptr;
}

TEST_CASE("AudioPlayer accepts local URLs and clears playback on source reset",
          "[sounds][AudioPlayer]")
{
    qputenv("RHYTHMGAME_AUDIO_BACKEND", "Null");
    audio::AudioEngine engine;
    auto* previous = audio::AudioPlayer::engine;
    audio::AudioPlayer::engine = &engine;
    const auto restore =
      qScopeGuard([&] { audio::AudioPlayer::engine = previous; });
    QTemporaryDir directory;
    const auto source = findTestAssetsFolder() / "supportedSoundFormats" /
                        "audiocheck.net_sin_1000Hz_-3dBFS_0.2s_44.1k.ogg";
    const auto path = directory.filePath(QString::fromUtf8("sound #音.ogg"));
    REQUIRE(QFile::copy(support::pathToQString(source), path));
    audio::AudioPlayer player;
    for (const bool reset : { false, true }) {
        player.setSource(QUrl::fromLocalFile(path).toString());
        REQUIRE(player.property("loaded").toBool());
        CHECK(player.getLength() > 0);
        player.play();
        REQUIRE(player.isPlaying());
        if (reset) {
            player.resetSource();
        } else {
            player.setSource({});
        }
        CHECK_FALSE(player.isPlaying());
        CHECK_FALSE(player.property("loaded").toBool());
        CHECK(player.getLength() == 0);
    }
}
