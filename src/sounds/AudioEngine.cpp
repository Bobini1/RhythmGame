//
// Created by PC on 04/09/2025.
//

#include "AudioEngine.h"
#include "Sound.h"

#include <QByteArray>
#include <QThreadPool>
#include <QTimer>
#include <algorithm>
#include <atomic>
#include <future>
#include <optional>
#include <spdlog/spdlog.h>

#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

namespace sounds {
namespace {

void
logCallback(void* userData, ma_uint32 level, const char* message)
{
    if (static_cast<std::atomic_bool*>(userData)->load())
        return;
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

struct AudioEngine::Output
{
    ma_log log{};
    std::atomic_bool quiet;
    std::atomic<Output*>& owner;
    ma_engine* mixer;
    ma_context context{};
    bool initialized = false;
    Selection selection;
    QList<ma_device_id> ids;
    std::unique_ptr<ma_device> device;

    Output(bool probing, std::atomic<Output*>& reader, ma_engine* engine)
      : quiet(probing)
      , owner(reader)
      , mixer(engine)
    {
        ma_log_init(nullptr, &log);
        ma_log_register_callback(&log,
                                 ma_log_callback_init(logCallback, &quiet));
    }

    ~Output()
    {
        if (device)
            ma_device_uninit(device.get());
        if (initialized)
            ma_context_uninit(&context);
        ma_log_uninit(&log);
    }

    auto initialize(ma_backend backend, const InitContext& init) -> ma_result
    {
        auto config = ma_context_config_init();
        config.jack.pClientName = "RhythmGame";
        // JACK2's temporary server can exit between probing and activation.
        config.jack.tryStartServer = MA_FALSE;
        config.pLog = &log;
        config.threadPriority = ma_thread_priority_highest;
        config.pulse.pApplicationName = "RhythmGame";
        config.pulse.tryAutoSpawn = MA_TRUE;
        auto result = init(&backend, 1, &config, &context);
        if (result != MA_SUCCESS)
            return result;
        initialized = true;
        selection.backend = ma_get_backend_name(backend);
        ma_device_info* devices{};
        ma_uint32 count{};
        result =
          ma_context_get_devices(&context, &devices, &count, nullptr, nullptr);
        if (result == MA_SUCCESS) {
            for (ma_uint32 i = 0; i < count; ++i) {
                selection.devices.append(QString::fromUtf8(devices[i].name));
                ids.append(devices[i].id);
            }
        }
        // Opening the default device can work even if enumeration failed.
        return MA_SUCCESS;
    }

    static void read(ma_device* output,
                     void* frames,
                     const void*,
                     ma_uint32 count)
    {
        auto* self = static_cast<Output*>(output->pUserData);
        // Only the selected output may pull frames. A null owner means that
        // one callback is inside the mixer. Audio callbacks never wait.
        auto* expected = self;
        if (!self->owner.compare_exchange_strong(expected, nullptr)) {
            ma_silence_pcm_frames(
              frames, count, ma_format_f32, output->playback.channels);
            return;
        }
        ma_engine_read_pcm_frames(self->mixer, frames, count, nullptr);
        self->owner.store(self);
    }

    auto open(const QString& name) -> ma_result
    {
        const auto index = selection.devices.indexOf(name);
        if (!name.isEmpty() && index < 0)
            return MA_NO_DEVICE;
        auto config = ma_device_config_init(ma_device_type_playback);
        config.playback.format = ma_format_f32;
        config.playback.channels = ma_engine_get_channels(mixer);
        config.playback.pDeviceID = name.isEmpty() ? nullptr : &ids.at(index);
        config.sampleRate = ma_engine_get_sample_rate(mixer);
        config.periodSizeInFrames = 128;
        config.noFixedSizedCallback = MA_TRUE;
        config.wasapi.noAutoStreamRouting =
          static_cast<ma_bool8>(!name.isEmpty());
        config.wasapi.usage = ma_wasapi_usage_games;
        config.performanceProfile = ma_performance_profile_low_latency;
        config.dataCallback = read;
        config.pUserData = this;

        auto next = std::make_unique<ma_device>();
        auto result = ma_device_init(&context, &config, next.get());
        if (result != MA_SUCCESS)
            return result;
        if (device) {
            result = ma_device_stop(device.get());
            if (result != MA_SUCCESS) {
                ma_device_uninit(next.get());
                return result;
            }
        }
        result = ma_device_start(next.get());
        if (result != MA_SUCCESS) {
            ma_device_uninit(next.get());
            if (device)
                ma_device_start(device.get());
            return result;
        }
        if (device)
            ma_device_uninit(device.get());
        device = std::move(next);
        selection.device = name;
        return MA_SUCCESS;
    }
};

// Keep context creation and destruction on the same thread (Windows COM).
// Only startup and explicit settings changes wait for that thread.
struct AudioEngine::OutputControl
{
    QThreadPool worker;
    InitContext init;
    ma_engine* engine;
    std::atomic<Output*> owner{ nullptr };
    std::unique_ptr<Output> active;
    std::vector<ma_backend> order;

    OutputControl(InitContext initialize, ma_engine* mixer)
      : init(std::move(initialize))
      , engine(mixer)
    {
        worker.setMaxThreadCount(1);
        worker.setExpiryTimeout(-1);
    }

    ~OutputControl()
    {
        worker.start([this] { active.reset(); });
        worker.waitForDone();
    }

    auto run(auto operation)
    {
        std::packaged_task task(std::move(operation));
        auto result = task.get_future();
        worker.start(std::move(task));
        return result.get();
    }

    enum class Request
    {
        Startup,
        Recovery,
        Manual
    };

    auto select(ma_backend backend, const QString& saved, Request request)
      -> bool
    {
        const auto probing = request == Request::Recovery;
        auto candidate = std::make_unique<Output>(probing, owner, engine);
        auto result = candidate->initialize(backend, init);
        if (result == MA_SUCCESS) {
            const bool named =
              !saved.isEmpty() && candidate->selection.devices.contains(saved);
            result = candidate->open(named ? saved : QString{});
            if (named && request != Request::Manual && result != MA_SUCCESS)
                result = candidate->open({});
        }
        if (result != MA_SUCCESS) {
            if (!probing)
                spdlog::warn("Cannot start {} playback: {}",
                             ma_get_backend_name(backend),
                             ma_result_description(result));
            return false;
        }
        // Hand off between callbacks, before waiting for the old driver to
        // shut down. Only this worker changes the selected output.
        auto* previous = active.get();
        while (!owner.compare_exchange_strong(previous, candidate.get())) {
            previous = active.get();
            std::this_thread::yield();
        }
        candidate->quiet = false;
        active = std::move(candidate);
        return true;
    }

    auto findOutput(Request request) -> std::optional<Selection>
    {
        QSettings preferences;
        for (auto backend : order) {
            if (request == Request::Recovery && backend == ma_backend_null)
                continue;
            const auto key = QStringLiteral("audio/%1/device")
                               .arg(ma_get_backend_name(backend));
            if (select(backend, preferences.value(key).toString(), request))
                return active->selection;
        }
        return std::nullopt;
    }
};

AudioEngine::AudioEngine()
  : AudioEngine(ma_context_init)
{
}

AudioEngine::AudioEngine(InitContext initContext)
{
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
        if (backends.front() == ma_backend_null)
            backends.resize(1);
    }
    auto resourceManagerConfig = ma_resource_manager_config_init();
    resourceManagerConfig.jobThreadCount = std::thread::hardware_concurrency();
    if (ma_resource_manager_init(&resourceManagerConfig,
                                 resourceManager.get()) != MA_SUCCESS) {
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
        throw std::runtime_error("Failed to initialize audio engine.");
    }
    try {
        control =
          std::make_unique<OutputControl>(std::move(initContext), engine.get());
        control->order = std::move(backends);
        const auto selection = control->run([this] {
            return control->findOutput(OutputControl::Request::Startup);
        });
        if (!selection)
            throw std::runtime_error("Failed to initialize audio output.");
        current = *selection;
        if (current.backend == ma_get_backend_name(ma_backend_null) &&
            control->order.size() > 1) {
            spdlog::warn(
              "No audio output available. Retrying while playing silently.");
            scheduleRecovery();
        }
    } catch (...) {
        control.reset();
        ma_engine_uninit(engine.get());
        ma_resource_manager_uninit(resourceManager.get());
        throw;
    }
}

AudioEngine::~AudioEngine()
{
    control.reset();
    ma_engine_uninit(engine.get());
    ma_resource_manager_uninit(resourceManager.get());
}

void
AudioEngine::scheduleRecovery()
{
    const auto generation = recoveryGeneration;
    QTimer::singleShot(std::chrono::seconds(1), this, [this, generation] {
        if (generation != recoveryGeneration)
            return;
        control->worker.start([this, generation, output = control.get()] {
            auto recovered =
              output->findOutput(OutputControl::Request::Recovery);
            QMetaObject::invokeMethod(
              this,
              [this, generation, recovered] {
                  if (generation != recoveryGeneration)
                      return;
                  if (!recovered) {
                      scheduleRecovery();
                      return;
                  }
                  spdlog::info("Audio playback recovered using {}.",
                               recovered->backend.toStdString());
                  publish(*recovered);
              },
              Qt::QueuedConnection);
        });
    });
}

void
AudioEngine::publish(Selection selection)
{
    const auto old = std::exchange(current, std::move(selection));
    if (old.backend != current.backend)
        emit backendChanged();
    if (old.devices != current.devices)
        emit deviceNamesChanged();
    if (old.device != current.device)
        emit deviceChanged();
}

auto
AudioEngine::getBackend() const -> QString
{
    return current.backend;
}

void
AudioEngine::setBackend(const QString& backend)
{
    if (!backendNames.contains(backend))
        return;
    const auto saved =
      settings.value("audio/" + backend + "/device").toString();
    auto selected = control->run([&]() -> std::optional<Selection> {
        if (control->active->selection.backend != backend) {
            ma_backend requested{};
            ma_get_backend_from_name(backend.toStdString().c_str(), &requested);
            if (!control->select(
                  requested, saved, OutputControl::Request::Manual))
                return std::nullopt;
        }
        return control->active->selection;
    });
    if (selected) {
        ++recoveryGeneration;
        settings.setValue("audio/backend", backend);
        publish(*selected);
    }
}

auto
AudioEngine::getDevice() const -> QString
{
    return current.device;
}

void
AudioEngine::setDevice(const QString& name)
{
    if (!name.isEmpty() && !current.devices.contains(name))
        return;
    if (name == current.device) {
        // The default may already be active because the saved device failed.
        settings.setValue("audio/" + current.backend + "/device", name);
        return;
    }
    const auto selected = control->run([&]() -> std::optional<Selection> {
        auto& output = *control->active;
        if (output.selection.backend != current.backend)
            return std::nullopt;
        const auto result = output.open(name);
        if (result != MA_SUCCESS) {
            spdlog::error("Cannot change audio device: {}",
                          ma_result_description(result));
            return std::nullopt;
        }
        return output.selection;
    });
    if (selected) {
        settings.setValue("audio/" + current.backend + "/device", name);
        publish(*selected);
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
    return current.devices;
}

} // namespace sounds
