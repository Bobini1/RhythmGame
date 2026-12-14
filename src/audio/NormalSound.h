//
// Created by PC on 24/02/2026.
//

#ifndef RHYTHMGAME_NORMALSOUND_H
#define RHYTHMGAME_NORMALSOUND_H

#include "Sound.h"

namespace audio {
class AudioEngine;
class SoundBuffer;
class NormalSound : public Sound
{
    AudioEngine* engine;
    std::shared_ptr<const SoundBuffer> buffer;
    std::unique_ptr<ma_audio_buffer> audioBuffer =
      std::make_unique<ma_audio_buffer>();
    std::unique_ptr<ma_sound> sound = std::make_unique<ma_sound>();

  public:
    NormalSound(AudioEngine* initialEngine,
                std::shared_ptr<const SoundBuffer> initialBuffer);
    ~NormalSound() override;
    auto getBuffer() const -> const std::shared_ptr<const SoundBuffer>&;
    void play() override;
    void stop() override;
    void setVolume(float v) override;
    auto isPlaying() const -> bool override;
    auto getVolume() const -> float override;
};
} // namespace audio

#endif // RHYTHMGAME_NORMALSOUND_H
