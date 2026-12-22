//
// Created by PC on 10/09/2025.
//

#ifndef RHYTHMGAME_AUDIOPLAYER_H
#define RHYTHMGAME_AUDIOPLAYER_H
#include "Sound.h"

#include <QByteArray>
#include <QObject>
#include <QTimer>
#include <qqmlintegration.h>

#include <atomic>
#include <memory>
#include <vector>

namespace audio {
class AudioEngine;
} // namespace audio
namespace library {
class SongAssetStore;
} // namespace library
namespace audio {

class AudioPlayer : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    /** Local path, file URL, or song asset URL. Resolve relative theme files
     * with Qt.resolvedUrl(). Clearing the source unloads it and resets length.
     */
    Q_PROPERTY(QString source READ getSource WRITE setSource RESET resetSource
                 NOTIFY sourceChanged)
    Q_PROPERTY(float volume READ getVolume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(
      bool looping READ isLooping WRITE setLooping NOTIFY loopingChanged)
    Q_PROPERTY(double fadeInMillis READ qmlFadeInMillis WRITE setQmlFadeInMillis
                 NOTIFY fadeInMillisChanged)
    Q_PROPERTY(
      bool playing READ isPlaying WRITE setPlaying NOTIFY playingChanged)
    Q_PROPERTY(bool loaded READ isLoaded NOTIFY loadedChanged)
    /** Loaded audio duration in seconds; zero when no source is loaded. */
    Q_PROPERTY(float length READ getLength NOTIFY lengthChanged)

    struct OverlappingSound
    {
        QByteArray bytes;
        std::unique_ptr<ma_decoder> memoryDecoder;
        std::unique_ptr<ma_sound> sound;
    };

    QString source;
    QString resolvedSource;
    QByteArray encodedSource;
    QByteArray pendingSource;
    QStringList localCandidates;
    void reloadLocalSource();
    void applyPendingSource();
    std::unique_ptr<ma_decoder> memoryDecoder;
    std::unique_ptr<ma_sound> sound;
    std::vector<OverlappingSound> overlappingSounds;
    double volume = 1.0;
    bool looping = false;
    bool playing = false;
    bool loaded = false;
    uint64_t fadeInMillis = 0;
    auto qmlFadeInMillis() const -> double;
    void setQmlFadeInMillis(double value);
    float length = 0.0f;
    QTimer playingFinishedTimer;
    QTimer overlappingCleanupTimer;
    quint64 sourceGeneration = 0;
    std::shared_ptr<std::atomic_bool> sourceCancellation;
    void onPlayingFinishedTimerTriggered();
    void cleanupOverlappingSounds();
    void stopOverlappingSounds();
    void loadResolvedSource(QString value);
    void loadEncodedSource(QByteArray value);
    [[nodiscard]] bool initializeMemorySound(
      const QByteArray& bytes,
      std::unique_ptr<ma_decoder>& decoder,
      std::unique_ptr<ma_sound>& targetSound);
    void clearMemoryDecoder();
    void finishLoadingSound(float previousLength);
    void failLoadingSound(float previousLength);
    void setLoaded(bool value);

  public:
    explicit AudioPlayer(QObject* parent = nullptr);
    ~AudioPlayer() override;
    auto getSource() const -> QString;
    void setSource(const QString& value);
    void resetSource();
    void setPlaying(bool value);
    Q_INVOKABLE void play();
    Q_INVOKABLE bool playOverlapping();
    Q_INVOKABLE void stop();
    auto isPlaying() const -> bool;
    auto isLoaded() const -> bool;

    auto getVolume() const -> float;
    void setVolume(float value);
    auto isLooping() const -> bool;
    void setLooping(bool value);
    auto getFadeInMillis() const -> uint64_t;
    void setFadeInMillis(uint64_t value);
    auto getLength() const -> float;
    inline static AudioEngine* engine = nullptr;
    inline static library::SongAssetStore* assetStore = nullptr;
  signals:
    void sourceChanged();
    void volumeChanged();
    void loopingChanged();
    void autoPlayChanged();
    void fadeInMillisChanged();
    void playingChanged();
    void loadedChanged();
    void lengthChanged();
};

} // namespace audio

#endif // RHYTHMGAME_AUDIOPLAYER_H
