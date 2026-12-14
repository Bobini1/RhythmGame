//
// Created by bobini on 21.06.23.
//

#include <algorithm>
#include <ranges>
#include "BmsGameReferee.h"

namespace {

auto
keyToGameplayColumn(input::BmsKey key) -> int
{
    switch (key) {
        case input::BmsKey::Col1sDown:
            return static_cast<int>(input::BmsKey::Col1sUp);
        case input::BmsKey::Col2sDown:
            return static_cast<int>(input::BmsKey::Col2sUp);
        default:
            return static_cast<int>(key);
    }
}

}

gameplay::BmsGameReferee::BmsGameReferee(
  std::array<std::vector<charts::BmsNotesData::Note>,
             charts::BmsNotesData::columnNumber> notes,
  const std::vector<std::pair<charts::BmsNotesData::Time, uint64_t>>& bgmNotes,
  std::vector<charts::BmsNotesData::BpmChangeValues> bpmChanges,
  std::vector<charts::BmsNotesData::SpeedChange> speedChanges,
  std::shared_ptr<audio::Sound> mineHitSound,
  BmsLiveScore* score,
  std::unordered_map<uint64_t, std::shared_ptr<audio::Sound>> sounds,
  rules::HitRules hitRules)
  : bpmChanges(std::move(bpmChanges))
  , speedChanges(std::move(speedChanges))
  , sounds(std::move(sounds))
  , hitRules(std::move(hitRules))
  , score(score)
  , mineHitSound(std::move(mineHitSound))
{
    for (int i = 0; i < charts::BmsNotesData::columnNumber; i++) {
        for (const auto& [index, note] :
             std::ranges::views::enumerate(notes[i])) {
            addNote(this->notes[i], this->mines[i], note, index);
        }
    }
    for (const auto& bgmNote : bgmNotes) {
        auto soundId = bgmNote.second;
        if (auto sound = this->sounds.find(soundId);
            sound != this->sounds.end()) {
            this->bgms.emplace_back(bgmNote.first.timestamp,
                                    sound->second.get());
        }
    }
    currentBgms = bgms;
}
auto
gameplay::BmsGameReferee::getSpeedMultiplier(
  std::chrono::nanoseconds offsetFromStart) const -> double
{
    return charts::BmsNotesData::speedMultiplierAt(speedChanges,
                                                   offsetFromStart);
}

void
gameplay::BmsGameReferee::addNote(decltype(notes)::value_type& column,
                                  decltype(mines)::value_type& minesColumn,
                                  const charts::BmsNotesData::Note& note,
                                  int index)
{
    if (note.noteType == charts::BmsNotesData::NoteType::Normal) {
        auto soundId = note.sound;
        if (auto sound = sounds.find(soundId); sound != sounds.end()) {
            column.emplace_back(sound->second.get(),
                                note.time.timestamp,
                                rules::HitRules::NoteType::Normal,
                                index);
        } else {
            // we still want to be able to hit those notes, even if they
            // don't make a sound
            column.emplace_back(nullptr,
                                note.time.timestamp,
                                rules::HitRules::NoteType::Normal,
                                index);
        }
    } else if (note.noteType == charts::BmsNotesData::NoteType::LongNoteBegin) {
        auto soundId = note.sound;
        if (auto sound = sounds.find(soundId); sound != sounds.end()) {
            column.emplace_back(sound->second.get(),
                                note.time.timestamp,
                                rules::HitRules::NoteType::LnBegin,
                                index);
        } else {
            // we still want to be able to hit those notes, even if they
            // don't make a sound
            column.emplace_back(nullptr,
                                note.time.timestamp,
                                rules::HitRules::NoteType::LnBegin,
                                index);
        }
    } else if (note.noteType == charts::BmsNotesData::NoteType::LongNoteEnd) {
        auto soundId = note.sound;
        if (auto sound = sounds.find(soundId); sound != sounds.end()) {
            column.emplace_back(sound->second.get(),
                                note.time.timestamp,
                                rules::HitRules::NoteType::LnEnd,
                                index);
        } else {
            // we still want to be able to hit those notes, even if they
            // don't make a sound
            column.emplace_back(nullptr,
                                note.time.timestamp,
                                rules::HitRules::NoteType::LnEnd,
                                index);
        }
    } else if (note.noteType == charts::BmsNotesData::NoteType::Landmine) {
        // Mine values are gauge points. addMineHit takes a fraction of 100.
        const auto penalty = -note.sound / 100.0;
        minesColumn.emplace_back(penalty, note.time.timestamp, index);
    }
}

void
gameplay::BmsGameReferee::update(std::chrono::nanoseconds offsetFromStart,
                                 bool lastUpdate)
{
    if (lastUpdate) {
        hitRules.disableSound();
        for (const auto& sound : sounds | std::views::values) {
            sound->stop();
        }
        currentBgms = {};
    }
    auto events = std::vector<HitEvent>{};
    for (auto columnIndex = 0; columnIndex < notes.size(); columnIndex++) {
        auto& column = notes[columnIndex];
        std::ranges::copy(
          hitRules.processMisses(column, columnIndex, offsetFromStart),
          std::back_inserter(events));
        std::ranges::copy(hitRules.processMines(mines[columnIndex],
                                                columnIndex,
                                                offsetFromStart,
                                                pressedState[columnIndex],
                                                mineHitSound.get(),
                                                column),
                          std::back_inserter(events));
    }
    if (score->getKeymode() == charts::ChartData::Keymode::K9) {
        // A held LN carries its start deviation. Combo and gauge changes
        // belong at the time the judgement resolves, regardless of deviation.
        std::ranges::stable_sort(events, {}, &HitEvent::getOffsetFromStart);
    } else {
        std::ranges::sort(events, {}, &HitEvent::getHitOffset);
    }
    for (const auto& event : events) {
        score->addHit(event);
    }
    auto played = 0;
    for (const auto& bgm : currentBgms) {
        if (bgm.first < offsetFromStart) {
            bgm.second->play();
            played++;
        } else {
            break;
        }
    }
    currentBgms = currentBgms.subspan(played);
}
auto
gameplay::BmsGameReferee::getBpm(std::chrono::nanoseconds offsetFromStart) const
  -> charts::BmsNotesData::BpmChangeValues
{
    auto bpmChange = std::upper_bound(
      bpmChanges.begin(),
      bpmChanges.end(),
      offsetFromStart,
      [](const std::chrono::nanoseconds& offset, const auto& change) {
          return offset < change.timestamp.timestamp;
      });
    if (bpmChange == bpmChanges.begin()) {
        return *bpmChange;
    }
    --bpmChange;
    return *bpmChange;
}
auto
gameplay::BmsGameReferee::passPressed(std::chrono::nanoseconds offsetFromStart,
                                      input::BmsKey key) -> void
{
    const auto keyIndex = static_cast<int>(key);
    if (keyIndex < 0 || keyIndex >= inputKeyCount) {
        return;
    }
    auto columnIndex = keyToGameplayColumn(key);
    if (columnIndex < 0 || columnIndex >= charts::BmsNotesData::columnNumber) {
        return;
    }
    if (pressedKeys[keyIndex]) {
        return;
    }
    // Live input can arrive between frame updates. Settle earlier mines
    // while the lane still has its previous pressed state.
    if (!mines[columnIndex].empty())
        update(offsetFromStart);
    pressedKeys[keyIndex] = true;
    pressedState[columnIndex]++;
    for (const auto& hit : hitRules.press(notes[columnIndex],
                                          columnIndex,
                                          offsetFromStart,
                                          key,
                                          mines[columnIndex],
                                          mineHitSound.get())) {
        score->addHit(hit);
    }
}
auto
gameplay::BmsGameReferee::getPosition(
  charts::BmsNotesData::BpmChangeValues bpmChange,
  std::chrono::nanoseconds offsetFromStart) -> PositionInfo
{
    auto bpm = bpmChange.bpm;
    auto bpmChangeTime = bpmChange.timestamp.timestamp;
    auto bpmChangePosition = bpmChange.timestamp.position;
    auto bpmChangeBeatPosition = bpmChange.timestamp.beatPosition;
    auto bpmChangeOffset = offsetFromStart - bpmChangeTime;
    auto bpmChangeOffsetSeconds =
      std::chrono::duration_cast<std::chrono::duration<double>>(
        bpmChangeOffset);
    auto bpmChangeOffsetBeats = bpmChangeOffsetSeconds.count() * bpm / 60.0;
    auto bpmChangeOffsetScroll = bpmChangeOffsetBeats * bpmChange.scroll;
    return { .position = bpmChangePosition + bpmChangeOffsetScroll,
             .beatPosition = bpmChangeBeatPosition + bpmChangeOffsetBeats };
}

auto
gameplay::BmsGameReferee::passReleased(std::chrono::nanoseconds offsetFromStart,
                                       input::BmsKey key) -> void
{
    const auto keyIndex = static_cast<int>(key);
    if (keyIndex < 0 || keyIndex >= inputKeyCount) {
        return;
    }
    auto columnIndex = keyToGameplayColumn(key);
    if (columnIndex < 0 || columnIndex >= charts::BmsNotesData::columnNumber) {
        return;
    }
    if (!pressedKeys[keyIndex]) {
        return;
    }
    if (!mines[columnIndex].empty())
        update(offsetFromStart);
    pressedKeys[keyIndex] = false;
    pressedState[columnIndex] = std::max(0, pressedState[columnIndex] - 1);
    score->addHit(
      hitRules.release(notes[columnIndex], columnIndex, offsetFromStart, key));
}
