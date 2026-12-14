//
// Created by bobini on 09.12.23.
//

#include "InputTranslator.h"

#include "GamepadManager.h"
#include "db/SqliteCppDb.h"
#include "support/Compress.h"
#include "support/NullVariant.h"
#include "gameplay/GeneratePermutation.h"

#include <QKeyEvent>
#include <QVariant>
#include <algorithm>
#include <array>
#include <cmath>
#include <spdlog/spdlog.h>
#ifdef _WIN32
#include <windows.h>
#elif defined(__linux__)
#include <xkbcommon/xkbcommon.h>
#endif

namespace input {
namespace {
constexpr double beatorajaAnalogScratchTickSize = 0.009;
constexpr double maxDebounceMs =
  static_cast<double>(std::numeric_limits<int>::max());

constexpr auto
buttonIndex(BmsKey button) -> std::size_t
{
    return static_cast<std::size_t>(button);
}

auto
normalizeDebounceMs(double value) -> double
{
    if (std::isnan(value)) {
        return 0.0;
    }
    return std::clamp(value, 0.0, maxDebounceMs);
}

auto
scratchAxisDelta(double oldValue, double newValue) -> double
{
    auto analogDiff = newValue - oldValue;
    if (analogDiff > 1.0) {
        analogDiff -= 2.0;
    } else if (analogDiff < -1.0) {
        analogDiff += 2.0;
    }
    return analogDiff;
}

auto
encodeMidiCode(int channel, int number) -> quint32
{
    return static_cast<quint32>((channel << 8) | number);
}

auto
midiKey(MidiDevice device,
        Key::Device type,
        int channel,
        int number,
        Key::Direction direction = Key::Direction::None) -> Key
{
    return Key{ QVariant::fromValue(std::move(device)),
                type,
                encodeMidiCode(channel, number),
                direction };
}
}

auto
Key::getMidi() const -> QVariant
{
    return gamepad.canConvert<MidiDevice>() ? gamepad : support::nullVariant();
}

auto
Key::operator<=>(const Key& key) const -> std::weak_ordering
{
    auto gp1 = gamepad.canConvert<Gamepad>();
    auto gp2 = key.gamepad.canConvert<Gamepad>();
    if (gp1 && gp2) {
        auto gp1obj = gamepad.value<Gamepad>();
        auto gp2obj = key.gamepad.value<Gamepad>();
        return std::tie(gp1obj, device, code, direction) <=>
               std::tie(gp2obj, key.device, key.code, key.direction);
    }
    if (gp1) {
        return std::strong_ordering::less;
    }
    if (gp2) {
        return std::strong_ordering::greater;
    }
    auto midi1 = gamepad.canConvert<MidiDevice>();
    auto midi2 = key.gamepad.canConvert<MidiDevice>();
    if (midi1 && midi2) {
        auto midi1obj = gamepad.value<MidiDevice>();
        auto midi2obj = key.gamepad.value<MidiDevice>();
        return std::tie(midi1obj, device, code, direction) <=>
               std::tie(midi2obj, key.device, key.code, key.direction);
    }
    if (midi1) {
        return std::strong_ordering::less;
    }
    if (midi2) {
        return std::strong_ordering::greater;
    }
    return std::tie(device, code, direction) <=>
           std::tie(key.device, key.code, key.direction);
}

auto
Key::operator==(const Key& key) const -> bool
{
    return (*this <=> key) == std::strong_ordering::equal;
}
auto
Key::operator!=(const Key& key) const -> bool
{
    return !(*this == key);
}

auto
isScratch(const BmsKey key) -> bool
{
    return key == BmsKey::Col1sUp || key == BmsKey::Col1sDown ||
           key == BmsKey::Col2sUp || key == BmsKey::Col2sDown;
}

auto
invertScratch(const BmsKey key) -> BmsKey
{
    switch (key) {
        case BmsKey::Col1sUp:
            return BmsKey::Col1sDown;
        case BmsKey::Col1sDown:
            return BmsKey::Col1sUp;
        case BmsKey::Col2sUp:
            return BmsKey::Col2sDown;
        case BmsKey::Col2sDown:
            return BmsKey::Col2sUp;
        default:
            return key;
    }
}

auto
removeButtonMappings(QHash<Key, BmsKey>& config, BmsKey button) -> bool
{
    auto modified = false;
    for (auto it = config.begin(); it != config.end();) {
        if (it.value() == button) {
            it = config.erase(it);
            modified = true;
        } else {
            ++it;
        }
    }
    return modified;
}

auto
removeDuplicateButtonMappings(QHash<Key, BmsKey>& config) -> bool
{
    constexpr auto keyCount = magic_enum::enum_count<BmsKey>();
    auto seen = std::array<bool, keyCount>{};
    auto modified = false;
    for (auto it = config.begin(); it != config.end();) {
        const auto index = static_cast<std::size_t>(it.value());
        if (index >= keyCount || seen[index]) {
            it = config.erase(it);
            modified = true;
        } else {
            seen[index] = true;
            ++it;
        }
    }
    return modified;
}

auto
AnalogAxisConfig::getTriggerThreshold() const -> double
{
    return triggerThreshold;
}
void
AnalogAxisConfig::setTriggerThreshold(double value)
{
    value = std::clamp(value, 0.0, 1.0);
    if (triggerThreshold == value) {
        return;
    }
    triggerThreshold = value;
    emit triggerThresholdChanged();
}
auto
AnalogAxisConfig::getReleaseThreshold() const -> double
{
    return releaseThreshold;
}
void
AnalogAxisConfig::setReleaseThreshold(double value)
{
    value = std::clamp(value, 0.0, 1.0);
    if (releaseThreshold == value) {
        return;
    }
    releaseThreshold = value;
    emit releaseThresholdChanged();
}
auto
AnalogAxisConfig::getTimeout() const -> uint
{
    return timeout;
}
void
AnalogAxisConfig::setTimeout(uint value)
{
    if (timeout == value) {
        return;
    }
    timeout = value;
    emit timeoutChanged();
}
auto
AnalogAxisConfig::getScratchAlgorithm() const -> ScratchAlgorithm
{
    return algorithm;
}
void
AnalogAxisConfig::setScratchAlgorithm(ScratchAlgorithm value)
{
    if (algorithm == value) {
        return;
    }
    algorithm = value;
    emit scratchAlgorithmChanged();
}
AnalogAxisConfig::AnalogAxisConfig(QObject* parent)
  : QObject(parent)
{
}

void
InputTranslator::pressButton(BmsKey button, int64_t time)
{
    button = mappedButton(button);
    const auto index = buttonIndex(button);
    auto& state = buttons[index];
    if (state.physicallyPressed) {
        return;
    }
    state.physicallyPressed = true;
    if (state.pendingRelease.has_value()) {
        const auto pendingRelease = *state.pendingRelease;
        const auto inputDeadlineReached =
          pendingRelease.inputDeadline.has_value() &&
          time >= *pendingRelease.inputDeadline;
        const auto timerDeadlineReached =
          state.debounceTimer.remainingTime() <= 0;
        state.pendingRelease.reset();
        state.debounceTimer.stop();
        if (!inputDeadlineReached && !timerDeadlineReached) {
            return;
        }
        finishRelease(button, pendingRelease.timestamp);
    }
    if (state.logicallyPressed) {
        return;
    }
    state.logicallyPressed = true;
    switch (button) {
        case BmsKey::Col11:
            emit col11Changed();
            break;

        case BmsKey::Col12:
            emit col12Changed();
            break;

        case BmsKey::Col13:
            emit col13Changed();
            break;

        case BmsKey::Col14:
            emit col14Changed();
            break;

        case BmsKey::Col15:
            emit col15Changed();
            break;

        case BmsKey::Col16:
            emit col16Changed();
            break;

        case BmsKey::Col17:
            emit col17Changed();
            break;

        case BmsKey::Col1sUp:
            emit col1sUpChanged();
            break;

        case BmsKey::Col1sDown:
            emit col1sDownChanged();
            break;

        case BmsKey::Col21:
            emit col21Changed();
            break;

        case BmsKey::Col22:
            emit col22Changed();
            break;

        case BmsKey::Col23:
            emit col23Changed();
            break;

        case BmsKey::Col24:
            emit col24Changed();
            break;

        case BmsKey::Col25:
            emit col25Changed();
            break;

        case BmsKey::Col26:
            emit col26Changed();
            break;

        case BmsKey::Col27:
            emit col27Changed();
            break;

        case BmsKey::Col2sUp:
            emit col2sUpChanged();
            break;

        case BmsKey::Col2sDown:
            emit col2sDownChanged();
            break;

        case BmsKey::Start1:
            emit start1Changed();
            break;

        case BmsKey::Select1:
            emit select1Changed();
            break;

        case BmsKey::Start2:
            emit start2Changed();
            break;

        case BmsKey::Select2:
            emit select2Changed();
            break;
    }
    emit buttonPressed(button, time);
    if (isScratch(button)) {
        for (const auto& [key, value] : config.asKeyValueRange()) {
            if (value == button && key.device == Key::Device::Axis) {
                auto it =
                  axisConfig.find({ key.gamepad.value<Gamepad>(), key.code });
                if (it != axisConfig.end()) {
                    if (const auto& conf = *it->second;
                        conf.getScratchAlgorithm() ==
                        AnalogAxisConfig::ScratchAlgorithmAnalog) {
                        return;
                    }
                    break;
                }
            }
        }
    }
    auto& timer = tickTimers[index];
    if (state.logicallyPressed) {
        emitTick(button);
    }
    if (state.logicallyPressed) {
        timer.start();
    }
}
void
InputTranslator::releaseButton(BmsKey button, int64_t time, ReleaseMode mode)
{
    button = mappedButton(button);
    const auto index = buttonIndex(button);
    auto& state = buttons[index];
    if (!state.physicallyPressed && mode == ReleaseMode::Debounced) {
        return;
    }
    state.physicallyPressed = false;
    if (!state.logicallyPressed) {
        return;
    }
    if (mode == ReleaseMode::Debounced && debounceMs > 0.0) {
        const auto interval = debounceInterval();
        state.pendingRelease = PendingRelease{
            .timestamp = time,
            .inputDeadline = time + interval.count(),
        };
        state.debounceTimer.start(interval);
        return;
    }
    state.pendingRelease.reset();
    state.debounceTimer.stop();
    finishRelease(button, time);
}

void
InputTranslator::commitPendingRelease(BmsKey button)
{
    auto& state = buttons[buttonIndex(button)];
    if (!state.pendingRelease.has_value() || state.physicallyPressed) {
        return;
    }
    const auto releaseTime = state.pendingRelease->timestamp;
    state.pendingRelease.reset();
    finishRelease(button, releaseTime);
}

void
InputTranslator::finishRelease(BmsKey button, int64_t time)
{
    const auto index = buttonIndex(button);
    auto& state = buttons[index];
    if (!state.logicallyPressed) {
        return;
    }
    state.pendingRelease.reset();
    state.logicallyPressed = false;
    tickNumbers[index] = 0;
    switch (button) {
        case BmsKey::Col11:
            emit col11Changed();
            break;

        case BmsKey::Col12:
            emit col12Changed();
            break;

        case BmsKey::Col13:
            emit col13Changed();
            break;

        case BmsKey::Col14:
            emit col14Changed();
            break;

        case BmsKey::Col15:
            emit col15Changed();
            break;

        case BmsKey::Col16:
            emit col16Changed();
            break;

        case BmsKey::Col17:
            emit col17Changed();
            break;

        case BmsKey::Col1sUp:
            emit col1sUpChanged();
            break;

        case BmsKey::Col1sDown:
            emit col1sDownChanged();
            break;

        case BmsKey::Col21:
            emit col21Changed();
            break;

        case BmsKey::Col22:
            emit col22Changed();
            break;

        case BmsKey::Col23:
            emit col23Changed();
            break;

        case BmsKey::Col24:
            emit col24Changed();
            break;

        case BmsKey::Col25:
            emit col25Changed();
            break;

        case BmsKey::Col26:
            emit col26Changed();
            break;

        case BmsKey::Col27:
            emit col27Changed();
            break;

        case BmsKey::Col2sUp:
            emit col2sUpChanged();
            break;

        case BmsKey::Col2sDown:
            emit col2sDownChanged();
            break;

        case BmsKey::Start1:
            emit start1Changed();
            break;

        case BmsKey::Select1:
            emit select1Changed();
            break;

        case BmsKey::Start2:
            emit start2Changed();
            break;

        case BmsKey::Select2:
            emit select2Changed();
            break;
    }
    emit buttonReleased(button, time);
    auto& timer = tickTimers[index];
    timer.stop();
}

auto
InputTranslator::debounceInterval() const -> std::chrono::milliseconds
{
    return std::chrono::milliseconds{ static_cast<int64_t>(
      std::ceil(debounceMs)) };
}
void
InputTranslator::unpressAndUnbind(const Key& key, int64_t time)
{
    if (auto found = config.find(key); found != config.end()) {
        releaseButton(*found, time, ReleaseMode::Immediate);
        config.erase(found);
    }
}

void
InputTranslator::bindKeyToButton(const Key& key, BmsKey button, int64_t time)
{
    unpressAndUnbind(key, time);
    removeButtonMappings(config, button);
    config[key] = button;
}
void
InputTranslator::saveKeyConfig() const
{
    auto statement =
      db->createStatement("INSERT OR REPLACE INTO properties (key, value) "
                          "VALUES (?, ?)");
    statement.bind(1, popnActive ? "popn_key_config" : "key_config");
    const auto data = support::compress(config);
    statement.bindBlob(2, data);
    statement.execute();
}

struct GamepadAxisConfig
{
    Gamepad gamepad;
    Uint8 axis{};
    AnalogAxisConfig* config{};

    friend auto operator<<(QDataStream& stream,
                           const GamepadAxisConfig& configArg) -> QDataStream&
    {
        return stream << configArg.gamepad << configArg.axis
                      << configArg.config->getTriggerThreshold()
                      << configArg.config->getReleaseThreshold()
                      << configArg.config->getTimeout()
                      << static_cast<int>(
                           configArg.config->getScratchAlgorithm());
    }
    friend auto operator>>(QDataStream& stream, GamepadAxisConfig& configArg)
      -> QDataStream&
    {
        int algorithm{};
        double triggerThreshold{}, releaseThreshold{};
        uint timeout{};
        stream >> configArg.gamepad >> configArg.axis >> triggerThreshold >>
          releaseThreshold >> timeout >> algorithm;
        configArg.config = new AnalogAxisConfig();
        configArg.config->setScratchAlgorithm(
          static_cast<AnalogAxisConfig::ScratchAlgorithm>(algorithm));
        configArg.config->setTriggerThreshold(triggerThreshold);
        configArg.config->setReleaseThreshold(releaseThreshold);
        configArg.config->setTimeout(timeout);
        return stream;
    }
};

void
InputTranslator::saveAnalogAxisConfig() const
{
    auto statement =
      db->createStatement("INSERT OR REPLACE INTO properties (key, value) "
                          "VALUES ('analog_axis_config', ?)");
    auto array = QList<GamepadAxisConfig>{};
    auto defaultConfig = AnalogAxisConfig{};
    for (const auto& [key, axis] : axisConfig) {
        if (defaultConfig.getTriggerThreshold() ==
              axis->getTriggerThreshold() &&
            defaultConfig.getReleaseThreshold() ==
              axis->getReleaseThreshold() &&
            defaultConfig.getTimeout() == axis->getTimeout() &&
            defaultConfig.getScratchAlgorithm() ==
              axis->getScratchAlgorithm()) {
            continue;
        }
        array.append(GamepadAxisConfig{ key.first, key.second, axis });
    }
    auto configData = support::compress(array);
    statement.bindBlob(1, configData);
    statement.execute();
}
void
InputTranslator::handleAxisChange(const Gamepad& gamepad,
                                  Uint8 axis,
                                  int64_t time,
                                  bool analog,
                                  int analogTickCount)
{
    auto scratchKey = std::pair{ gamepad, axis };
    auto& scratch = scratches[scratchKey];
    auto keyLookup = Key{
        QVariant::fromValue(gamepad), Key::Device::Axis, axis, scratch.direction
    };
    if (isConfiguring() && isScratch(*configuredButton) &&
        keyLookup.direction != Key::Direction::None) {
        auto button = *configuredButton;
        setConfiguredButton({});
        bindKeyToButton(keyLookup, button, time);
        keyLookup.direction = keyLookup.direction == Key::Direction::Up
                                ? Key::Direction::Down
                                : Key::Direction::Up;
        bindKeyToButton(keyLookup, invertScratch(button), time);
        emit keyConfigModified();
    } else {
        auto unpressBoth = keyLookup.direction == Key::Direction::None;
        if (unpressBoth) {
            keyLookup.direction = Key::Direction::Up;
        }
        auto oppositeKeyLookup = keyLookup;
        oppositeKeyLookup.direction = keyLookup.direction == Key::Direction::Up
                                        ? Key::Direction::Down
                                        : Key::Direction::Up;
        // find the key with the opposite direction
        if (const auto oppositeButton = config.find(oppositeKeyLookup);
            oppositeButton != config.end()) {
            releaseButton(*oppositeButton, time, ReleaseMode::Immediate);
        }
        if (const auto button = config.find(keyLookup);
            button != config.end()) {
            if (unpressBoth) {
                releaseButton(*button, time, ReleaseMode::Immediate);
            } else {
                pressButton(*button, time);
                if (analog) {
                    tickTypes[static_cast<std::size_t>(*button)] =
                      AnalogScratchTick;
                    for (int i = 0; i < analogTickCount; ++i) {
                        emitTick(*button);
                    }
                } else {
                    tickTypes[static_cast<std::size_t>(*button)] =
                      ClassicScratchTick;
                }
            }
        }
    }
}

void
InputTranslator::emitAnalogScratchTicks(const Gamepad& gamepad,
                                        Uint8 axis,
                                        Key::Direction direction,
                                        int tickCount)
{
    if (direction == Key::Direction::None || tickCount <= 0 ||
        isConfiguring()) {
        return;
    }
    const auto keyLookup =
      Key{ QVariant::fromValue(gamepad), Key::Device::Axis, axis, direction };
    if (const auto button = config.find(keyLookup); button != config.end()) {
        tickTypes[static_cast<std::size_t>(*button)] = AnalogScratchTick;
        for (int i = 0; i < tickCount; ++i) {
            emitTick(*button);
        }
    }
}

void
InputTranslator::checkAnalogAxisStatus()
{
    auto axisLookup1 = std::optional<std::pair<Gamepad, uint8_t>>{};
    auto axisLookup2 = std::optional<std::pair<Gamepad, uint8_t>>{};
    for (const auto& [key, button] : this->config.asKeyValueRange()) {
        if (key.device == Key::Device::Axis &&
            (button == BmsKey::Col1sUp || button == BmsKey::Col1sDown)) {
            axisLookup1 = std::pair{ key.gamepad.value<Gamepad>(), key.code };
        }
        if (key.device == Key::Device::Axis &&
            (button == BmsKey::Col2sUp || button == BmsKey::Col2sDown)) {
            axisLookup2 = std::pair{ key.gamepad.value<Gamepad>(), key.code };
        }
    }
    if (scratchAxis1 != axisLookup1) {
        scratchAxis1 = axisLookup1;
        emit analogAxisConfig1Changed();
    }
    if (scratchAxis2 != axisLookup2) {
        scratchAxis2 = axisLookup2;
        emit analogAxisConfig2Changed();
    }
}
void
InputTranslator::autoReleaseScratch(
  const std::pair<Gamepad, uint8_t>& scratchKey,
  int64_t time)
{
    scratches[scratchKey].direction = Key::Direction::None;
    const auto keyLookup = Key{ QVariant::fromValue(scratchKey.first),
                                Key::Device::Axis,
                                scratchKey.second,
                                Key::Direction::Up };
    auto oppositeKeyLookup = keyLookup;
    oppositeKeyLookup.direction = Key::Direction::Down;
    if (const auto oppositeButton = config.find(oppositeKeyLookup);
        oppositeButton != config.end()) {
        releaseButton(*oppositeButton, time, ReleaseMode::Immediate);
    }
    if (const auto button = config.find(keyLookup); button != config.end()) {
        releaseButton(*button, time, ReleaseMode::Immediate);
    }
}
void
InputTranslator::emitTick(const BmsKey button)
{
    auto tickNumber = tickNumbers[static_cast<std::size_t>(button)]++;
    auto type = tickTypes[static_cast<std::size_t>(button)];
    switch (button) {
        case BmsKey::Col11:
            emit col11Ticked(tickNumber, type);
            break;
        case BmsKey::Col12:
            emit col12Ticked(tickNumber, type);
            break;
        case BmsKey::Col13:
            emit col13Ticked(tickNumber, type);
            break;
        case BmsKey::Col14:
            emit col14Ticked(tickNumber, type);
            break;
        case BmsKey::Col15:
            emit col15Ticked(tickNumber, type);
            break;
        case BmsKey::Col16:
            emit col16Ticked(tickNumber, type);
            break;
        case BmsKey::Col17:
            emit col17Ticked(tickNumber, type);
            break;
        case BmsKey::Col1sUp:
            emit col1sUpTicked(tickNumber, type);
            break;
        case BmsKey::Col1sDown:
            emit col1sDownTicked(tickNumber, type);
            break;
        case BmsKey::Col21:
            emit col21Ticked(tickNumber, type);
            break;
        case BmsKey::Col22:
            emit col22Ticked(tickNumber, type);
            break;
        case BmsKey::Col23:
            emit col23Ticked(tickNumber, type);
            break;
        case BmsKey::Col24:
            emit col24Ticked(tickNumber, type);
            break;
        case BmsKey::Col25:
            emit col25Ticked(tickNumber, type);
            break;
        case BmsKey::Col26:
            emit col26Ticked(tickNumber, type);
            break;
        case BmsKey::Col27:
            emit col27Ticked(tickNumber, type);
            break;
        case BmsKey::Col2sUp:
            emit col2sUpTicked(tickNumber, type);
            break;
        case BmsKey::Col2sDown:
            emit col2sDownTicked(tickNumber, type);
            break;
        case BmsKey::Start1:
            emit start1Ticked(tickNumber, type);
            break;
        case BmsKey::Select1:
            emit select1Ticked(tickNumber, type);
            break;
        case BmsKey::Start2:
            emit start2Ticked(tickNumber, type);
            break;
        case BmsKey::Select2:
            emit select2Ticked(tickNumber, type);
            break;
    }
}

auto
InputTranslator::computeAnalogScratchTicks(double oldValue, double newValue)
  -> int
{
    auto analogDiff = newValue - oldValue;
    if (analogDiff > 1.0) {
        analogDiff -= 2.0 + beatorajaAnalogScratchTickSize / 2.0;
    } else if (analogDiff < -1.0) {
        analogDiff += 2.0 + beatorajaAnalogScratchTickSize / 2.0;
    }
    analogDiff /= beatorajaAnalogScratchTickSize;
    return static_cast<int>(analogDiff > 0.0 ? std::ceil(analogDiff)
                                             : std::floor(analogDiff));
}

void
InputTranslator::handleAxis(const Gamepad& gamepad,
                            Uint8 axis,
                            double value,
                            int64_t time)
{
    const auto scratchKey = std::pair{ gamepad, axis };
    auto& scratch = scratches[scratchKey];
    if (std::isnan(scratch.value)) {
        scratch.value = value;
    }
    const auto previousValue = scratch.value;

    auto& analogConfig = axisConfig[scratchKey];
    if (analogConfig == nullptr) {
        analogConfig = new AnalogAxisConfig(this);
        connectAnalogAxisConfig(*analogConfig);
    }
    if (analogConfig->getScratchAlgorithm() ==
        AnalogAxisConfig::ScratchAlgorithmClassic) {
        if (value > 0.9) {
            scratch.direction = Key::Direction::Up;
        } else if (value < -0.9) {
            scratch.direction = Key::Direction::Down;
        } else {
            scratch.direction = Key::Direction::None;
        }
        handleAxisChange(gamepad, axis, time, false);
        return;
    }

    if (value == previousValue) {
        return;
    }

    const auto analogTicks = computeAnalogScratchTicks(previousValue, value);
    const auto curDelta = scratchAxisDelta(previousValue, value);
    scratch.value = value;
    scratch.delta += curDelta;

    auto setScratchDirection = [&](Key::Direction dir, double remainingDelta) {
        scratch.delta = remainingDelta;
        scratch.direction = dir;

        scratch.timer->setSingleShot(true);
        scratch.timer->setInterval(
          static_cast<int>(analogConfig->getTimeout()));
        QObject::disconnect(scratch.timerConnection);
        scratch.timerConnection = connect(
          scratch.timer.get(),
          &QTimer::timeout,
          this,
          [this, scratchKey, time, timeout = analogConfig->getTimeout()] {
              autoReleaseScratch(scratchKey, time + timeout);
          });
        scratch.timer->start();
    };

    const auto requiredThreshold = scratch.direction == Key::Direction::None
                                     ? analogConfig->getTriggerThreshold()
                                     : analogConfig->getReleaseThreshold();
    if (requiredThreshold > 0.0) {
        if (curDelta > 0 && scratch.delta >= requiredThreshold) {
            setScratchDirection(Key::Direction::Up,
                                std::fmod(scratch.delta, requiredThreshold));
            handleAxisChange(gamepad, axis, time, false);
        } else if (curDelta < 0 && -scratch.delta >= requiredThreshold) {
            setScratchDirection(Key::Direction::Down,
                                -std::fmod(-scratch.delta, requiredThreshold));
            handleAxisChange(gamepad, axis, time, false);
        }
    }

    if (analogTicks != 0) {
        emitAnalogScratchTicks(gamepad,
                               axis,
                               analogTicks > 0 ? Key::Direction::Up
                                               : Key::Direction::Down,
                               std::abs(analogTicks));
    }
}
void
InputTranslator::handlePress(Gamepad gamepad, Uint8 button, int64_t time)
{
    if (isConfiguring()) {
        auto keyLookup = Key{ QVariant::fromValue(std::move(gamepad)),
                              Key::Device::Button,
                              button };
        bindKeyToButton(keyLookup, *configuredButton, time);
        emit keyConfigModified();
        setConfiguredButton({});
    } else {
        auto key = config.find(Key{ QVariant::fromValue(std::move(gamepad)),
                                    Key::Device::Button,
                                    button });
        if (key != config.end()) {
            tickTypes[static_cast<std::size_t>(*key)] = ButtonTick;
            pressButton(*key, time);
        }
    }
}
void
InputTranslator::handleRelease(Gamepad gamepad, Uint8 button, int64_t time)
{
    auto key = config.find(Key{
      QVariant::fromValue(std::move(gamepad)), Key::Device::Button, button });
    if (key != config.end()) {
        releaseButton(*key, time);
    }
}

void
InputTranslator::handleMidiNote(MidiDevice device,
                                int channel,
                                int note,
                                int velocity,
                                int64_t time)
{
    const auto keyLookup =
      midiKey(std::move(device), Key::Device::MidiNote, channel, note);
    if (velocity > 0) {
        if (isConfiguring()) {
            bindKeyToButton(keyLookup, *configuredButton, time);
            emit keyConfigModified();
            setConfiguredButton({});
        } else if (const auto found = config.find(keyLookup);
                   found != config.end()) {
            tickTypes[static_cast<std::size_t>(*found)] = ButtonTick;
            pressButton(*found, time);
        }
    } else if (const auto found = config.find(keyLookup);
               found != config.end()) {
        releaseButton(*found, time);
    }
}

void
InputTranslator::handleMidiControl(MidiDevice device,
                                   int channel,
                                   int control,
                                   int value,
                                   int64_t time)
{
    const auto keyLookup =
      midiKey(std::move(device), Key::Device::MidiControl, channel, control);
    if (value >= 64) {
        if (isConfiguring()) {
            bindKeyToButton(keyLookup, *configuredButton, time);
            emit keyConfigModified();
            setConfiguredButton({});
        } else if (const auto found = config.find(keyLookup);
                   found != config.end()) {
            tickTypes[static_cast<std::size_t>(*found)] = ButtonTick;
            pressButton(*found, time);
        }
    } else if (const auto found = config.find(keyLookup);
               found != config.end()) {
        releaseButton(*found, time);
    }
}

void
InputTranslator::handleMidiPitchBend(MidiDevice device,
                                     int channel,
                                     int value,
                                     int64_t time)
{
    auto direction = Key::Direction::None;
    if (value > 8192) {
        direction = Key::Direction::Up;
    } else if (value < 8192) {
        direction = Key::Direction::Down;
    }
    auto keyLookup = midiKey(
      std::move(device), Key::Device::MidiPitchBend, channel, 0, direction);
    auto oppositeKeyLookup = keyLookup;
    if (direction == Key::Direction::Up) {
        oppositeKeyLookup.direction = Key::Direction::Down;
    } else {
        oppositeKeyLookup.direction = Key::Direction::Up;
    }
    if (const auto found = config.find(oppositeKeyLookup);
        found != config.end()) {
        releaseButton(*found, time, ReleaseMode::Immediate);
    }

    if (direction == Key::Direction::None) {
        keyLookup.direction = Key::Direction::Up;
        if (const auto found = config.find(keyLookup); found != config.end()) {
            releaseButton(*found, time, ReleaseMode::Immediate);
        }
        keyLookup.direction = Key::Direction::Down;
        if (const auto found = config.find(keyLookup); found != config.end()) {
            releaseButton(*found, time, ReleaseMode::Immediate);
        }
        return;
    }

    if (isConfiguring()) {
        bindKeyToButton(keyLookup, *configuredButton, time);
        emit keyConfigModified();
        setConfiguredButton({});
    } else if (const auto found = config.find(keyLookup);
               found != config.end()) {
        tickTypes[static_cast<std::size_t>(*found)] = ButtonTick;
        pressButton(*found, time);
    }
}

void
InputTranslator::handleMidiDeviceRemoved(const MidiDevice& device, int64_t time)
{
    for (const auto& [key, button] : config.asKeyValueRange()) {
        if (!key.gamepad.canConvert<MidiDevice>() ||
            key.gamepad.value<MidiDevice>() != device) {
            continue;
        }
        releaseButton(button, time, ReleaseMode::Immediate);
    }
}

void
InputTranslator::loadKeyConfig()
{
    auto getLastVersion =
      db->createStatement("SELECT value FROM properties WHERE key = 'version'");
    const auto lastVersion =
      getLastVersion.executeAndGet<int64_t>().value_or(0);
    auto statement = db->createStatement(
      "SELECT value FROM properties WHERE key = 'key_config'");
    if (const auto keyConfig = statement.executeAndGet<std::string>()) {
        const auto array = QByteArray::fromStdString(keyConfig.value());
        config = support::decompress<QHash<Key, BmsKey>>(array);
        if (removeDuplicateButtonMappings(config)) {
            saveKeyConfig();
        }
        // No migration needed
        if (lastVersion != 0) {
            return;
        }
    }
    config.clear();
#ifdef _WIN32
#define SC_A 30
#define SC_S 31
#define SC_D 32
#define SC_SPACE 57
#define SC_J 36
#define SC_K 37
#define SC_L 38
#define SC_SHIFT 42
#define SC_CTRL 29
#define SC_O 24
#define SC_P 25
#elif __linux__
#define SC_A 38
#define SC_S 39
#define SC_D 40
#define SC_SPACE 65
#define SC_J 44
#define SC_K 45
#define SC_L 46
#define SC_SHIFT 50
#define SC_CTRL 37
#define SC_O 32
#define SC_P 33
#endif
#ifdef SC_A
    config[Key{ support::nullVariant(), Key::Device::Keyboard, SC_A }] =
      BmsKey::Col11;
    config[Key{ support::nullVariant(), Key::Device::Keyboard, SC_S }] =
      BmsKey::Col12;
    config[Key{ support::nullVariant(), Key::Device::Keyboard, SC_D }] =
      BmsKey::Col13;
    config[Key{ support::nullVariant(), Key::Device::Keyboard, SC_SPACE }] =
      BmsKey::Col14;
    config[Key{ support::nullVariant(), Key::Device::Keyboard, SC_J }] =
      BmsKey::Col15;
    config[Key{ support::nullVariant(), Key::Device::Keyboard, SC_K }] =
      BmsKey::Col16;
    config[Key{ support::nullVariant(), Key::Device::Keyboard, SC_L }] =
      BmsKey::Col17;
    config[Key{ support::nullVariant(), Key::Device::Keyboard, SC_SHIFT }] =
      BmsKey::Col1sUp;
    config[Key{ support::nullVariant(), Key::Device::Keyboard, SC_CTRL }] =
      BmsKey::Col1sDown;
    config[Key{ support::nullVariant(), Key::Device::Keyboard, SC_O }] =
      BmsKey::Start1;
    config[Key{ support::nullVariant(), Key::Device::Keyboard, SC_P }] =
      BmsKey::Select1;
#endif
    saveKeyConfig();
}
void
InputTranslator::connectAnalogAxisConfig(const AnalogAxisConfig& configArg)
{
    connect(&configArg,
            &AnalogAxisConfig::triggerThresholdChanged,
            this,
            &InputTranslator::saveAnalogAxisConfig);
    connect(&configArg,
            &AnalogAxisConfig::releaseThresholdChanged,
            this,
            &InputTranslator::saveAnalogAxisConfig);
    connect(&configArg,
            &AnalogAxisConfig::timeoutChanged,
            this,
            &InputTranslator::saveAnalogAxisConfig);
    connect(&configArg,
            &AnalogAxisConfig::scratchAlgorithmChanged,
            this,
            &InputTranslator::saveAnalogAxisConfig);
}
void
InputTranslator::loadAnalogAxisConfig()
{
    auto axisStatement = db->createStatement(
      "SELECT value FROM properties WHERE key = 'analog_axis_config'");
    if (const auto axisConfigData =
          axisStatement.executeAndGet<std::string>()) {
        const auto array = QByteArray::fromStdString(axisConfigData.value());
        auto axisConfigs = support::decompress<QList<GamepadAxisConfig>>(array);
        for (const auto& localConfig : axisConfigs) {
            localConfig.config->setParent(this);
            axisConfig[{ localConfig.gamepad, localConfig.axis }] =
              localConfig.config;
            connectAnalogAxisConfig(*localConfig.config);
        }
    }
    checkAnalogAxisStatus();
}
void
InputTranslator::loadDebounce()
{
    auto axisStatement = db->createStatement(
      "SELECT value FROM properties WHERE key = 'debounce'");
    if (const auto value = axisStatement.executeAndGet<double>()) {
        debounceMs = normalizeDebounceMs(*value);
    }
}
void
InputTranslator::saveDebounce()
{
    auto statement = db->createStatement(
      "INSERT OR REPLACE INTO properties (key, value) VALUES ('debounce', ?)");
    statement.bind(1, debounceMs);
    statement.execute();
}
InputTranslator::InputTranslator(db::SqliteCppDb* dbArg, QObject* parent)
  : QObject(parent)
  , db(dbArg)
{
    connect(this,
            &InputTranslator::keyConfigModified,
            this,
            &InputTranslator::saveKeyConfig);
    loadKeyConfig();
    loadPopnConfig();
    loadAnalogAxisConfig();
    loadDebounce();
    connect(this,
            &InputTranslator::keyConfigModified,
            this,
            &InputTranslator::checkAnalogAxisStatus);
    for (auto&& [index, state] : std::ranges::views::enumerate(buttons)) {
        auto& timer = state.debounceTimer;
        timer.setSingleShot(true);
        timer.setTimerType(Qt::PreciseTimer);
        connect(&timer, &QTimer::timeout, this, [this, index] {
            commitPendingRelease(static_cast<BmsKey>(index));
        });
    }
    for (const auto& [index, timer] :
         std::ranges::views::enumerate(tickTimers)) {
        // default for Windows 10
        timer.setInterval(32);
        timer.setSingleShot(false);
        connect(&timer, &QTimer::timeout, this, [this, index] {
            emitTick(static_cast<BmsKey>(index));
        });
    }
    connect(this,
            &InputTranslator::keyConfigModified,
            this,
            &InputTranslator::keyConfigChanged);
    updateLayout();
}
void
InputTranslator::loadPopnConfig()
{
    auto stored =
      db->createStatement(
          "SELECT value FROM properties WHERE key='popn_key_config'")
        .executeAndGet<std::string>();
    if (stored) {
        inactiveConfig = support::decompress<QHash<Key, BmsKey>>(
          QByteArray::fromStdString(*stored));
        removeDuplicateButtonMappings(inactiveConfig);
    } else {
#ifdef SC_A
        // Physical home row ASDF, Space, JKL; on a US keyboard.
        const std::array codes{ SC_A, SC_S, SC_D,     SC_D + 1, SC_SPACE, SC_J,
                                SC_K, SC_L, SC_L + 1, SC_O,     SC_P };
        const std::array keys{ BmsKey::Col11,  BmsKey::Col12,  BmsKey::Col13,
                               BmsKey::Col14,  BmsKey::Col15,  BmsKey::Col16,
                               BmsKey::Col17,  BmsKey::Col21,  BmsKey::Col22,
                               BmsKey::Start1, BmsKey::Select1 };
        for (size_t i = 0; i < keys.size(); ++i) {
            inactiveConfig.insert(Key{ support::nullVariant(),
                                       Key::Device::Keyboard,
                                       static_cast<quint32>(codes[i]) },
                                  keys[i]);
        }
#endif
    }
    popnMenus =
      db->createStatement("SELECT value FROM properties WHERE key='popn_menus'")
        .executeAndGet<int>()
        .value_or(0) != 0;
}

auto
InputTranslator::mappedButton(BmsKey button) const -> BmsKey
{
    if (!menuMapping) {
        return button;
    }
    // Reuse the existing menu actions and held-direction repeat.
    switch (button) {
        case BmsKey::Col11:
            return BmsKey::Col15; // autoplay
        case BmsKey::Col12:
            return BmsKey::Col14;
        case BmsKey::Col13:
            return BmsKey::Col12; // back
        case BmsKey::Col14:
            return BmsKey::Col1sDown;
        case BmsKey::Col15:
            return BmsKey::Col11; // confirm
        case BmsKey::Col16:
            return BmsKey::Col1sUp;
        case BmsKey::Col17:
            return BmsKey::Col13;
        case BmsKey::Col21:
            return BmsKey::Col16; // replay type
        case BmsKey::Col22:
            return BmsKey::Col17; // replay
        default:
            return button;
    }
}

void
InputTranslator::updateLayout()
{
    int mode = (gameplayKeymode != 0) ? gameplayKeymode : editingKeymode;
    bool navigate = (mode == 0) && popnMenus;
    bool popn = mode == 9 || navigate;
    if (popn != popnActive || navigate != menuMapping) {
        setConfiguredButton({});
        const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now().time_since_epoch())
                           .count();
        for (auto& timer : tickTimers) {
            timer.stop();
        }
        for (auto&& [index, state] : std::ranges::views::enumerate(buttons)) {
            state.physicallyPressed = false;
            state.debounceTimer.stop();
            finishRelease(static_cast<BmsKey>(index), now);
        }
        tickTypes.fill(ButtonTick);
        menuMapping = navigate;
        if (popn != popnActive) {
            popnActive = popn;
            config.swap(inactiveConfig);
            checkAnalogAxisStatus();
            emit keyConfigChanged();
        }
    }
    emit layoutChanged();
}
void
InputTranslator::setGameplayKeymode(int mode)
{
    if (gameplayKeymode == mode) {
        return;
    }
    gameplayKeymode = mode;
    updateLayout();
}
void
InputTranslator::setEditingKeymode(int mode)
{
    if (editingKeymode == mode) {
        return;
    }
    editingKeymode = mode;
    updateLayout();
}
void
InputTranslator::setPopnMenus(bool enabled)
{
    if (popnMenus == enabled) {
        return;
    }
    auto statement = db->createStatement(
      "INSERT OR REPLACE INTO properties (key,value) VALUES ('popn_menus',?)");
    statement.bind(1, static_cast<int>(enabled));
    statement.execute();
    popnMenus = enabled;
    updateLayout();
}

void
InputTranslator::setConfiguredButton(const QVariant& button)
{
    const auto old = configuredButton;
    const auto oldIsConfiguring = isConfiguring();
    configuredButton = button.canConvert<BmsKey>() &&
                           magic_enum::enum_contains(button.value<BmsKey>())
                         ? std::optional{ button.value<BmsKey>() }
                         : std::nullopt;
    if (old != configuredButton) {
        emit configuredButtonChanged();
    }
    if (oldIsConfiguring != isConfiguring()) {
        emit configuringChanged();
    }
}
auto
InputTranslator::getConfiguredButton() const -> QVariant
{
    return configuredButton.has_value() ? QVariant::fromValue(*configuredButton)
                                        : support::nullVariant();
}
auto
InputTranslator::isConfiguring() const -> bool
{
    return configuredButton.has_value();
}
void
InputTranslator::setKeyConfig(const QList<Mapping>& newConfig)
{
    auto localConfig = QHash<Key, BmsKey>{};
    for (const auto& mapping : newConfig) {
        localConfig[mapping.key] = mapping.button;
    }
    setKeyConfig(localConfig);
}
auto
InputTranslator::getKeyConfig() -> QList<Mapping>
{
    auto result = QList<Mapping>();
    for (const auto& [key, button] : config.asKeyValueRange()) {
        result.append({ key, button });
    }
    return result;
}
void
InputTranslator::setKeyConfig(const QHash<Key, BmsKey>& configArg)
{
    auto normalizedConfig = configArg;
    removeDuplicateButtonMappings(normalizedConfig);
    if (this->config == normalizedConfig) {
        return;
    }
    this->config = normalizedConfig;
    emit keyConfigModified();
}
auto
InputTranslator::getKeyConfigHash() -> QHash<Key, BmsKey>
{
    return config;
}
void
InputTranslator::resetButton(BmsKey key)
{
    if (removeButtonMappings(config, key)) {
        emit keyConfigModified();
    }
}
auto
InputTranslator::col11() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col11)].logicallyPressed;
}
auto
InputTranslator::col12() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col12)].logicallyPressed;
}

auto
InputTranslator::col13() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col13)].logicallyPressed;
}

auto
InputTranslator::col14() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col14)].logicallyPressed;
}

auto
InputTranslator::col15() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col15)].logicallyPressed;
}

auto
InputTranslator::col16() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col16)].logicallyPressed;
}

auto
InputTranslator::col17() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col17)].logicallyPressed;
}

auto
InputTranslator::col1sUp() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col1sUp)].logicallyPressed;
}
auto
InputTranslator::col1sDown() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col1sDown)].logicallyPressed;
}

auto
InputTranslator::col21() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col21)].logicallyPressed;
}

auto
InputTranslator::col22() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col22)].logicallyPressed;
}

auto
InputTranslator::col23() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col23)].logicallyPressed;
}

auto
InputTranslator::col24() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col24)].logicallyPressed;
}

auto
InputTranslator::col25() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col25)].logicallyPressed;
}

auto
InputTranslator::col26() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col26)].logicallyPressed;
}

auto
InputTranslator::col27() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col27)].logicallyPressed;
}

auto
InputTranslator::col2sUp() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col2sUp)].logicallyPressed;
}

auto
InputTranslator::col2sDown() const -> bool
{
    return buttons[buttonIndex(BmsKey::Col2sDown)].logicallyPressed;
}
auto
InputTranslator::start1() const -> bool
{
    return buttons[buttonIndex(BmsKey::Start1)].logicallyPressed;
}

auto
InputTranslator::start2() const -> bool
{
    return buttons[buttonIndex(BmsKey::Start2)].logicallyPressed;
}

auto
InputTranslator::select1() const -> bool
{
    return buttons[buttonIndex(BmsKey::Select1)].logicallyPressed;
}

auto
InputTranslator::select2() const -> bool
{
    return buttons[buttonIndex(BmsKey::Select2)].logicallyPressed;
}

auto
InputTranslator::getAnalogAxisConfig1() -> AnalogAxisConfig*
{
    if (!scratchAxis1.has_value()) {
        return nullptr;
    }
    auto& conf = axisConfig[*scratchAxis1];
    if (conf == nullptr) {
        conf = new AnalogAxisConfig(this);
        connectAnalogAxisConfig(*conf);
    }
    return conf;
}

auto
InputTranslator::getAnalogAxisConfig2() -> AnalogAxisConfig*
{
    if (!scratchAxis2.has_value()) {
        return nullptr;
    }
    auto& conf = axisConfig[*scratchAxis2];
    if (conf == nullptr) {
        conf = new AnalogAxisConfig(this);
        connectAnalogAxisConfig(*conf);
    }
    return conf;
}

void
InputTranslator::handleKeyEvent(quint32 nativeScanCode,
                                bool isPress,
                                int64_t time)
{
    const auto keyLookup = Key{ support::nullVariant(),
                                Key::Device::Keyboard,
                                nativeScanCode,
                                Key::Direction::None };
    if (isPress) {
        if (isConfiguring()) {
            bindKeyToButton(keyLookup, *configuredButton, time);
            emit keyConfigModified();
            setConfiguredButton({});
        } else {
            if (const auto found = config.find(keyLookup);
                found != config.end()) {
                tickTypes[static_cast<std::size_t>(*found)] = ButtonTick;
                pressButton(*found, time);
            }
        }
    } else {
        if (const auto found = config.find(keyLookup); found != config.end()) {
            releaseButton(*found, time);
        }
    }
}

void
InputTranslator::handleInputEvent(std::chrono::milliseconds timePoint,
                                  QEvent* event)
{
    // Used only on non-Windows platforms; on Windows the WH_KEYBOARD_LL hook
    // in CustomNotifyApp calls handleKeyEvent directly before the IME runs.
    if (event->type() == QEvent::KeyPress) {
        const auto* const key = static_cast<QKeyEvent*>(event);
        if (key->isAutoRepeat()) {
            return;
        }
        handleKeyEvent(key->nativeScanCode(), true, timePoint.count());
    } else if (event->type() == QEvent::KeyRelease) {
        const auto* const key = static_cast<QKeyEvent*>(event);
        if (key->isAutoRepeat()) {
            return;
        }
        handleKeyEvent(key->nativeScanCode(), false, timePoint.count());
    }
}
QString
InputTranslator::scancodeToString(const int scanCode)
{
    // based on current keyboard layout
#ifdef _WIN32
    // Get the keyboard layout for the current thread
    HKL keyboardLayout = GetKeyboardLayout(0);

    // Convert scancode to virtual key
    UINT virtualKey = MapVirtualKeyEx(
      static_cast<UINT>(scanCode), MAPVK_VSC_TO_VK, keyboardLayout);

    // Get the full key name including modifiers
    wchar_t keyName[256] = { 0 };

    // Create a scancode with extended bit if needed
    LONG lScanCode = scanCode << 16;

    // Set extended bit for special keys
    if (virtualKey == VK_UP || virtualKey == VK_DOWN || virtualKey == VK_LEFT ||
        virtualKey == VK_RIGHT || virtualKey == VK_HOME ||
        virtualKey == VK_END || virtualKey == VK_PRIOR ||
        virtualKey == VK_NEXT || virtualKey == VK_INSERT ||
        virtualKey == VK_DELETE) {
        lScanCode |= 0x01000000;
    }

    int result = GetKeyNameText(lScanCode, keyName, 256);

    if (result > 0) {
        return QString::fromWCharArray(keyName);
    }
#elif defined(__linux__)
    static xkb_context* ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    static xkb_keymap* keymap =
      xkb_keymap_new_from_names(ctx, nullptr, XKB_KEYMAP_COMPILE_NO_FLAGS);
    static xkb_state* state = xkb_state_new(keymap);

    xkb_keysym_t sym =
      xkb_state_key_get_one_sym(state, static_cast<xkb_keycode_t>(scanCode));

    char buf[64];
    xkb_keysym_get_name(sym, buf, sizeof(buf));
    if (buf[0] != '\0') {
        return QString::fromUtf8(buf);
    }
#endif
    return QString("Scancode %1").arg(scanCode);
}

auto
InputTranslator::getDebounceMs() const -> double
{
    return debounceMs;
}
void
InputTranslator::setDebounceMs(double value)
{
    value = normalizeDebounceMs(value);
    if (debounceMs == value) {
        return;
    }
    debounceMs = value;
    saveDebounce();
    for (const auto& [index, state] : std::ranges::views::enumerate(buttons)) {
        if (!state.pendingRelease.has_value()) {
            continue;
        }
        auto& timer = state.debounceTimer;
        timer.stop();
        if (debounceMs == 0.0) {
            commitPendingRelease(static_cast<BmsKey>(index));
        } else {
            state.pendingRelease->inputDeadline.reset();
            timer.start(debounceInterval());
        }
    }
    emit debounceMsChanged();
}
void
InputTranslator::resetDebounceMs()
{
    setDebounceMs(5.0);
}

auto
operator>>(QDataStream& stream, Key& key) -> QDataStream&
{
    return stream >> key.gamepad >> key.device >> key.code >> key.direction;
}
auto
operator<<(QDataStream& stream, const Key& key) -> QDataStream&
{
    return stream << key.gamepad << key.device << key.code << key.direction;
}
auto
operator<<(QDataStream& stream, const Mapping& mapping) -> QDataStream&
{
    return stream << mapping.key << mapping.button;
}
auto
operator>>(QDataStream& stream, Mapping& mapping) -> QDataStream&
{
    return stream >> mapping.key >> mapping.button;
}
} // namespace input
