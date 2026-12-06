//
// Created by PC on 04/09/2025.
//

#include "AudioEngine.h"
#include "Sound.h"

#include <QByteArray>
#include <QTimer>
#include <algorithm>
#include <qsettings.h>
#include <ranges>
#include <spdlog/spdlog.h>

#include <stdexcept>
#include <vector>

//

namespace sounds {
namespace {

void
dataCallback(ma_device* pDevice,
             void* pFramesOut,
             const void* pFramesIn,
             ma_uint32 frameCount)
{
    const auto pEngine = static_cast<ma_engine*>(pDevice->pUserData);
    ma_engine_read_pcm_frames(pEngine, pFramesOut, frameCount, NULL);
}
void
logCallback(void* /*userData*/, ma_uint32 level, const char* message)
{
    switch (level) {
        case MA_LOG_LEVEL_DEBUG:
            spdlog::debug("miniaudio: {}", message);
            break;
        case MA_LOG_LEVEL_INFO:
            spdlog::info("miniaudio: {}", message);
            break;
        case MA_LOG_LEVEL_WARNING:
            spdlog::warn("miniaudio: {}", message);
            break;
        case MA_LOG_LEVEL_ERROR:
            spdlog::error("miniaudio: {}", message);
            break;
        default:
            spdlog::warn(
              "miniaudio (unknown log level {}): {}", level, message);
            break;
    }
}
auto
getDevices(ma_context& context) -> QList<AudioEngine::DeviceId>
{
    ma_device_info* pPlaybackDeviceInfos{};
    ma_uint32 playbackDeviceCount{};
    ma_device_info* pCaptureDeviceInfos{};
    ma_uint32 captureDeviceCount{};
    auto result = ma_context_get_devices(&context,
                                         &pPlaybackDeviceInfos,
                                         &playbackDeviceCount,
                                         &pCaptureDeviceInfos,
                                         &captureDeviceCount);
    if (result != MA_SUCCESS) {
        throw std::runtime_error("Failed to retrieve device information.");
    }

    auto deviceNames = QList<AudioEngine::DeviceId>{};
    for (ma_uint32 i = 0; i < playbackDeviceCount; i++) {
        deviceNames.emplace_back(pPlaybackDeviceInfos[i].name,
                                 pPlaybackDeviceInfos[i].id);
    }
    return deviceNames;
}

} // namespace

void
AudioEngine::playChartSound(ma_sound* sound)
{
    std::scoped_lock lock(chartSoundsMutex);
    ma_sound_stop(sound);
    ma_sound_seek_to_pcm_frame(sound, 0);
    if (attachedChartSounds.insert(sound).second &&
        ma_node_attach_output_bus(
          sound, 0, ma_engine_get_endpoint(engine.get()), 0) != MA_SUCCESS) {
        attachedChartSounds.erase(sound);
        spdlog::error("Failed to attach chart sound to the mixer.");
        return;
    }
    if (ma_sound_start(sound) != MA_SUCCESS) {
        ma_node_detach_output_bus(sound, 0);
        attachedChartSounds.erase(sound);
        spdlog::error("Failed to start chart sound.");
        return;
    }
    if (!chartSoundCleanupPending) {
        chartSoundCleanupPending = true;
        QTimer::singleShot(std::chrono::milliseconds(100),
                           this,
                           &AudioEngine::detachFinishedChartSounds);
    }
}

void
AudioEngine::stopChartSound(ma_sound* sound)
{
    std::scoped_lock lock(chartSoundsMutex);
    if (attachedChartSounds.erase(sound)) {
        ma_sound_stop(sound);
        ma_node_detach_output_bus(sound, 0);
    }
}

void
AudioEngine::detachFinishedChartSounds()
{
    // Detaching waits for any in-flight mixer read. Do it on the control
    // thread, never in miniaudio's sound-end callback.
    std::scoped_lock lock(chartSoundsMutex);
    std::erase_if(attachedChartSounds, [](ma_sound* sound) {
        if (ma_sound_is_playing(sound))
            return false;
        ma_node_detach_output_bus(sound, 0);
        return true;
    });
    chartSoundCleanupPending = !attachedChartSounds.empty();
    if (chartSoundCleanupPending)
        QTimer::singleShot(std::chrono::milliseconds(100),
                           this,
                           &AudioEngine::detachFinishedChartSounds);
}

void
AudioEngine::setDeviceImpl(const QString& deviceName)
{
    // get device by name
    auto deviceId = ma_device_id{};
    auto found = false;
    for (const auto& [id, name] :
         std::ranges::views::zip(deviceIds, deviceNames)) {
        if (name == deviceName) {
            deviceId = id;
            found = true;
            break;
        }
    }
    auto deviceConfig = ma_device_config_init(ma_device_type_playback);
    deviceConfig.playback.format = ma_format_f32;
    deviceConfig.playback.channels = 2;
    deviceConfig.playback.pDeviceID = found ? &deviceId : nullptr;
    deviceConfig.sampleRate = sampleRate;
    deviceConfig.periodSizeInFrames = 128;
    deviceConfig.noFixedSizedCallback = MA_TRUE;
    deviceConfig.wasapi.noAutoStreamRouting =
      static_cast<ma_bool8>(!deviceName.isEmpty());
    deviceConfig.wasapi.usage = ma_wasapi_usage_games;
    deviceConfig.performanceProfile = ma_performance_profile_low_latency;
    deviceConfig.dataCallback = dataCallback;
    deviceConfig.pUserData = engine.get();

    auto result = ma_device_init(context.get(), &deviceConfig, device.get());
    if (result != MA_SUCCESS) {
        throw std::runtime_error(
          std::string("Failed to initialize audio device: ") +
          ma_result_description(result));
    }

    if (ma_device_start(device.get()) != MA_SUCCESS) {
        ma_device_uninit(device.get());
        throw std::runtime_error("Failed to start audio device.");
    }

    if (!deviceName.isEmpty()) {
        auto nameBuffer = std::vector<char>(MA_MAX_DEVICE_NAME_LENGTH + 1);
        auto size = size_t{};
        if (ma_device_get_name(device.get(),
                               ma_device_type_playback,
                               nameBuffer.data(),
                               nameBuffer.size(),
                               &size) == MA_SUCCESS) {
            nameBuffer.resize(size);
            currentDevice = QString::fromUtf8(nameBuffer);
            settings.setValue("audio/" + currentBackend + "/device",
                              currentDevice);
        } else {
            spdlog::warn("Failed to get current device name.");
        }
    } else {
        currentDevice = "";
        settings.setValue("audio/" + currentBackend + "/device", "");
    }
}
void
AudioEngine::setBackendImpl(std::span<const ma_backend> backends)
{
    auto config = ma_context_config_init();
    config.jack.pClientName = "RhythmGame";
    // JACK2's temporary server can exit when miniaudio closes its probe client,
    // before the playback client is activated. Connect to a running server.
    config.jack.tryStartServer = MA_FALSE;
    config.pLog = &log;
    config.threadPriority = ma_thread_priority_highest;
    config.pulse.pApplicationName = "RhythmGame";
    config.pulse.tryAutoSpawn = MA_TRUE;

    if (const auto result =
          ma_context_init(backends.data(),
                          static_cast<ma_uint32>(backends.size()),
                          &config,
                          context.get());
        result != MA_SUCCESS) {
        throw std::runtime_error("Failed to initialize audio context.");
    }
    try {
        currentBackend = ma_get_backend_name(context->backend);
        auto devices = getDevices(*context);
        deviceNames.clear();
        deviceIds.clear();
        for (const auto& deviceId : devices) {
            deviceNames.append(deviceId.name);
            deviceIds.append(deviceId.id);
        }
        currentDevice =
          settings.value("audio/" + currentBackend + "/device", "").toString();
        if (!deviceNames.contains(currentDevice)) {
            setDeviceImpl("");
        } else {
            setDeviceImpl(currentDevice);
        }
    } catch (const std::exception& e) {
        ma_context_uninit(context.get());
        throw;
    }
}
AudioEngine::AudioEngine()
{
    ma_log_init(nullptr, &log);
    ma_log_register_callback(&log, ma_log_callback_init(logCallback, nullptr));
    auto backends = std::vector<ma_backend>(MA_BACKEND_COUNT);
    auto count = size_t{};
    const auto result =
      ma_get_enabled_backends(backends.data(), std::size(backends), &count);
    if (result != MA_SUCCESS) {
        throw std::runtime_error("Failed to get enabled backends.");
    }
    backends.resize(count);
    backends.erase(std::ranges::remove(backends, ma_backend_custom).begin(),
                   backends.end());
    for (const auto backend : backends) {
        backendNames.append(ma_get_backend_name(backend));
    }
    const auto backend = qgetenv("RHYTHMGAME_AUDIO_BACKEND");
    const auto preferredBackend = backend.isEmpty()
                                    ? settings.value("audio/backend").toString()
                                    : QString::fromUtf8(backend);
    const auto index = backendNames.indexOf(preferredBackend);
    if (index >= 0) {
        auto preferred = backends.begin() + index;
        std::rotate(backends.begin(), preferred, preferred + 1);
    }
    auto resourceManagerConfig = ma_resource_manager_config_init();
    resourceManagerConfig.jobThreadCount = std::thread::hardware_concurrency();
    if (ma_resource_manager_init(&resourceManagerConfig,
                                 resourceManager.get()) != MA_SUCCESS) {
        ma_log_uninit(&log);
        throw std::runtime_error("Failed to initialize resource manager.");
    }
    // The output device pulls from a stable mixer. Sounds do not need to be
    // recreated when the device or backend changes.
    auto engineConfig = ma_engine_config_init();
    engineConfig.pResourceManager = resourceManager.get();
    engineConfig.sampleRate = sampleRate;
    engineConfig.channels = channels;
    engineConfig.noDevice = MA_TRUE;
    if (ma_engine_init(&engineConfig, engine.get()) != MA_SUCCESS) {
        ma_resource_manager_uninit(resourceManager.get());
        ma_log_uninit(&log);
        throw std::runtime_error("Failed to initialize audio engine.");
    }
    try {
        try {
            setBackendImpl(backends);
        } catch (const std::runtime_error& e) {
            // A backend can initialize even when it has no playback device.
            // Keep the mixer clock running without changing the user's choice.
            if (currentBackend == ma_get_backend_name(ma_backend_null))
                throw;
            spdlog::warn("Audio startup failed ({}). Continuing without sound.",
                         e.what());
            constexpr ma_backend silent = ma_backend_null;
            setBackendImpl({ &silent, 1 });
        }
    } catch (...) {
        ma_engine_uninit(engine.get());
        ma_resource_manager_uninit(resourceManager.get());
        ma_log_uninit(&log);
        throw;
    }
}

AudioEngine::~AudioEngine()
{
    ma_device_uninit(device.get());
    ma_engine_uninit(engine.get());
    ma_resource_manager_uninit(resourceManager.get());
    ma_context_uninit(context.get());
    ma_log_uninit(&log);
}
auto
AudioEngine::getBackend() const -> QString
{
    return currentBackend;
}
void
AudioEngine::setBackend(const QString& backend)
{
    if (backend == currentBackend) {
        settings.setValue("audio/backend", backend);
        return;
    }
    if (backendNames.contains(backend)) {
        auto oldBackend = currentBackend;
        auto oldDeviceNames = deviceNames;
        auto oldDeviceIds = deviceIds;
        auto oldDevice = currentDevice;
        auto tempContext = std::move(context);
        auto tempDevice = std::move(device);
        ma_device_stop(tempDevice.get());
        context = std::make_unique<ma_context>();
        device = std::make_unique<ma_device>();
        try {
            ma_backend requested{};
            ma_get_backend_from_name(backend.toStdString().c_str(), &requested);
            setBackendImpl({ &requested, 1 });
            settings.setValue("audio/backend", currentBackend);
            if (oldBackend != currentBackend) {
                emit backendChanged();
            }
            if (oldDeviceNames != deviceNames) {
                emit deviceNamesChanged();
            }
            if (oldDevice != currentDevice) {
                emit deviceChanged();
            }
        } catch (const std::exception& e) {
            spdlog::error("Failed to set audio backend to {}: {}",
                          backend.toStdString(),
                          e.what());
            context = std::move(tempContext);
            device = std::move(tempDevice);
            deviceNames = std::move(oldDeviceNames);
            deviceIds = std::move(oldDeviceIds);
            currentBackend = std::move(oldBackend);
            currentDevice = std::move(oldDevice);
            ma_device_start(device.get());
            return;
        }
        ma_device_uninit(tempDevice.get());
        ma_context_uninit(tempContext.get());
    }
}
auto
AudioEngine::getDevice() const -> QString
{
    return currentDevice;
}
void
AudioEngine::setDevice(const QString& device)
{
    if ((deviceNames.contains(device) || device.isEmpty()) &&
        device != currentDevice) {
        auto oldDevice = currentDevice;
        auto tempDevice = std::move(this->device);
        ma_device_stop(tempDevice.get());
        this->device = std::make_unique<ma_device>();
        try {
            setDeviceImpl(device);
            if (oldDevice != currentDevice) {
                emit deviceChanged();
            }
        } catch (const std::exception& e) {
            spdlog::error("Failed to set audio device: {}", e.what());
            currentDevice = std::move(oldDevice);
            this->device = std::move(tempDevice);
            ma_device_start(this->device.get());
            return;
        }
        ma_device_uninit(tempDevice.get());
    }
}
auto
AudioEngine::getBackendNames() const -> QStringList
{
    return backendNames;
}
auto
AudioEngine::getDeviceNames() const -> QStringList
{
    return deviceNames;
}

} // namespace sounds
