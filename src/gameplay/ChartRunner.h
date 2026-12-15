//
// Created by bobini on 18.08.23.
//

#ifndef RHYTHMGAME_CHART_H
#define RHYTHMGAME_CHART_H

#include "BmsGameReferee.h"
#include "charts/ChartData.h"
#include "ChartStartGate.h"
#include "scores/BmsScore.h"
#include "BmsLiveScore.h"
#include "profiles/Profile.h"
#include "gameplay/Bga.h"
#include "NoteState.h"

#include <array>
#include <chrono>
#include <cstddef>

#include <QTimer>
#include <QFutureWatcher>
namespace gameplay {
class GameplayState;
class Player;

/**
 * @brief The main class responsible for running a chart during gameplay.
 * @details Once start() is called and the BGA and sounds are loaded, the
 * ChartRunner starts its update timer. It updates the player objects on each
 * timer tick. It also handles key events and passes them to the appropriate
 * player object.
 */
class ChartRunner final : public QObject
{
    Q_OBJECT

  public:
    enum class EventType
    {
        KeyPress,
        KeyRelease
    };
    Q_ENUM(EventType)
    enum Status
    {
        Loading,
        Ready,
        Running,
        Finished
    };
    Q_ENUM(Status)

  private:
    Player* player1;
    Player* player2;

    /** @brief The chart data of the chart being played. */
    Q_PROPERTY(charts::ChartData* chartData READ getChartData CONSTANT)
    /** @brief The BGA object. Initially null. */
    Q_PROPERTY(gameplay::BgaContainer* bga READ getBga NOTIFY bgaLoaded)
    /** @brief The current status of the chart runner. */
    Q_PROPERTY(Status status READ getStatus NOTIFY statusChanged)
    /** A start request waiting for resources or an external start hold. */
    Q_PROPERTY(bool startPending READ startPending NOTIFY startPendingChanged)
    /**
     * @brief The keymode of the chart being played.
     * @details Can be different from the keymode of chartData when
     * profiles::dp_options::DpOptions is battle.
     * @note This is the property used to determine which gampley screen to
     * load.
     */
    Q_PROPERTY(charts::ChartData::Keymode keymode READ getKeymode CONSTANT)
    /**
     * @brief The player 1 object.
     * @details When playing single player, this is the only player object
     * (even when the player plays on the right side).
     */
    Q_PROPERTY(Player* player1 READ getPlayer1 CONSTANT)
    /**
     * @brief The player 2 object.
     * @details Only set in battle mode, null otherwise.
     */
    Q_PROPERTY(Player* player2 READ getPlayer2 CONSTANT)
    /**
     * @brief Mapping of BmsKey to column index. Usually iota by default except
     * in 10k mode, where the P2 side has columns moved right.
     * @details If you want to flip scratch in 5k mode, you will want key 3 to
     * correspond to column 1. Use this to achieve that.
     */
    Q_PROPERTY(QList<int> inputMapping READ getInputMapping WRITE
                 setInputMapping NOTIFY inputMappingChanged)

    QTimer propertyUpdateTimer;
    std::chrono::steady_clock::time_point startTimepoint;
    charts::ChartData* chartData;
    gameplay::BgaContainer* bga{};
    QFuture<std::unique_ptr<gameplay::BgaContainer>> bgaFuture;
    QFutureWatcher<std::unique_ptr<gameplay::BgaContainer>> bgaFutureWatcher;
    Status status{ Loading };
    ChartStartGate startGate;
    charts::ChartData::Keymode keymode;
    QList<int> inputMapping;
    static constexpr auto physicalKeyCount =
      static_cast<std::size_t>(input::BmsKey::Col2sDown) + 1;
    enum class KeyState
    {
        Released,
        VisualOnly,
        Gameplay
    };
    std::array<KeyState, physicalKeyCount> pressedInputKeys{};
    bool inputSuppressedValue{};

    void updateElapsed();
    void startNow();
    void clearPressedInputKeys();
    int numberOfSetupCalls = 0;
    void setStatus(Status newStatus);
    void setup();

  public:
    explicit ChartRunner(
      charts::ChartData* initialChartData,
      QFuture<std::unique_ptr<gameplay::BgaContainer>> initialBgaFuture,
      charts::ChartData::Keymode initialKeymode,
      Player* initialPlayer1,
      Player* initialPlayer2,
      QObject* parent = nullptr);

    Q_INVOKABLE void start();
    [[nodiscard]] auto startPending() const -> bool;
    void holdStart();
    void releaseStart();

    void passKey(input::BmsKey key, EventType eventType, int64_t time);

    Q_INVOKABLE QList<scores::BmsScore*> finish();

    auto getChartData() const -> charts::ChartData*;
    auto getKeymode() const -> charts::ChartData::Keymode;

    auto getStatus() const -> Status;

    auto getBga() const -> gameplay::BgaContainer*;

    auto getPlayer1() const -> Player*;
    auto getPlayer2() const -> Player*;
    auto getInputMapping() const -> QList<int>;
    void setInputMapping(QList<int> newInputMapping);
    [[nodiscard]] auto inputSuppressed() const -> bool;
    void setInputSuppressed(bool suppressed);
    auto currentOffsetFromStart() const -> std::chrono::nanoseconds;

  signals:
    void statusChanged();
    void startPendingChanged();
    void bgaLoaded();
    void inputMappingChanged();
};

/**
 * @brief A player of a chart.
 * @details The Player class represents a player of a chart. It plays sounds,
 * gets its score updated, etc.
 */
class Player : public QObject
{
    Q_OBJECT
    /**
     * @brief The notes of the chart being played.
     */
    Q_PROPERTY(charts::BmsNotes* notes READ getNotes CONSTANT)
    /**
     * @brief The live score of the player, which gets updated during
     * gameplay.
     */
    Q_PROPERTY(BmsLiveScore* score READ getScore CONSTANT)
    /**
     * @brief The gameplay state of the player, containing column states and
     * barlines.
     */
    Q_PROPERTY(GameplayState* state READ getState CONSTANT)
    /**
     * @brief Playable column indices in the default visual order.
     * @details Uses the player's effective keymode, with the left scratch first
     * and the right scratch last. Five-key modes omit unused columns. Themes
     * can reorder these indices without changing the underlying column states.
     */
    Q_PROPERTY(QList<int> columns READ getColumns CONSTANT)
    /**
     * @brief The profile of the player.
     */
    Q_PROPERTY(profiles::Profile* profile READ getProfile CONSTANT)
    /**
     * @brief The positition in the chart, expressed in beats*scroll
     */
    Q_PROPERTY(double position READ getPosition NOTIFY positionChanged)
    /**
     * @brief The position in the chart, expressed in beats
     */
    Q_PROPERTY(
      double beatPosition READ getBeatPosition NOTIFY beatPositionChanged)
    /**
     * @brief The current BPM of the chart.
     */
    Q_PROPERTY(double bpm READ getBpm NOTIFY bpmChanged)
    /**
     * @brief The current `#SCROLL` of the chart.
     */
    Q_PROPERTY(double scroll READ getScroll NOTIFY scrollChanged)
    /**
     * @brief Current `#SPEED` multiplier at the visual chart time, or 1.
     * @details Multiply drawing distances from the judgement line by this
     * value. Note positions, BPM, `#SCROLL` and hit timestamps are unchanged.
     */
    Q_PROPERTY(double speedMultiplier READ getSpeedMultiplier NOTIFY
                 speedMultiplierChanged)
    /**
     * @brief The elapsed time since the start of the chart, in nanoseconds.
     */
    Q_PROPERTY(int64_t elapsed READ getElapsed NOTIFY elapsedChanged)
    /**
     * @brief The current status of the player.
     */
    Q_PROPERTY(ChartRunner::Status status READ getStatus NOTIFY statusChanged)
    /**
     * @brief The length of the chart in nanoseconds.
     */
    Q_PROPERTY(int64_t chartLength READ getChartLength CONSTANT)

    charts::BmsNotes* notes;
    GameplayState* state;
    QPointer<profiles::Profile> profile;
    BmsGameReferee::Position position{};
    BmsGameReferee::Position beatPosition{};
    ChartRunner::Status status{ ChartRunner::Status::Loading };
    int64_t elapsed{};
    std::chrono::nanoseconds chartLength;
    double bpm;
    double scroll = 1.0;
    double speedMultiplier = 1.0;

    void setElapsed(int64_t newElapsed);
    void setPosition(BmsGameReferee::Position newPosition);
    void setBeatPosition(BmsGameReferee::Position newBeatPosition);
    void setBpm(double newBpm);
    void setScroll(double second);
    auto visualOffset() const -> std::chrono::nanoseconds;
    auto positionInfoAt(std::chrono::nanoseconds offsetFromStart) const
      -> BmsGameReferee::PositionInfo;

    QFutureWatcher<BmsGameReferee> refereeWatcher;
    QFuture<BmsGameReferee> refereeFuture;
    BmsLiveScore* score;

  protected:
    std::optional<BmsGameReferee> referee;

  public:
    explicit Player(charts::BmsNotes* initialNotes,
                    BmsLiveScore* initialScore,
                    GameplayState* initialState,
                    profiles::Profile* initialProfile,
                    QFuture<BmsGameReferee> initialReferee,
                    std::chrono::nanoseconds initialChartLength,
                    double initialBpm,
                    QObject* parent = nullptr);
    virtual void update(std::chrono::nanoseconds offsetFromStart,
                        bool lastUpdate);
    virtual void passKey(input::BmsKey key,
                         ChartRunner::EventType eventType,
                         std::chrono::nanoseconds offset);
    void setup();
    auto getNotes() const -> charts::BmsNotes*;
    auto getScore() const -> BmsLiveScore*;
    auto getState() const -> GameplayState*;
    auto getColumns() const -> QList<int>;
    /** Whether a column index identifies a scratch lane. */
    Q_INVOKABLE bool isScratchColumn(int column) const;
    auto getProfile() const -> profiles::Profile*;
    auto getPosition() const -> double;
    auto getBeatPosition() const -> double;
    auto positionAt(std::chrono::nanoseconds offsetFromStart) const -> double;
    auto speedMultiplierAt(std::chrono::nanoseconds offsetFromStart) const
      -> double;
    auto hasSpeedChanges() const -> bool;
    auto getSpeedMultiplier() const -> double { return speedMultiplier; }
    auto beatPositionAt(std::chrono::nanoseconds offsetFromStart) const
      -> double;
    auto getElapsed() const -> int64_t;
    auto getStatus() const -> ChartRunner::Status;
    void setStatus(ChartRunner::Status newStatus);
    auto getChartLength() const -> int64_t;
    auto getBpm() const -> double;
    auto getScroll() const -> double;
    auto finish(const charts::ChartData& chartData) -> scores::BmsScore*;

  signals:
    void positionChanged(double delta);
    void beatPositionChanged(double delta);
    void elapsedChanged(int64_t delta);
    void bpmChanged();
    void scrollChanged();
    void speedMultiplierChanged();
    void statusChanged();
};

/**
 * @brief A player that replays a recorded score.
 * @details The RePlayer class replays a recorded score. It does not accept
 * any input from the user.
 */
class RePlayer final : public Player
{
    Q_OBJECT
    /**
     * @brief The score being replayed.
     */
    Q_PROPERTY(scores::BmsScore* replayedScore READ getReplayedScore CONSTANT)

    scores::BmsScore* replayedScore;
    std::span<const HitEvent> events;

  public:
    explicit RePlayer(charts::BmsNotes* newNotes,
                      BmsLiveScore* newScore,
                      GameplayState* newState,
                      profiles::Profile* newProfile,
                      QFuture<BmsGameReferee> newReferee,
                      std::chrono::nanoseconds newChartLength,
                      double initialBpm,
                      scores::BmsScore* initialReplayedScore,
                      QObject* parent = nullptr);
    void passKey(input::BmsKey key,
                 ChartRunner::EventType eventType,
                 std::chrono::nanoseconds offset) override;
    void update(std::chrono::nanoseconds offsetFromStart,
                bool lastUpdate) override;
    auto getReplayedScore() const -> scores::BmsScore*;
};

/**
 * @brief A player that plays automatically, hitting all notes perfectly.
 * @details The AutoPlayer class plays automatically, hitting all notes
 * perfectly. Its score is not saved.
 */
class AutoPlayer final : public Player
{
    Q_OBJECT
    std::vector<HitEvent> eventsVec;
    std::span<const HitEvent> events;

  public:
    explicit AutoPlayer(charts::BmsNotes* newNotes,
                        BmsLiveScore* newScore,
                        GameplayState* newState,
                        profiles::Profile* newProfile,
                        QFuture<BmsGameReferee> newReferee,
                        std::chrono::nanoseconds newChartLength,
                        double initialBpm,
                        std::vector<HitEvent> initialEvents,
                        QObject* parent = nullptr);
    void passKey(input::BmsKey key,
                 ChartRunner::EventType eventType,
                 std::chrono::nanoseconds offset) override;
    void update(std::chrono::nanoseconds offsetFromStart,
                bool lastUpdate) override;
};

} // namespace gameplay

#endif // RHYTHMGAME_CHART_H
