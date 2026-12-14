//
// Created by bobini on 14.01.23.
//

#include "NormalSound.h"
#include <stdexcept>

#include <memory>

#include "AudioEngine.h"
#include "audio/SoundBuffer.h"
namespace audio {
NormalSound::NormalSound(AudioEngine* initialEngine,
                         std::shared_ptr<const SoundBuffer> initialBuffer)
  : engine(initialEngine)
  , buffer(std::move(initialBuffer))
{

    const auto audioBufferConfig =
      ma_audio_buffer_config_init(ma_format_f32,
                                  2,
                                  this->buffer->getFrames(),
                                  this->buffer->getSamples().data(),
                                  nullptr);
    if (ma_audio_buffer_init(&audioBufferConfig, audioBuffer.get()) !=
        MA_SUCCESS) {
        throw std::runtime_error("Could not initialize audio buffer");
    }

    const auto result = ma_sound_init_from_data_source(
      initialEngine->getEngine(),
      audioBuffer.get(),
      MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_WAIT_INIT | MA_SOUND_FLAG_NO_PITCH |
        MA_SOUND_FLAG_NO_SPATIALIZATION | MA_SOUND_FLAG_NO_DEFAULT_ATTACHMENT,
      nullptr,
      sound.get());
    if (result != MA_SUCCESS) {
        ma_audio_buffer_uninit(audioBuffer.get());
        throw std::runtime_error("Could not initialize sound");
    }
}

NormalSound::~NormalSound()
{
    if (sound) {
        engine->stopChartSound(sound.get());
        ma_sound_uninit(sound.get());
    }
    if (audioBuffer) {
        ma_audio_buffer_uninit(audioBuffer.get());
    }
}

void
NormalSound::play()
{
    engine->playChartSound(sound.get());
}

void
NormalSound::stop()
{
    engine->stopChartSound(sound.get());
}

auto
NormalSound::isPlaying() const -> bool
{
    return ma_sound_is_playing(sound.get()) != 0;
}

void
NormalSound::setVolume(float v)
{
    ma_sound_set_volume(sound.get(), v);
}

auto
NormalSound::getVolume() const -> float
{
    return ma_sound_get_volume(sound.get());
}

auto
NormalSound::getBuffer() const -> const std::shared_ptr<const SoundBuffer>&
{
    return buffer;
}

} // namespace audio
