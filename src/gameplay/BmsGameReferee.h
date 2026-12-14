//
// Created by bobini on 21.06.23.
//

#ifndef RHYTHMGAME_BMSGAMEREFEREE_H
#define RHYTHMGAME_BMSGAMEREFEREE_H

#include <span>
#include "charts/BmsNotesData.h"
#include "input/BmsKeys.h"
#include "BmsLiveScore.h"
#include "gameplay/rules/HitRules.h"
#include "audio/Sound.h"

/**
 * @brief Classes and functions mostly related to gameplay.
 */
namespace gameplay {

/**
 * @brief The update manager of notes and sounds during gameplay.
 * @details The BmsGameReferee class is responsible for getting hits
 * and misses of notes, playing note and BGM sounds,
 * and providing the current position of notes.
 */
class BmsGameReferee
{
    using BgmType = std::pair<std::chrono::nanoseconds, audio::Sound*>;

    std::array<std::vector<rules::HitRules::Note>,
               charts::BmsNotesData::columnNumber>
      notes;
    std::array<std::vector<rules::HitRules::Mine>,
               charts::BmsNotesData::columnNumber>
      mines;
    std::vector<BgmType> bgms;
    std::span<BgmType> currentBgms;
    std::vector<charts::BmsNotesData::BpmChangeValues> bpmChanges;
    std::vector<charts::BmsNotesData::SpeedChange> speedChanges;
    std::unordered_map<uint64_t, std::shared_ptr<audio::Sound>> sounds;
    rules::HitRules hitRules;
    BmsLiveScore* score;
    std::shared_ptr<audio::Sound> mineHitSound;
    static constexpr auto inputKeyCount =
      static_cast<int>(input::BmsKey::Col2sDown) + 1;
    std::array<bool, inputKeyCount> pressedKeys{};
    std::array<int, charts::BmsNotesData::columnNumber> pressedState{};

  public:
    using Position = double;

    ~BmsGameReferee() = default;
    BmsGameReferee(const BmsGameReferee&) = delete;
    BmsGameReferee& operator=(const BmsGameReferee&) = delete;
    BmsGameReferee(BmsGameReferee&&) = default;
    BmsGameReferee& operator=(BmsGameReferee&&) = default;

  private:
    void addNote(decltype(notes)::value_type& column,
                 decltype(mines)::value_type& minesColumn,
                 const charts::BmsNotesData::Note& note,
                 int index);

  public:
    explicit BmsGameReferee(
      std::array<std::vector<charts::BmsNotesData::Note>,
                 charts::BmsNotesData::columnNumber> initialNotes,
      const std::vector<std::pair<charts::BmsNotesData::Time, uint64_t>>&
        bgmNotes,
      std::vector<charts::BmsNotesData::BpmChangeValues> initialBpmChanges,
      std::vector<charts::BmsNotesData::SpeedChange> initialSpeedChanges,
      std::shared_ptr<audio::Sound> initialMineHitSound,
      BmsLiveScore* initialScore,
      std::unordered_map<uint64_t, std::shared_ptr<audio::Sound>> initialSounds,
      rules::HitRules initialHitRules);
    /**
     * @brief Update the internal state of the referee
     * @param offsetFromStart The current time offset from the start of the
     * chart
     * @param lastUpdate If true, don't play any sounds in this and future
     * updates
     * @warning If this function detects a miss and you then use passPressed()
     * or passReleased() with an older timestamp, the miss will not be
     * rectified.
     */
    void update(std::chrono::nanoseconds offsetFromStart,
                bool lastUpdate = false);

    auto getBpm(std::chrono::nanoseconds offsetFromStart) const
      -> charts::BmsNotesData::BpmChangeValues;

    auto getSpeedMultiplier(std::chrono::nanoseconds offsetFromStart) const
      -> double;
    auto hasSpeedChanges() const -> bool { return !speedChanges.empty(); }

    /**
     *  @brief The position at which we are in the chart
     */
    struct PositionInfo
    {
        Position position;     // Expressed in beats * scroll
        Position beatPosition; // Expressed in beats
    };
    /**
     * @brief Get the position in the chart, expressed in beats
     * @param bpm The current BPM change (as returned by getBpm())
     * @param offsetFromStart The time offset from the start of the
     * chart
     * @return The position in the chart
     */
    static auto getPosition(charts::BmsNotesData::BpmChangeValues bpmChange,
                            std::chrono::nanoseconds offsetFromStart)
      -> PositionInfo;

    /**
     * @brief Handle a key press event
     * @param offsetFromStart The time offset from the start of the
     * chart when the press happened
     * @param key The key that was pressed
     * @see update()
     */
    auto passPressed(std::chrono::nanoseconds offsetFromStart,
                     input::BmsKey key) -> void;
    /**
     * @brief Handle a key press event
     * @param offsetFromStart The time offset from the start of the
     * chart when the release happened
     * @param key The key that was released
     * @see update()
     */
    auto passReleased(std::chrono::nanoseconds offsetFromStart,
                      input::BmsKey key) -> void;
};
} // namespace gameplay

#endif // RHYTHMGAME_BMSGAMEREFEREE_H
