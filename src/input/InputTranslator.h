//
// Created by bobini on 09.12.23.
//

#ifndef GAMEPADINPUTTRANSLATOR_H
#define GAMEPADINPUTTRANSLATOR_H
#include "BmsKeys.h"
#include "GamepadManager.h"
#include "MidiManager.h"
#include "support/NullVariant.h"

#include <QKeyEvent>
#include <QObject>
#include <QVariant>
#include <QTimer>
#include <magic_enum/magic_enum.hpp>
#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>

namespace db {
class SqliteCppDb;
}
namespace input {
class Key
{
    Q_GADGET
    /**
     * @brief The gamepad this key belongs to. Null if the key is from the
     * keyboard.
     * @see input::Gamepad
     */
    Q_PROPERTY(QVariant gamepad MEMBER gamepad)
    Q_PROPERTY(QVariant midi READ getMidi)
    Q_PROPERTY(Device device MEMBER device)
    Q_PROPERTY(quint32 code MEMBER code)
    Q_PROPERTY(Direction direction MEMBER direction)

  public:
    enum class Device
    {
        Keyboard,
        Button,
        Axis,
        MidiNote,
        MidiControl,
        MidiPitchBend
    };
    Q_ENUM(Device)
    enum class Direction
    {
        None,
        Up,
        Down
    };
    Q_ENUM(Direction)

    QVariant gamepad = support::nullVariant();
    Device device{};
    quint32 code{};
    Direction direction{};

    auto getMidi() const -> QVariant;

    friend auto operator>>(QDataStream& stream, Key& key) -> QDataStream&;
    friend auto operator<<(QDataStream& stream, const Key& key) -> QDataStream&;

    auto operator<=>(const Key& key) const -> std::weak_ordering;
    auto operator==(const Key& key) const -> bool;
    auto operator!=(const Key& key) const -> bool;
};
} // namespace input

template<>
struct std::hash<input::Key>
{
    std::size_t operator()(const input::Key& s) const noexcept
    {
        auto gp = s.gamepad.canConvert<input::Gamepad>()
                    ? std::optional{ s.gamepad.value<input::Gamepad>() }
                    : std::nullopt;
        auto midi = s.gamepad.canConvert<input::MidiDevice>()
                      ? std::optional{ s.gamepad.value<input::MidiDevice>() }
                      : std::nullopt;
        return std::hash<std::optional<input::Gamepad>>{}(gp) ^
               std::hash<std::optional<input::MidiDevice>>{}(midi) ^
               std::hash<int>{}(static_cast<int>(s.code)) ^
               std::hash<int>{}(static_cast<int>(s.device)) ^
               std::hash<int>{}(static_cast<int>(s.direction));
    }
};
namespace input {
class Mapping
{
    Q_GADGET
    Q_PROPERTY(Key key MEMBER key)
    Q_PROPERTY(BmsKey button MEMBER button)

  public:
    Key key;
    BmsKey button{};

    auto operator<=>(const Mapping&) const = default;

    friend auto operator<<(QDataStream& stream, const Mapping& mapping)
      -> QDataStream&;
    friend auto operator>>(QDataStream& stream, Mapping& mapping)
      -> QDataStream&;
};

class AnalogAxisConfig : public QObject
{
    Q_OBJECT
    /**
     * @brief The threshold above which scratch movement is triggered.
     * @details This is a value between 0 and 1.
     * Default is 0.008.
     */
    Q_PROPERTY(double triggerThreshold READ getTriggerThreshold WRITE
                 setTriggerThreshold NOTIFY triggerThresholdChanged)
    /**
     * @brief The threshold that is needed to sustain scratch movement.
     * @details This is a value between 0 and 1.
     * Default is 0.004.
     */
    Q_PROPERTY(double releaseThreshold READ getReleaseThreshold WRITE
                 setReleaseThreshold NOTIFY releaseThresholdChanged)
    /**
     * @brief The time in milliseconds after which scratch movement is
     * automatically released, unless releaseThreshold is exceeded.
     * @details Default is 100.
     */
    Q_PROPERTY(
      uint timeout READ getTimeout WRITE setTimeout NOTIFY timeoutChanged)
    /**
     * @brief The algorithm used to interpret axis movement as scratch movement.
     */
    Q_PROPERTY(ScratchAlgorithm scratchAlgorithm READ getScratchAlgorithm WRITE
                 setScratchAlgorithm NOTIFY scratchAlgorithmChanged)
  public:
    /**
     * @brief The algorithm used to interpret axis movement as scratch movement.
     */
    enum ScratchAlgorithm
    {
        /** @brief Beatoraja style. */
        ScratchAlgorithmAnalog,
        /** @brief LR2 style. */
        ScratchAlgorithmClassic
    };
    Q_ENUM(ScratchAlgorithm)
  private:
    double triggerThreshold = 0.008;
    double releaseThreshold = 0.004;
    uint timeout = 100;
    ScratchAlgorithm algorithm = ScratchAlgorithmAnalog;

  public:
    auto getTriggerThreshold() const -> double;
    void setTriggerThreshold(double value);
    auto getReleaseThreshold() const -> double;
    void setReleaseThreshold(double value);
    auto getTimeout() const -> uint;
    void setTimeout(uint value);
    auto getScratchAlgorithm() const -> ScratchAlgorithm;
    void setScratchAlgorithm(ScratchAlgorithm value);
    explicit AnalogAxisConfig(QObject* parent = nullptr);
  signals:
    void triggerThresholdChanged();
    void releaseThresholdChanged();
    void timeoutChanged();
    void scratchAlgorithmChanged();
};

class InputTranslator final : public QObject
{
    Q_OBJECT
    /**
     * True if the next input will be bound to a button.
     */
    Q_PROPERTY(bool configuring READ isConfiguring NOTIFY configuringChanged)
    /**
     * The next input will be bound to this button.
     */
    Q_PROPERTY(QVariant configuredButton READ getConfiguredButton WRITE
                 setConfiguredButton NOTIFY configuredButtonChanged)
    Q_PROPERTY(QList<Mapping> keyConfig READ getKeyConfig WRITE setKeyConfig
                 NOTIFY keyConfigChanged)
    Q_PROPERTY(int gameplayKeymode READ getGameplayKeymode WRITE
                 setGameplayKeymode NOTIFY layoutChanged)
    Q_PROPERTY(int editingKeymode READ getEditingKeymode WRITE setEditingKeymode
                 NOTIFY layoutChanged)
    Q_PROPERTY(
      bool popnMenus READ getPopnMenus WRITE setPopnMenus NOTIFY layoutChanged)
    Q_PROPERTY(bool col11 READ col11 NOTIFY col11Changed)
    Q_PROPERTY(bool col12 READ col12 NOTIFY col12Changed)
    Q_PROPERTY(bool col13 READ col13 NOTIFY col13Changed)
    Q_PROPERTY(bool col14 READ col14 NOTIFY col14Changed)
    Q_PROPERTY(bool col15 READ col15 NOTIFY col15Changed)
    Q_PROPERTY(bool col16 READ col16 NOTIFY col16Changed)
    Q_PROPERTY(bool col17 READ col17 NOTIFY col17Changed)
    Q_PROPERTY(bool col1sUp READ col1sUp NOTIFY col1sUpChanged)
    Q_PROPERTY(bool col1sDown READ col1sDown NOTIFY col1sDownChanged)
    Q_PROPERTY(bool col21 READ col21 NOTIFY col21Changed)
    Q_PROPERTY(bool col22 READ col22 NOTIFY col22Changed)
    Q_PROPERTY(bool col23 READ col23 NOTIFY col23Changed)
    Q_PROPERTY(bool col24 READ col24 NOTIFY col24Changed)
    Q_PROPERTY(bool col25 READ col25 NOTIFY col25Changed)
    Q_PROPERTY(bool col26 READ col26 NOTIFY col26Changed)
    Q_PROPERTY(bool col27 READ col27 NOTIFY col27Changed)
    Q_PROPERTY(bool col2sUp READ col2sUp NOTIFY col2sUpChanged)
    Q_PROPERTY(bool col2sDown READ col2sDown NOTIFY col2sDownChanged)
    Q_PROPERTY(bool start1 READ start1 NOTIFY start1Changed)
    Q_PROPERTY(bool select1 READ select1 NOTIFY select1Changed)
    Q_PROPERTY(bool start2 READ start2 NOTIFY start2Changed)
    Q_PROPERTY(bool select2 READ select2 NOTIFY select2Changed)
    Q_PROPERTY(input::AnalogAxisConfig* analogAxisConfig1 READ
                 getAnalogAxisConfig1 NOTIFY analogAxisConfig1Changed)
    Q_PROPERTY(input::AnalogAxisConfig* analogAxisConfig2 READ
                 getAnalogAxisConfig2 NOTIFY analogAxisConfig2Changed)
    Q_PROPERTY(double debounceMs READ getDebounceMs WRITE setDebounceMs NOTIFY
                 debounceMsChanged RESET resetDebounceMs)

  public:
    struct Scratch
    {
        std::unique_ptr<QTimer> timer = std::make_unique<QTimer>();
        QMetaObject::Connection timerConnection;
        double delta = 0;
        Key::Direction direction = Key::Direction::None;
        double value = std::numeric_limits<double>::quiet_NaN();
    };
    enum TickType
    {
        ButtonTick,
        AnalogScratchTick,
        ClassicScratchTick
    };
    Q_ENUM(TickType)

  private:
    enum class ReleaseMode
    {
        Debounced,
        Immediate
    };

    struct PendingRelease
    {
        int64_t timestamp;
        std::optional<int64_t> inputDeadline;
    };

    struct ButtonState
    {
        bool physicallyPressed{};
        bool logicallyPressed{};
        std::optional<PendingRelease> pendingRelease;
        QTimer debounceTimer;
    };

    struct PairHash
    {
        template<typename T, typename U>
        auto operator()(const std::pair<T, U>& x) const -> std::size_t
        {
            return std::hash<T>()(x.first) ^ std::hash<U>()(x.second);
        }
    };
    std::unordered_map<std::pair<Gamepad, uint8_t>, Scratch, PairHash>
      scratches;
    std::optional<BmsKey> configuredButton;
    std::unordered_map<std::pair<Gamepad, uint8_t>, AnalogAxisConfig*, PairHash>
      axisConfig;
    QHash<Key, BmsKey> config;
    QHash<Key, BmsKey> inactiveConfig;
    int gameplayKeymode = 0;
    int editingKeymode = 0;
    bool popnMenus = false;
    bool popnActive = false;
    bool menuMapping = false;
    void updateLayout();
    void loadPopnConfig();
    auto mappedButton(BmsKey button) const -> BmsKey;
    db::SqliteCppDb* db;
    std::array<ButtonState, magic_enum::enum_count<BmsKey>()> buttons;
    std::array<QTimer, magic_enum::enum_count<BmsKey>()> tickTimers;
    std::array<int, magic_enum::enum_count<BmsKey>()> tickNumbers{ {} };
    std::array<TickType, magic_enum::enum_count<BmsKey>()> tickTypes{ {} };
    std::optional<std::pair<Gamepad, uint8_t>> scratchAxis1;
    std::optional<std::pair<Gamepad, uint8_t>> scratchAxis2;
    double debounceMs = 5.0;

    void pressButton(BmsKey button, int64_t time);
    void releaseButton(BmsKey button,
                       int64_t time,
                       ReleaseMode mode = ReleaseMode::Debounced);
    void commitPendingRelease(BmsKey button);
    void finishRelease(BmsKey button, int64_t time);
    auto debounceInterval() const -> std::chrono::milliseconds;
    void unpressAndUnbind(const Key& key, int64_t time);
    void bindKeyToButton(const Key& key, BmsKey button, int64_t time);
    void saveKeyConfig() const;
    void saveAnalogAxisConfig() const;
    void handleAxisChange(const Gamepad& gamepad,
                          Uint8 axis,
                          int64_t time,
                          bool analog,
                          int analogTickCount = 1);
    void emitAnalogScratchTicks(const Gamepad& gamepad,
                                Uint8 axis,
                                Key::Direction direction,
                                int tickCount);
    void checkAnalogAxisStatus();
    void autoReleaseScratch(const std::pair<Gamepad, uint8_t>& scratchKey,
                            int64_t time);
    void emitTick(BmsKey button);

  public:
    void handleAxis(const Gamepad& gamepad,
                    Uint8 axis,
                    double value,
                    int64_t time);
    void handlePress(Gamepad gamepad, Uint8 button, int64_t time);
    void handleRelease(Gamepad gamepad, Uint8 button, int64_t time);
    void handleMidiNote(MidiDevice device,
                        int channel,
                        int note,
                        int velocity,
                        int64_t time);
    void handleMidiControl(MidiDevice device,
                           int channel,
                           int control,
                           int value,
                           int64_t time);
    void handleMidiPitchBend(MidiDevice device,
                             int channel,
                             int value,
                             int64_t time);
    void handleMidiDeviceRemoved(const MidiDevice& device, int64_t time);
    // Handles a single physical keyboard key event identified by its native
    // scan code.  Called by the platform-specific input path (LL hook on
    // Windows, CustomNotifyApp::notify on other platforms).
    void handleKeyEvent(quint32 nativeScanCode, bool isPress, int64_t time);

    void loadKeyConfig();
    void connectAnalogAxisConfig(const AnalogAxisConfig& configArg);
    void loadAnalogAxisConfig();
    void loadDebounce();
    void saveDebounce();
    explicit InputTranslator(db::SqliteCppDb* dbArg, QObject* parent = nullptr);
    void setConfiguredButton(const QVariant& button);
    auto getConfiguredButton() const -> QVariant;
    auto isConfiguring() const -> bool;
    int getGameplayKeymode() const { return gameplayKeymode; }
    int getEditingKeymode() const { return editingKeymode; }
    bool getPopnMenus() const { return popnMenus; }
    void setGameplayKeymode(int mode);
    void setEditingKeymode(int mode);
    void setPopnMenus(bool enabled);
    void setKeyConfig(const QList<Mapping>& newConfig);
    auto getKeyConfig() -> QList<Mapping>;
    void setKeyConfig(const QHash<Key, BmsKey>& configArg);
    auto getKeyConfigHash() -> QHash<Key, BmsKey>;
    Q_INVOKABLE void resetButton(BmsKey key);
    auto col11() const -> bool;
    auto col12() const -> bool;
    auto col13() const -> bool;
    auto col14() const -> bool;
    auto col15() const -> bool;
    auto col16() const -> bool;
    auto col17() const -> bool;
    auto col1sUp() const -> bool;
    auto col1sDown() const -> bool;
    auto col21() const -> bool;
    auto col22() const -> bool;
    auto col23() const -> bool;
    auto col24() const -> bool;
    auto col25() const -> bool;
    auto col26() const -> bool;
    auto col27() const -> bool;
    auto col2sUp() const -> bool;
    auto col2sDown() const -> bool;
    auto start1() const -> bool;
    auto select1() const -> bool;
    auto start2() const -> bool;
    auto select2() const -> bool;
    auto getAnalogAxisConfig1() -> AnalogAxisConfig*;
    auto getAnalogAxisConfig2() -> AnalogAxisConfig*;
    void handleInputEvent(std::chrono::milliseconds timePoint, QEvent* event);
    Q_INVOKABLE static QString scancodeToString(int scanCode);
    static auto computeAnalogScratchTicks(double oldValue, double newValue)
      -> int;
    auto getDebounceMs() const -> double;
    void setDebounceMs(double value);
    void resetDebounceMs();

  signals:
    void buttonPressed(BmsKey button, int64_t time);
    void buttonReleased(BmsKey button, int64_t time);
    void keyConfigChanged();
    void layoutChanged();
    void keyConfigModified();
    void configuringChanged();
    void configuredButtonChanged();
    void col11Changed();
    void col12Changed();
    void col13Changed();
    void col14Changed();
    void col15Changed();
    void col16Changed();
    void col17Changed();
    void col1sUpChanged();
    void col1sDownChanged();
    void col21Changed();
    void col22Changed();
    void col23Changed();
    void col24Changed();
    void col25Changed();
    void col26Changed();
    void col27Changed();
    void col2sUpChanged();
    void col2sDownChanged();
    void start1Changed();
    void select1Changed();
    void start2Changed();
    void select2Changed();
    void analogAxisConfig1Changed();
    void analogAxisConfig2Changed();
    void debounceMsChanged();

    void col11Ticked(int tickNumber, TickType type);
    void col12Ticked(int tickNumber, TickType type);
    void col13Ticked(int tickNumber, TickType type);
    void col14Ticked(int tickNumber, TickType type);
    void col15Ticked(int tickNumber, TickType type);
    void col16Ticked(int tickNumber, TickType type);
    void col17Ticked(int tickNumber, TickType type);
    void col1sUpTicked(int tickNumber, TickType type);
    void col1sDownTicked(int tickNumber, TickType type);
    void col21Ticked(int tickNumber, TickType type);
    void col22Ticked(int tickNumber, TickType type);
    void col23Ticked(int tickNumber, TickType type);
    void col24Ticked(int tickNumber, TickType type);
    void col25Ticked(int tickNumber, TickType type);
    void col26Ticked(int tickNumber, TickType type);
    void col27Ticked(int tickNumber, TickType type);
    void col2sUpTicked(int tickNumber, TickType type);
    void col2sDownTicked(int tickNumber, TickType type);
    void start1Ticked(int tickNumber, TickType type);
    void select1Ticked(int tickNumber, TickType type);
    void start2Ticked(int tickNumber, TickType type);
    void select2Ticked(int tickNumber, TickType type);
};

} // namespace input

#endif // GAMEPADINPUTTRANSLATOR_H
