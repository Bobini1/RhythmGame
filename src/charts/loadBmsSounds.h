//
// Created by bobini on 16.06.23.
//

#ifndef RHYTHMGAME_LOADBMSSOUNDS_H
#define RHYTHMGAME_LOADBMSSOUNDS_H

#include "charts/BmsNotesData.h"
#include "audio/AudioEngine.h"

#include <QByteArray>

#include <atomic>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include "audio/Sound.h"

namespace library {
class SongAssetStore;
} // namespace library

namespace charts {
using EncodedSound = std::shared_ptr<const QByteArray>;
using EncodedSounds = std::unordered_map<uint64_t, EncodedSound>;

auto
createLowerCaseFilesMap(const std::filesystem::path& dirToSearch)
  -> std::unordered_map<std::string, std::filesystem::path>;
auto
getActualPath(const std::unordered_map<std::string, std::filesystem::path>&
                lowerCaseFilesMap,
              const std::filesystem::path& filePath)
  -> std::optional<std::filesystem::path>;

auto
loadArchivedSoundData(
  library::SongAssetStore* assetStore,
  const std::filesystem::path& chartDirectory,
  const std::unordered_map<uint64_t, std::filesystem::path>& paths,
  const std::atomic_bool* cancellation = nullptr) -> EncodedSounds;

auto
loadBmsSounds(audio::AudioEngine* engine,
              const std::unordered_map<uint64_t, std::filesystem::path>& wavs,
              const std::filesystem::path& path,
              const std::atomic_bool* cancellation = nullptr)
  -> std::unordered_map<uint64_t, std::shared_ptr<audio::Sound>>;

auto
loadBmsSounds(audio::AudioEngine* engine,
              const EncodedSounds& wavs,
              const std::atomic_bool* cancellation = nullptr)
  -> std::unordered_map<uint64_t, std::shared_ptr<audio::Sound>>;

/**
 * @brief Loads and slices sounds for a bmson chart.
 * @param engine The audio engine.
 * @param channelPaths Map from channel index to sound file path.
 * @param slices Slice descriptors from BmsNotesData::bmsonSlices.
 * @param fusions Fusion map from BmsNotesData::bmsonFusions.
 * @param basePath The directory containing the bmson file.
 * @return Map from sound ID to Sound (including MultiSounds for fusions).
 */
auto
loadBmsonSounds(
  audio::AudioEngine* engine,
  const std::unordered_map<uint64_t, std::filesystem::path>& channelPaths,
  const std::vector<BmsNotesData::BmsonSliceInfo>& slices,
  const std::unordered_map<uint64_t, std::vector<uint64_t>>& fusions,
  const std::filesystem::path& basePath,
  const std::atomic_bool* cancellation = nullptr)
  -> std::unordered_map<uint64_t, std::shared_ptr<audio::Sound>>;

auto
loadBmsonSounds(
  audio::AudioEngine* engine,
  const EncodedSounds& channels,
  const std::vector<BmsNotesData::BmsonSliceInfo>& slices,
  const std::unordered_map<uint64_t, std::vector<uint64_t>>& fusions,
  const std::atomic_bool* cancellation = nullptr)
  -> std::unordered_map<uint64_t, std::shared_ptr<audio::Sound>>;

} // namespace charts

#endif // RHYTHMGAME_LOADBMSSOUNDS_H
