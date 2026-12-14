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
#include <chrono>
#include <future>
#include <optional>
#include <spdlog/spdlog.h>

#include <stdexcept>
#include <thread>
#include <utility>

namespace audio {
namespace {

void
logCallback(void* userData, ma_uint32 level, const char* message)
{
    if (static_cast<std::atomic_bool*>(userData)->load()) {
        return;
    }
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
    if (attachedChartSounds.erase(sound) != 0u) {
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
        if (ma_sound_is_playing(sound)) {
            return false;
        }
        ma_node_detach_output_bus(sound, 0);
        return true;
    });
    chartSoundCleanupPending = !attachedChartSounds.empty();
    if (chartSoundCleanupPending) {
        QTimer::singleShot(std::chrono::milliseconds(100),
                           this,
                           &AudioEngine::detachFinishedChartSounds);
    }
}

struct AudioEngine::Output
{
    ma_log log{};
    std::atomic_bool quiet;
    std::atomic<Output*>& owner;
    QTimer& deviceCheck;
    std::atomic_bool receivedFrames{ true };
    ma_engine* mixer;
    ma_context context{};
    bool initialized = false;
    ma_backend backend{};
    QString savedDevice;
    Selection selection;
    QList<ma_device_id> ids;
    qsizetype defaultIndex = -1;
    std::optional<ma_device_id> openedId;
    std::unique_ptr<ma_device> device;

    Output(bool probing,
           std::atomic<Output*>& reader,
           QTimer& check,
           ma_engine* initialEngine)
      : quiet(probing)
      , owner(reader)
      , deviceCheck(check)
      , mixer(initialEngine)
    {
        ma_log_init(nullptr, &log);
        ma_log_register_callback(&log,
                                 ma_log_callback_init(logCallback, &quiet));
    }

    ~Output()
    {
        if (device) {
            ma_device_uninit(device.get());
        }
        if (initialized) {
            ma_context_uninit(&context);
        }
        ma_log_uninit(&log);
    }

    auto initialize(ma_backend requested, const InitContext& init) -> ma_result
    {
        backend = requested;
        auto config = ma_context_config_init();
        config.jack.pClientName = "RhythmGame";
        // JACK2's temporary server can exit between probing and activation.
        config.jack.tryStartServer = MA_FALSE;
        config.pLog = &log;
        config.threadPriority = ma_thread_priority_highest;
        config.pulse.pApplicationName = "RhythmGame";
        config.pulse.tryAutoSpawn = MA_TRUE;
        auto result = init(&backend, 1, &config, &context);
        if (result != MA_SUCCESS) {
            return result;
        }
        initialized = true;
        selection.backend = ma_get_backend_name(backend);
        // Opening the default device can work even if enumeration failed.
        refreshDevices();
        return MA_SUCCESS;
    }

    void refreshDevices()
    {
        ma_device_info* devices{};
        ma_uint32 count{};
        if (ma_context_get_devices(
              &context, &devices, &count, nullptr, nullptr) != MA_SUCCESS) {
            return;
        }

        selection.devices.clear();
        ids.clear();
        defaultIndex = -1;
        for (ma_uint32 i = 0; i < count; ++i) {
            if (devices[i].isDefault != 0u) {
                defaultIndex = i;
            }
            selection.devices.append(QString::fromUtf8(devices[i].name));
            ids.append(devices[i].id);
        }
    }

    auto needsRecovery() -> bool
    {
        // Some drivers stop supplying buffers without reporting a stop.
        if ((ma_device_is_started(device.get()) == 0u) ||
            !receivedFrames.exchange(false, std::memory_order_relaxed)) {
            return true;
        }
        if (!openedId) {
            return false;
        }
        if (!selection.device.isEmpty()) {
            const auto index = selection.devices.indexOf(selection.device);
            return index < 0 ||
                   (ma_device_id_equal(&*openedId, &ids.at(index)) == 0u);
        }
        // WASAPI reroutes the default stream itself.
        if (ids.isEmpty()) {
            return true;
        }
        return backend != ma_backend_wasapi && defaultIndex >= 0 &&
               (ma_device_id_equal(&*openedId, &ids.at(defaultIndex)) == 0u);
    }

    static void notify(const ma_device_notification* notification)
    {
        if (notification->type != ma_device_notification_type_stopped) {
            return;
        }
        auto* self = static_cast<Output*>(notification->pDevice->pUserData);
        if (self->owner.load() != self) {
            return;
        }
        // Let the driver complete a possible automatic reroute before checking.
        auto* timer = &self->deviceCheck;
        QMetaObject::invokeMethod(
          timer,
          [timer] {
              if (timer->isActive()) {
                  timer->start(50);
              }
          },
          Qt::QueuedConnection);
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
        self->receivedFrames.store(true, std::memory_order_relaxed);
        ma_engine_read_pcm_frames(self->mixer, frames, count, nullptr);
        self->owner.store(self);
    }

    auto open(const QString& name) -> ma_result
    {
        const auto index = selection.devices.indexOf(name);
        if (!name.isEmpty() && index < 0) {
            return MA_NO_DEVICE;
        }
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
        config.notificationCallback = notify;
        config.pUserData = this;

        auto next = std::make_unique<ma_device>();
        auto result = ma_device_init(&context, &config, next.get());
        if (result != MA_SUCCESS) {
            return result;
        }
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
            if (device) {
                ma_device_start(device.get());
            }
            return result;
        }
        if (device) {
            ma_device_uninit(device.get());
        }
        device = std::move(next);
        selection.device = name;
        const auto route = name.isEmpty() ? defaultIndex : index;
        openedId = route >= 0 ? std::optional{ ids.at(route) } : std::nullopt;
        receivedFrames = true;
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
    QTimer deviceCheck;
    std::unique_ptr<Output> active;
    QList<ma_backend> order;
    std::optional<ma_backend> preferred;

    OutputControl(InitContext initialize, ma_engine* mixer)
      : init(std::move(initialize))
      , engine(mixer)
    {
        worker.setMaxThreadCount(1);
        worker.setExpiryTimeout(-1);
        deviceCheck.setSingleShot(true);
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

    void scheduleCheck()
    {
        if (preferred == ma_backend_null) {
            deviceCheck.stop();
        } else {
            deviceCheck.start(std::chrono::seconds(1));
        }
    }

    enum class Request
    {
        Startup,
        Recovery,
        Restore,
        Manual
    };

    auto select(ma_backend backend, const QString& saved, Request request)
      -> bool
    {
        const auto probing =
          request == Request::Recovery || request == Request::Restore;
        auto candidate =
          std::make_unique<Output>(probing, owner, deviceCheck, engine);
        auto result = candidate->initialize(backend, init);
        if (result == MA_SUCCESS) {
            // Never replace a working fallback with another fallback.
            candidate->savedDevice = saved;
            const auto named = !saved.isEmpty() &&
                               (request == Request::Restore ||
                                candidate->selection.devices.contains(saved));
            result = candidate->open(named ? saved : QString{});
            if (named && result != MA_SUCCESS &&
                (request == Request::Startup || request == Request::Recovery)) {
                result = candidate->open({});
            }
        }
        if (result != MA_SUCCESS) {
            if (!probing) {
                spdlog::warn("Cannot start {} playback: {}",
                             ma_get_backend_name(backend),
                             ma_result_description(result));
            }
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

    auto selectSaved(ma_backend backend, Request request) -> bool
    {
        const auto key =
          QStringLiteral("audio/%1/device").arg(ma_get_backend_name(backend));
        return select(backend, QSettings().value(key).toString(), request);
    }

    auto findOutput(Request request) -> std::optional<Selection>
    {
        if (preferred && selectSaved(*preferred, request)) {
            return active->selection;
        }
        if (preferred == ma_backend_null) {
            return std::nullopt;
        }
        for (auto backend : order) {
            if (backend == preferred || (backend == ma_backend_null && active &&
                                         active->backend == ma_backend_null)) {
                continue;
            }
            if (selectSaved(backend, request)) {
                // Remember the first working backend for this session only.
                if (!preferred && backend != ma_backend_null) {
                    preferred = backend;
                }
                return active->selection;
            }
        }
        return std::nullopt;
    }

    auto refresh() -> Selection
    {
        const auto silent = active->backend == ma_backend_null;
        if (!silent) {
            active->refreshDevices();
        }
        if (silent || active->needsRecovery()) {
            findOutput(Request::Recovery);
        } else if (preferred && *preferred != active->backend) {
            selectSaved(*preferred, Request::Restore);
        } else if (active->selection.device != active->savedDevice &&
                   active->selection.devices.contains(active->savedDevice)) {
            select(active->backend, active->savedDevice, Request::Restore);
        }
        return active->selection;
    }
};

AudioEngine::AudioEngine()
  : AudioEngine(ma_context_init)
{
}

AudioEngine::AudioEngine(InitContext initContext)
{
    auto backends = QList<ma_backend>(MA_BACKEND_COUNT);
    auto count = size_t{};
    const auto result =
      ma_get_enabled_backends(backends.data(), MA_BACKEND_COUNT, &count);
    if (result != MA_SUCCESS) {
        throw std::runtime_error("Failed to get enabled backends.");
    }
    backends.resize(static_cast<qsizetype>(count));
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
    engineConfig.sampleRate = static_cast<ma_uint32>(sampleRate);
    engineConfig.channels = static_cast<ma_uint32>(channels);
    engineConfig.noDevice = MA_TRUE;
    if (ma_engine_init(&engineConfig, engine.get()) != MA_SUCCESS) {
        ma_resource_manager_uninit(resourceManager.get());
        throw std::runtime_error("Failed to initialize audio engine.");
    }
    try {
        control =
          std::make_unique<OutputControl>(std::move(initContext), engine.get());
        control->order = std::move(backends);
        if (index >= 0) {
            control->preferred = control->order.at(index);
        }
        const auto selection = control->run([this] {
            return control->findOutput(OutputControl::Request::Startup);
        });
        if (!selection) {
            throw std::runtime_error("Failed to initialize audio output.");
        }
        current = *selection;
        connect(&control->deviceCheck,
                &QTimer::timeout,
                this,
                &AudioEngine::checkOutput);
        if (control->preferred != ma_backend_null &&
            current.backend == ma_get_backend_name(ma_backend_null)) {
            spdlog::warn(
              "No audio output available. Retrying while playing silently.");
        }
        control->scheduleCheck();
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
AudioEngine::checkOutput()
{
    const auto generation = recoveryGeneration;
    control->worker.start([this, generation, output = control.get()] {
        const auto selected = output->refresh();
        QMetaObject::invokeMethod(
          this,
          [this, generation, selected] {
              if (generation != recoveryGeneration) {
                  return;
              }
              if (selected.backend != current.backend ||
                  selected.device != current.device) {
                  spdlog::info("Audio output switched to {} ({}).",
                               selected.backend.toStdString(),
                               selected.device.isEmpty()
                                 ? "default"
                                 : selected.device.toStdString());
              }
              publish(selected);
          },
          Qt::QueuedConnection);
    });
}

void
AudioEngine::publish(Selection selection)
{
    // A manual selection can overtake a queued result from the worker.
    ++recoveryGeneration;
    control->scheduleCheck();
    const auto old = std::exchange(current, std::move(selection));
    if (old.backend != current.backend) {
        emit backendChanged();
    }
    if (old.devices != current.devices) {
        emit deviceNamesChanged();
    }
    if (old.device != current.device) {
        emit deviceChanged();
    }
}

auto
AudioEngine::getBackend() const -> QString
{
    return current.backend;
}

void
AudioEngine::setBackend(const QString& backend)
{
    const auto index = backendNames.indexOf(backend);
    if (index < 0) {
        return;
    }
    const auto requested = control->order.at(index);
    auto selected = control->run([&]() -> std::optional<Selection> {
        if (control->active->backend != requested &&
            !control->selectSaved(requested, OutputControl::Request::Manual)) {
            return std::nullopt;
        }
        control->preferred = requested;
        return control->active->selection;
    });
    if (selected) {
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
    if (!name.isEmpty() && !current.devices.contains(name)) {
        return;
    }
    const auto backend =
      control->order.at(backendNames.indexOf(current.backend));
    const auto selected = control->run([&]() -> std::optional<Selection> {
        if (control->active->backend != backend) {
            if (!control->select(
                  backend, name, OutputControl::Request::Restore)) {
                return std::nullopt;
            }
        } else if (control->active->selection.device != name) {
            const auto result = control->active->open(name);
            if (result != MA_SUCCESS) {
                spdlog::error("Cannot change audio device: {}",
                              ma_result_description(result));
                return std::nullopt;
            }
        }
        // Choosing the already active default also clears a missing preference.
        control->active->savedDevice = name;
        return control->active->selection;
    });
    if (selected) {
        if (backend != ma_backend_null && backend != control->preferred) {
            control->preferred = backend;
            settings.setValue("audio/backend", current.backend);
        }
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

} // namespace audio
