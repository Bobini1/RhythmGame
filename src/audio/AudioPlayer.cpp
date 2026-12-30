//
// Created by PC on 10/09/2025.
//

#include "AudioPlayer.h"

#include "AudioEngine.h"
#include "themes/AssetWatcher.h"
#include <QFile>
#include "library/SongAssetStore.h"
#include <QFileInfo>
#include <QFutureWatcher>
#include <QtConcurrentRun>
#include <QUrl>
#include <algorithm>
#include <limits>

namespace audio {
AudioPlayer::AudioPlayer(QObject* parent)
  : QObject(parent)
{
    connect(&playingFinishedTimer,
            &QTimer::timeout,
            this,
            &AudioPlayer::onPlayingFinishedTimerTriggered);

    connect(&themes::AssetWatcher::instance(),
            &themes::AssetWatcher::changed,
            this,
            [this](const QSet<QString>& changed) {
                for (const auto& candidate : std::as_const(localCandidates)) {
                    if (changed.contains(candidate)) {
                        reloadLocalSource();
                        break;
                    }
                }
            });
    overlappingCleanupTimer.setInterval(100);
    connect(&overlappingCleanupTimer,
            &QTimer::timeout,
            this,
            &AudioPlayer::cleanupOverlappingSounds);
}

void
AudioPlayer::onPlayingFinishedTimerTriggered()
{
    stop();
}

void
AudioPlayer::setPlaying(bool value)
{
    auto wasPlaying = isPlaying();
    if (value) {
        play();
    } else {
        stop();
    }
    if (wasPlaying != isPlaying()) {
        emit playingChanged();
    }
}

AudioPlayer::~AudioPlayer()
{
    if (sourceCancellation) {
        sourceCancellation->store(true);
    }
    stopOverlappingSounds();
    if (sound) {
        ma_sound_uninit(sound.get());
    }
    clearMemoryDecoder();
}
auto
AudioPlayer::getSource() const -> QString
{
    return source;
}
void
AudioPlayer::setSource(const QString& value)
{
    if (source == value) {
        return;
    }
    if (sourceCancellation) {
        sourceCancellation->store(true);
        sourceCancellation.reset();
    }
    themes::AssetWatcher::instance().clear(this);
    localCandidates.clear();
    pendingSource.clear();
    source = value;
    resolvedSource.clear();
    const auto generation = ++sourceGeneration;
    stopOverlappingSounds();
    if (sound) {
        ma_sound_uninit(sound.get());
        sound.reset();
    }
    clearMemoryDecoder();
    encodedSource.clear();
    setLoaded(false);
    playingFinishedTimer.stop();
    if (length != 0.0f) {
        length = 0.0f;
        emit lengthChanged();
    }
    if (value.isEmpty()) {
        stop();
    }
    emit sourceChanged();
    if (generation != sourceGeneration) {
        return;
    }
    if (value.isEmpty()) {
        return;
    }
    if (library::SongAssetStore::isAudioUrl(value)) {
        if (assetStore == nullptr) {
            spdlog::error(
              "Cannot load archived sound before the song asset store is set");
            stop();
            return;
        }
        auto* store = assetStore;
        auto cancellation = std::make_shared<std::atomic_bool>(false);
        sourceCancellation = cancellation;
        auto* watcher = new QFutureWatcher<QByteArray>{ this };
        connect(watcher,
                &QFutureWatcher<QByteArray>::finished,
                this,
                [this, watcher, generation, value, cancellation] {
                    try {
                        if (generation == sourceGeneration && source == value) {
                            loadEncodedSource(watcher->result());
                        }
                    } catch (const std::exception& error) {
                        if (generation == sourceGeneration && source == value) {
                            spdlog::error(
                              "Failed to load archived sound {}: {}",
                              value.toStdString(),
                              error.what());
                            stop();
                        }
                    }
                    if (sourceCancellation == cancellation) {
                        sourceCancellation.reset();
                    }
                    watcher->deleteLater();
                });
        watcher->setFuture(QtConcurrent::run([store, value, cancellation] {
            return store->read(library::SongAssetStore::pathFromUrl(value),
                               cancellation.get());
        }));
        return;
    }
    const auto url = QUrl(value);
    loadResolvedSource(url.isLocalFile() ? url.toLocalFile() : value);
}

void
AudioPlayer::loadResolvedSource(QString value)
{
    clearMemoryDecoder();
    encodedSource.clear();
    const auto fileinfo = QFileInfo(value);
    if (fileinfo.suffix().isEmpty()) {
        for (const auto* suffix : { ".wav", ".flac", ".ogg", ".mp3" }) {
            localCandidates.append(fileinfo.absoluteFilePath() + suffix);
        }
    } else {
        localCandidates.append(fileinfo.absoluteFilePath());
    }
    bool found = false;
    for (const auto& file : std::as_const(localCandidates)) {
        themes::AssetWatcher::instance().watch(this, file);
        if (!found && QFileInfo::exists(file)) {
            value = file;
            found = true;
        }
    }
    resolvedSource = value;
    sound = std::make_unique<ma_sound>();
    auto previousLength = length;
#if defined(_WIN32)
    const auto filename = resolvedSource.toStdWString();
    const auto initializeSound = ma_sound_init_from_file_w;
#else
    // Wide paths use a locale-dependent conversion on Unix.
    const auto filename = resolvedSource.toStdString();
    const auto initializeSound = ma_sound_init_from_file;
#endif
    if (initializeSound(engine->getEngine(),
                        filename.c_str(),
                        MA_SOUND_FLAG_NO_PITCH |
                          MA_SOUND_FLAG_NO_SPATIALIZATION,
                        nullptr,
                        nullptr,
                        sound.get()) != MA_SUCCESS) {
        spdlog::error("Failed to load sound: {}", value.toStdString());
        failLoadingSound(previousLength);
        return;
    }
    finishLoadingSound(previousLength);
}

void
AudioPlayer::reloadLocalSource()
{
    const auto generation = ++sourceGeneration;
    auto task = QtConcurrent::run([files = localCandidates]() -> QByteArray {
        for (const auto& path : files) {
            QFile file(path);
            if (file.open(QIODevice::ReadOnly)) {
                return file.readAll();
            }
        }
        return {};
    });
    task.then(this, [this, generation](QByteArray bytes) {
        if (generation != sourceGeneration) {
            return;
        }
        pendingSource = std::move(bytes);
        if (pendingSource.isEmpty()) {
            qWarning() << "Keeping previous sound after failed edit" << source;
        } else if (!playing || !sound || looping) {
            applyPendingSource();
        }
    });
}

void
AudioPlayer::applyPendingSource()
{
    if (pendingSource.isEmpty()) {
        return;
    }
    // A surviving voice can keep miniaudio's path cache alive. Give each
    // replacement its own bytes, and never tear down a working sound first.
    std::unique_ptr<ma_decoder> decoder;
    std::unique_ptr<ma_sound> replacement;
    if (!initializeMemorySound(pendingSource, decoder, replacement)) {
        pendingSource.clear();
        qWarning() << "Keeping previous sound after decode failure" << source;
        return;
    }
    if (sound) {
        ma_sound_uninit(sound.get());
    }
    clearMemoryDecoder();
    encodedSource = std::exchange(pendingSource, {});
    memoryDecoder = std::move(decoder);
    sound = std::move(replacement);
    finishLoadingSound(length);
}

void
AudioPlayer::finishLoadingSound(const float previousLength)
{
    ma_sound_set_looping(sound.get(), looping ? MA_TRUE : MA_FALSE);
    ma_sound_set_volume(sound.get(), static_cast<float>(volume));
    ma_sound_set_fade_in_milliseconds(
      sound.get(), 0, static_cast<float>(volume), fadeInMillis);
    ma_sound_get_length_in_seconds(sound.get(), &length);
    playingFinishedTimer.setInterval(static_cast<int>(length * 1000));
    setLoaded(true);
    if (previousLength != length) {
        emit lengthChanged();
    }
    if (isPlaying()) {
        if (ma_sound_start(sound.get()) != MA_SUCCESS) {
            spdlog::error("Failed to play sound: {}", source.toStdString());
            stop();
        }
        if (!looping) {
            playingFinishedTimer.start();
        }
    }
}

void
AudioPlayer::failLoadingSound(const float previousLength)
{
    sound.reset();
    setLoaded(false);
    stop();
    playingFinishedTimer.setInterval(0);
    length = 0.0f;
    if (previousLength != length) {
        emit lengthChanged();
    }
}

bool
AudioPlayer::initializeMemorySound(const QByteArray& bytes,
                                   std::unique_ptr<ma_decoder>& decoder,
                                   std::unique_ptr<ma_sound>& targetSound)
{
    decoder = std::make_unique<ma_decoder>();
    const auto config =
      ma_decoder_config_init(ma_format_f32,
                             static_cast<ma_uint32>(engine->getChannels()),
                             static_cast<ma_uint32>(engine->getSampleRate()));
    if (ma_decoder_init_memory(bytes.constData(),
                               static_cast<size_t>(bytes.size()),
                               &config,
                               decoder.get()) != MA_SUCCESS) {
        decoder.reset();
        return false;
    }
    targetSound = std::make_unique<ma_sound>();
    if (ma_sound_init_from_data_source(engine->getEngine(),
                                       &decoder->ds,
                                       MA_SOUND_FLAG_NO_PITCH |
                                         MA_SOUND_FLAG_NO_SPATIALIZATION,
                                       nullptr,
                                       targetSound.get()) != MA_SUCCESS) {
        targetSound.reset();
        ma_decoder_uninit(decoder.get());
        decoder.reset();
        return false;
    }
    return true;
}

void
AudioPlayer::clearMemoryDecoder()
{
    if (memoryDecoder) {
        ma_decoder_uninit(memoryDecoder.get());
        memoryDecoder.reset();
    }
}

void
AudioPlayer::loadEncodedSource(QByteArray value)
{
    resolvedSource.clear();
    encodedSource = std::move(value);
    const auto previousLength = length;
    if (encodedSource.isEmpty() ||
        !initializeMemorySound(encodedSource, memoryDecoder, sound)) {
        spdlog::error("Failed to load archived sound: {}",
                      source.toStdString());
        failLoadingSound(previousLength);
        return;
    }
    finishLoadingSound(previousLength);
}
void
AudioPlayer::resetSource()
{
    setSource({});
}
auto
AudioPlayer::isPlaying() const -> bool
{
    return playing;
}
auto
AudioPlayer::isLoaded() const -> bool
{
    return loaded;
}
void
AudioPlayer::setLoaded(bool value)
{
    if (loaded == value) {
        return;
    }
    loaded = value;
    emit loadedChanged();
}
void
AudioPlayer::cleanupOverlappingSounds()
{
    auto finished = std::erase_if(overlappingSounds, [](auto& instance) {
        if (ma_sound_at_end(instance.sound.get()) == 0) {
            return false;
        }
        ma_sound_uninit(instance.sound.get());
        if (instance.memoryDecoder) {
            ma_decoder_uninit(instance.memoryDecoder.get());
        }
        return true;
    });
    if (finished > 0 && overlappingSounds.empty()) {
        overlappingCleanupTimer.stop();
    }
}
void
AudioPlayer::stopOverlappingSounds()
{
    overlappingCleanupTimer.stop();
    for (const auto& instance : overlappingSounds) {
        ma_sound_stop(instance.sound.get());
        ma_sound_uninit(instance.sound.get());
        if (instance.memoryDecoder) {
            ma_decoder_uninit(instance.memoryDecoder.get());
        }
    }
    overlappingSounds.clear();
}
void
AudioPlayer::play()
{
    if (isPlaying()) {
        return;
    }
    applyPendingSource();
    if (sound) {
        stop();
        ma_sound_seek_to_pcm_frame(sound.get(), 0);
        ma_sound_set_fade_in_milliseconds(
          sound.get(), 0, static_cast<float>(volume), fadeInMillis);
        if (ma_sound_start(sound.get()) != MA_SUCCESS) {
            spdlog::error("Failed to play sound: {}", source.toStdString());
        }
        if (!looping) {
            playingFinishedTimer.start();
        }
    }
    playing = true;
    emit playingChanged();
}
auto
AudioPlayer::playOverlapping() -> bool
{
    if (!playing) {
        applyPendingSource();
    }
    if (!sound) {
        return false;
    }
    cleanupOverlappingSounds();
    auto instance = OverlappingSound{};
    auto initialized = false;
    if (!pendingSource.isEmpty()) {
        instance.bytes = pendingSource;
        initialized = initializeMemorySound(
          instance.bytes, instance.memoryDecoder, instance.sound);
        if (!initialized) {
            pendingSource.clear();
            qWarning() << "Keeping previous sound after decode failure"
                       << source;
        }
    }
    if (!initialized) {
        instance.bytes = encodedSource;
        if (instance.bytes.isEmpty()) {
            instance.sound = std::make_unique<ma_sound>();
            initialized =
              ma_sound_init_copy(engine->getEngine(),
                                 sound.get(),
                                 MA_SOUND_FLAG_NO_PITCH |
                                   MA_SOUND_FLAG_NO_SPATIALIZATION,
                                 nullptr,
                                 instance.sound.get()) == MA_SUCCESS;
        } else {
            initialized = initializeMemorySound(
              instance.bytes, instance.memoryDecoder, instance.sound);
        }
    }
    if (!initialized) {
        spdlog::error("Failed to clone sound: {}", source.toStdString());
        return false;
    }
    ma_sound_set_looping(instance.sound.get(), MA_FALSE);
    ma_sound_set_volume(instance.sound.get(), static_cast<float>(volume));
    ma_sound_set_fade_in_milliseconds(
      instance.sound.get(), 0, static_cast<float>(volume), fadeInMillis);
    ma_sound_seek_to_pcm_frame(instance.sound.get(), 0);
    if (ma_sound_start(instance.sound.get()) != MA_SUCCESS) {
        spdlog::error("Failed to play sound: {}", source.toStdString());
        ma_sound_uninit(instance.sound.get());
        if (instance.memoryDecoder) {
            ma_decoder_uninit(instance.memoryDecoder.get());
        }
        return false;
    }
    overlappingSounds.push_back(std::move(instance));
    if (!overlappingCleanupTimer.isActive()) {
        overlappingCleanupTimer.start();
    }
    return true;
}
void
AudioPlayer::stop()
{
    stopOverlappingSounds();
    if (!isPlaying()) {
        return;
    }
    if (sound) {
        ma_sound_set_fade_in_milliseconds(sound.get(), -1, 0.0f, fadeInMillis);
        ma_sound_stop(sound.get());
    }
    playing = false;
    playingFinishedTimer.stop();
    emit playingChanged();
}
auto
AudioPlayer::getVolume() const -> float
{
    return static_cast<float>(volume);
}
void
AudioPlayer::setVolume(float value)
{
    if (volume == static_cast<double>(value)) {
        return;
    }
    volume = static_cast<double>(value);
    if (sound) {
        ma_sound_set_volume(sound.get(), value);
    }
    emit volumeChanged();
}
auto
AudioPlayer::isLooping() const -> bool
{
    return looping;
}
void
AudioPlayer::setLooping(bool value)
{
    if (looping == value) {
        return;
    }
    looping = value;
    if (sound) {
        ma_sound_set_looping(sound.get(), value ? MA_TRUE : MA_FALSE);
    }
    // Manage timer based on looping state
    if (isPlaying()) {
        if (looping) {
            playingFinishedTimer.stop();
        } else {
            playingFinishedTimer.start();
        }
    }
    emit loopingChanged();
}

auto
AudioPlayer::qmlFadeInMillis() const -> double
{
    return static_cast<double>(getFadeInMillis());
}

void
AudioPlayer::setQmlFadeInMillis(double value)
{
    // Keep the QML property real-valued and convert only valid durations.
    if (value >= 0.0 &&
        value < static_cast<double>(std::numeric_limits<uint64_t>::max())) {
        setFadeInMillis(static_cast<uint64_t>(value));
    }
}

auto
AudioPlayer::getFadeInMillis() const -> uint64_t
{
    return fadeInMillis;
}
void
AudioPlayer::setFadeInMillis(uint64_t value)
{
    if (fadeInMillis == value) {
        return;
    }
    fadeInMillis = value;
    emit fadeInMillisChanged();
}
auto
AudioPlayer::getLength() const -> float
{
    return length;
}
} // namespace audio
