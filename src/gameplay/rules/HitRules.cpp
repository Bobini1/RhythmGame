//
// Created by bobini on 22.06.23.
//

#include "HitRules.h"

#include "audio/Sound.h"

#include <ranges>
using namespace std::chrono_literals;
auto
gameplay::rules::HitRules::press(std::span<Note> notes,
                                 const int column,
                                 const std::chrono::nanoseconds hitOffset,
                                 const std::optional<input::BmsKey> key,
                                 std::span<Mine> mines,
                                 audio::Sound* mineHitSound) -> QList<HitEvent>
{
    struct PendingHit
    {
        HitEvent event;
        int notePosition;
    };

    const auto lane = static_cast<std::size_t>(column);
    auto currentNoteIndex = currentNotes[lane];
    auto pendingHits =
      std::vector<PendingHit>{ { HitEvent{ column,
                                           key,
                                           std::nullopt,
                                           hitOffset.count(),
                                           std::nullopt,
                                           HitEvent::Action::Press,
                                           /*initialNoteRemoved=*/false },
                                 -1 } };
    if (releases[lane]) {
        // A frame or replay can deliver the next press before the miss tick.
        auto expired = processMisses(notes, column, hitOffset);
        QList<HitEvent> events(expired.begin(), expired.end());
        if (releases[lane]) {
            releases[lane].reset();
            events.append(pendingHits.front().event);
        } else {
            events.append(press(notes, column, hitOffset, key));
        }
        return events;
    }
    auto subspan = notes.subspan(currentNoteIndex);
    // OpenLR2 processes the next lane object only. A fresh press can
    // detonate a mine strictly inside GREAT, or leave it blocking later taps.
    auto& mineIndex = currentMines[lane];
    auto* mine =
      !popnRank && mineIndex < mines.size() ? &mines[mineIndex] : nullptr;
    if ((mine != nullptr) &&
        (subspan.empty() || mine->index < subspan.front().index)) {
        const auto delta = hitOffset - mine->time;
        const auto window = timingWindows.find(delta);
        if (window == timingWindows.end() ||
            window->second < Judgement::Great ||
            (delta == window->first.lower() &&
             window->second == Judgement::Great)) {
            return { pendingHits.front().event };
        }
        mine->hit = true;
        ++mineIndex;
        if ((mineHitSound != nullptr) && !soundDisabled) {
            mineHitSound->play();
        }
        return { HitEvent{
          column,
          key,
          mine->index,
          hitOffset.count(),
          BmsPoints{ mine->penalty, Judgement::MineHit, delta.count() },
          HitEvent::Action::Press,
          true } };
    }
    const auto subspanStartIndex = currentNoteIndex;
    for (auto iter = subspan.begin(); iter < subspan.end(); ++iter) {
        auto& note = *iter;
        if ((mine != nullptr) && note.index > mine->index) {
            break;
        }
        const auto notePosition = static_cast<int>(subspanStartIndex) +
                                  static_cast<int>(iter - subspan.begin());
        if (note.hit) {
            // Already-hit notes can still trigger EmptyPoor (beatoraja
            // behavior): a press near a consumed note in the EmptyPoor window
            // generates an empty poor penalty.
            // Only Normal and LnBegin are eligible — beatoraja filters out
            // MineNote and LongNote.isEnd() before any judgement logic.
            const auto noteTime = note.time;
            if (!popnRank && note.type != NoteType::LnEnd &&
                note.type != NoteType::Invisible &&
                hitOffset > noteTime + timingWindows.begin()->first.lower() &&
                hitOffset <= noteTime + timingWindows.rbegin()->first.upper()) {
                const auto it = timingWindows.find(hitOffset - noteTime);
                if (it != timingWindows.end() &&
                    it->second == Judgement::EmptyPoor &&
                    !pendingHits.front()
                       .event.getPointsOptional()
                       .has_value()) {
                    pendingHits = { PendingHit{
                      HitEvent(column,
                               key,
                               std::nullopt,
                               hitOffset.count(),
                               BmsPoints{
                                 hitValueFactory(hitOffset - noteTime,
                                                 Judgement::EmptyPoor),
                                 Judgement::EmptyPoor,
                                 (hitOffset - noteTime).count(),
                               },
                               HitEvent::Action::Press,
                               /*initialNoteRemoved=*/false),
                      -1 } };
                }
            }
            currentNoteIndex++;
            continue;
        }
        if (note.type == NoteType::LnEnd || note.type == NoteType::Invisible) {
            currentNoteIndex++;
            continue;
        }
        auto noteTime = note.time;
        if (hitOffset <= noteTime + timingWindows.begin()->first.lower()) {
            break;
        }
        if (hitOffset > noteTime + timingWindows.rbegin()->first.upper()) {
            currentNoteIndex++;
            continue;
        }
        const auto result = timingWindows.find(hitOffset - noteTime)->second;
        // PMS allows one non-consuming BAD or empty POOR per note.
        if (popnRank && result <= Judgement::Bad) {
            // Combo priority advances past a late BAD to another late
            // candidate, but never to an early BAD.
            if (!note.penalized && (pendingHits.front().notePosition < 0 ||
                                    hitOffset > noteTime)) {
                pendingHits.front() = {
                    HitEvent(
                      column,
                      key,
                      note.index,
                      hitOffset.count(),
                      BmsPoints{ 0, result, (hitOffset - noteTime).count() },
                      HitEvent::Action::Press,
                      false),
                    notePosition
                };
            }
            ++currentNoteIndex;
            continue;
        }
        // LN late-Bad removal (beatoraja behavior): an LN start that is late
        // beyond the Good window is ignored — it will be missed later by
        // processMisses instead of getting a Bad judgement.
        if (note.type == NoteType::LnBegin && result == Judgement::Bad &&
            (hitOffset - noteTime) > std::chrono::nanoseconds{ 0 }) {
            currentNoteIndex++;
            continue;
        }
        if (result != Judgement::EmptyPoor
#ifndef RHYTHMGAME_BOTTOM_NOTES_GET_PRIORITY
            && result != Judgement::Bad
#endif
        ) {
            note.hit = true;
            if (note.sound != nullptr && !soundDisabled) {
                note.sound->play();
            }

            // Collect multi-bad events: earlier notes that were in the Bad
            // window get a Bad judgement instead of being silently dropped
            // (they would otherwise become Poor misses later).
            auto multiBadEvents = QList<HitEvent>{};
            for (const auto& pending : pendingHits) {
                if (!popnRank && pending.notePosition >= 0 &&
                    pending.event.getPointsOptional().has_value() &&
                    pending.event.getPointsOptional()->getJudgement() ==
                      Judgement::Bad &&
                    notes[static_cast<std::size_t>(pending.notePosition)]
                        .type == NoteType::Normal) {
                    notes[static_cast<std::size_t>(pending.notePosition)].hit =
                      true;
                    auto event = pending.event;
                    event.setAction(HitEvent::Action::None);
                    multiBadEvents.append(std::move(event));
                }
            }

            if (note.type != NoteType::LnBegin) {
                multiBadEvents.append(
                  { column,
                    key,
                    note.index,
                    hitOffset.count(),
                    BmsPoints{
                      hitValueFactory(hitOffset - noteTime, result),
                      result,
                      (hitOffset - noteTime).count(),
                    },
                    HitEvent::Action::Press,
                    /*initialNoteRemoved=*/true });
                return multiBadEvents;
            }

            lnBeginPoints[lane] = BmsPoints{
                hitValueFactory(hitOffset - noteTime, result),
                result,
                (hitOffset - noteTime).count(),
            };
            lnPressedKeys[lane] = result == Judgement::Bad ? std::nullopt : key;
            multiBadEvents.append({ column,
                                    key,
                                    note.index,
                                    hitOffset.count(),
                                    BmsPoints{
                                      0.0,
                                      Judgement::LnBeginHit,
                                      (hitOffset - noteTime).count(),
                                    },
                                    HitEvent::Action::Press,
                                    /*initialNoteRemoved=*/true });
            if (popnRank && hitOffset > std::next(iter)->time) {
                // A short LN can still be hit after its tail. Resolve it
                // now, never backdate its score to before the head press.
                auto& tail = *std::next(iter);
                tail.hit = true;
                lnPressedKeys[lane].reset();
                multiBadEvents.append({ column,
                                        key,
                                        tail.index,
                                        hitOffset.count(),
                                        lnBeginPoints[lane],
                                        HitEvent::Action::None,
                                        true });
            } else if (result == Judgement::Bad) {
                const auto nextNote = std::next(iter);
                nextNote->hit = true;
                multiBadEvents.append(
                  { column,
                    nextNote->index,
                    hitOffset.count(),
                    BmsPoints{
                      hitValueFactory(hitOffset - noteTime, Judgement::Bad),
                      result,
                      (hitOffset - noteTime).count(),
                    },
                    HitEvent::Action::None,
                    /*initialNoteRemoved=*/true });
            }
            return multiBadEvents;
        }
        if (!pendingHits.front().event.getPointsOptional().has_value() ||
            (result == Judgement::Bad &&
             (pendingHits.front().notePosition < 0 ||
              notes[static_cast<std::size_t>(pendingHits.front().notePosition)]
                  .type != NoteType::LnBegin))) {

            auto pendingHit = PendingHit{
                HitEvent(column,
                         key,
                         note.index,
                         hitOffset.count(),
                         BmsPoints{
                           hitValueFactory(hitOffset - noteTime, result),
                           result,
                           (hitOffset - noteTime).count(),
                         },
                         HitEvent::Action::Press,
                         /*initialNoteRemoved=*/result != Judgement::EmptyPoor),
                notePosition
            };
            if (!pendingHits.front().event.getPointsOptional().has_value() ||
                result > pendingHits.front()
                           .event.getPointsOptional()
                           .value()
                           .getJudgement()) {
                pendingHits = { pendingHit };
            } else {
                pendingHit.event.setAction(HitEvent::Action::None);
                pendingHits.push_back(pendingHit);
            }

            if (note.type == NoteType::LnBegin &&
                result != Judgement::EmptyPoor) {
                pendingHits.back().event.setPoints(BmsPoints{
                  0.0,
                  Judgement::LnBeginHit,
                  (hitOffset - noteTime).count(),
                });
                const auto nextNote = std::next(iter);
                pendingHits.push_back(PendingHit{
                  HitEvent{
                    column,
                    nextNote->index,
                    hitOffset.count(),
                    BmsPoints{
                      hitValueFactory(hitOffset - noteTime, Judgement::Bad),
                      result,
                      (hitOffset - noteTime).count(),
                    },
                    HitEvent::Action::None,
                    /*initialNoteRemoved=*/true },
                  notePosition + 1 });
            }
        }
        currentNoteIndex++;
    }
    if (pendingHits.front().event.getPointsOptional().has_value() &&
        pendingHits.front().event.getPointsOptional().value().getJudgement() ==
          Judgement::Bad) {
        for (auto& hitEvent : pendingHits) {
            if (!soundDisabled && hitEvent.notePosition != -1 &&
                notes[static_cast<std::size_t>(hitEvent.notePosition)].sound !=
                  nullptr &&
                notes[static_cast<std::size_t>(hitEvent.notePosition)].type !=
                  NoteType::LnEnd) {
                notes[static_cast<std::size_t>(hitEvent.notePosition)]
                  .sound->play();
                break;
            }
        }
    } else {
        auto notesToCheck = notes.subspan(0, currentNoteIndex);
        auto found = false;
        for (auto& note : std::ranges::reverse_view(notesToCheck)) {
            if (note.time <= hitOffset) {
                if (note.sound != nullptr && !soundDisabled) {
                    note.sound->play();
                }
                found = true;
                break;
            }
        }
        if (!found) {
            if (!notes.empty() && notes.front().sound != nullptr &&
                !soundDisabled) {
                notes.front().sound->play();
            }
        }
    }

    auto result = QList<HitEvent>{};
    result.reserve(static_cast<qsizetype>(pendingHits.size()));
    for (const auto& note : pendingHits) {
        if (popnRank && note.notePosition != -1) {
            notes[static_cast<std::size_t>(note.notePosition)].penalized = true;
        } else if (note.notePosition != -1 &&
                   note.event.getPointsOptional().has_value() &&
                   note.event.getPointsOptional()->getJudgement() !=
                     Judgement::EmptyPoor) {
            notes[static_cast<std::size_t>(note.notePosition)].hit = true;
        }
        result.append(note.event);
    }
    return result;
}
auto
gameplay::rules::HitRules::processMisses(
  std::span<Note> notes,
  int column,
  const std::chrono::nanoseconds offsetFromStart) -> std::vector<HitEvent>
{
    const auto lane = static_cast<std::size_t>(column);
    auto& currentNoteIndex = currentNotes[lane];
    if (currentNoteIndex >= notes.size()) {
        return {};
    }
    auto events = std::vector<HitEvent>{};
    notes = notes.subspan(currentNoteIndex);
    const auto upperBound = timingWindows.rbegin()->first.upper();
    bool waitingForMiss = false;
    for (auto iter = notes.begin(); iter < notes.end(); ++iter) {
        auto& hit = iter->hit;
        if (hit) {
            if (!waitingForMiss) {
                ++currentNoteIndex;
            }
            continue;
        }
        auto noteTime = iter->time;
        if (iter->type == NoteType::LnEnd && releases[lane]) {
            const auto& release = *releases[lane];
            // Beatoraja 0.8.9: if the tail passes before the BAD
            // release margin expires, the stored head judgement wins.
            const auto expiry = release.time + std::chrono::milliseconds(200);
            const bool dropped = expiry <= noteTime;
            if (dropped ? offsetFromStart < expiry
                        : offsetFromStart <= noteTime) {
                break;
            }
            events.emplace_back(column,
                                iter->index,
                                (dropped ? expiry : noteTime).count(),
                                dropped ? release.points : lnBeginPoints[lane],
                                HitEvent::Action::None,
                                true);
            releases[lane].reset();
            lnPressedKeys[lane].reset();
            hit = true;
            if (!waitingForMiss) {
                ++currentNoteIndex;
            }
            continue;
        }
        if (offsetFromStart <= noteTime + upperBound) {
            // For LnEnd notes whose LnBegin was hit, judge them as soon as
            // the current time passes the LN end time (matching beatoraja's
            // immediate held-past-end judgement at line 619 of JudgeManager).
            // Without this, the LN end sits unjudged for up to 200ms,
            // during which lnBeginPoints[lane] can be overwritten by a
            // subsequent LN press in the same column.
            if (iter->type != NoteType::LnEnd || offsetFromStart <= noteTime) {
                if (!popnRank || offsetFromStart <= noteTime) {
                    break;
                }
                // Combo priority may have started a later LN while this
                // note is still awaiting a miss. Resolve the active tail
                // independently, without advancing past the missed note.
                waitingForMiss = true;
                if (iter->type == NoteType::LnBegin) {
                    ++iter;
                }
                continue;
            }
        }
        if (iter->type == NoteType::LnEnd) {
            if (iter->time <= offsetFromStart) {
                lnPressedKeys[lane] = std::nullopt;
                events.emplace_back(
                  column,
                  iter->index,
                  noteTime.count(),
                  BmsPoints{ lnBeginPoints[lane].getValue(),
                             lnBeginPoints[lane].getJudgement(),
                             popnRank ? lnBeginPoints[lane].getDeviation()
                                      : 0 },
                  HitEvent::Action::None,
                  /*initialNoteRemoved=*/true);
                hit = true;
            }
        } else if (iter->type == NoteType::LnBegin ||
                   iter->type == NoteType::Normal) {
            if (iter->penalized) {
                events.emplace_back(column,
                                    iter->index,
                                    (noteTime + upperBound).count(),
                                    std::nullopt,
                                    HitEvent::Action::None,
                                    true);
            } else {
                events.emplace_back(
                  column,
                  iter->index,
                  (noteTime + upperBound).count(),
                  BmsPoints{ hitValueFactory(upperBound, Judgement::Poor),
                             Judgement::Poor,
                             (offsetFromStart - noteTime).count() },
                  HitEvent::Action::None,
                  /*initialNoteRemoved=*/true);
            }
            hit = true;
        }
        // register a skip event for the end of the long note
        if (iter->type == NoteType::LnBegin) {
            lnPressedKeys[lane] = std::nullopt;
            if (iter->sound != nullptr) {
                iter->sound->stop();
            }
            const auto nextNote = std::next(iter);
            auto nextNoteTime = nextNote->time;
            events.emplace_back(
              column,
              nextNote->index,
              (noteTime + upperBound).count(),
              BmsPoints{ hitValueFactory(upperBound, Judgement::LnEndSkip),
                         Judgement::LnEndSkip,
                         (noteTime + upperBound - nextNoteTime).count() },
              HitEvent::Action::None,
              /*initialNoteRemoved=*/true);
            nextNote->hit = true;
        }
        if (!waitingForMiss) {
            ++currentNoteIndex;
        }
    }
    return events;
}
gameplay::rules::HitRules::HitRules(
  TimingWindows initialTimingWindows,
  std::function<double(std::chrono::nanoseconds, Judgement judgement)>
    initialHitValueFactory,
  std::optional<double> initialPopnRank)
  : timingWindows(std::move(initialTimingWindows))
  , hitValueFactory(std::move(initialHitValueFactory))
  , popnRank(initialPopnRank)
{
}
void
gameplay::rules::HitRules::disableSound()
{
    soundDisabled = true;
}
auto
gameplay::rules::HitRules::processMines(
  std::span<Mine> mines,
  int column,
  std::chrono::nanoseconds offsetFromStart,
  bool pressed,
  audio::Sound* mineHitSound,
  std::span<const Note> notes) -> std::vector<HitEvent>
{
    const auto lane = static_cast<std::size_t>(column);
    auto& currentMineIndex = currentMines[lane];
    if (currentMineIndex >= mines.size()) {
        return {};
    }
    auto mineHits = std::vector<HitEvent>{};
    mines = mines.subspan(currentMineIndex);
    auto playSound = false;
    // Wait for passage so inputs exactly at the mine time count.
    const auto next = currentNotes[lane];
    for (auto& mine : mines) {
        if (offsetFromStart <= mine.time) {
            break;
        }
        if (!popnRank && next < notes.size() &&
            notes[next].index < mine.index) {
            break;
        }
        mine.hit = true;
        ++currentMineIndex;
        playSound |= pressed;
        mineHits.emplace_back(
          column,
          mine.index,
          mine.time.count(),
          BmsPoints{ pressed ? mine.penalty : 0.0,
                     pressed ? Judgement::MineHit : Judgement::MineAvoided,
                     0 },
          HitEvent::Action::None,
          true);
    }
    if (playSound && mineHitSound != nullptr && !soundDisabled) {
        mineHitSound->play();
    }
    return mineHits;
}
auto
gameplay::rules::HitRules::release(std::span<Note> notes,
                                   const int column,
                                   const std::chrono::nanoseconds hitOffset,
                                   const std::optional<input::BmsKey> key)
  -> HitEvent
{
    const auto lane = static_cast<std::size_t>(column);
    const auto currentNoteIndex = currentNotes[lane];
    const auto windowLow = [&] {
        for (const auto& [window, judgement] : timingWindows) {
            if (judgement == Judgement::Good) {
                return window.lower();
            }
        }
        return std::chrono::nanoseconds{ 0 };
    }();
    if (currentNoteIndex > notes.size()) {
        return { column,
                 key,
                 std::nullopt,
                 hitOffset.count(),
                 std::nullopt,
                 HitEvent::Action::Release,
                 /*initialNoteRemoved=*/false };
    }
    for (auto iter =
           notes.begin() + static_cast<std::ptrdiff_t>(currentNoteIndex);
         iter < notes.end();
         ++iter) {
        if (iter->hit) {
            continue;
        }
        if (iter->type != NoteType::LnEnd) {
            // An unjudged earlier note need not be the active hold in PMS.
            if (popnRank && iter->time <= hitOffset) {
                continue;
            }
            return { column,
                     key,
                     std::nullopt,
                     hitOffset.count(),
                     std::nullopt,
                     HitEvent::Action::Release,
                     /*initialNoteRemoved=*/false };
        }
        auto noteTime = iter->time;
        auto& lnBegin = *(iter - 1);
        if (!lnBegin.hit) {
            continue;
        }
        if (lnPressedKeys[lane].has_value() && key.has_value() &&
            lnPressedKeys[lane] != key) {
            return { column,
                     key,
                     std::nullopt,
                     hitOffset.count(),
                     std::nullopt,
                     HitEvent::Action::Release,
                     /*initialNoteRemoved=*/false };
        }
        if (popnRank && hitOffset < noteTime) {
            const auto early =
              static_cast<double>((noteTime - hitOffset).count()) / 1000.0;
            const auto endJudge =
              early <= 120000 ? Judgement::Perfect
              : early <= std::clamp(1500 * *popnRank, 120000.0, 283000.0)
                ? Judgement::Great
              : early <= std::clamp(2170 * *popnRank, 120000.0, 283000.0)
                ? Judgement::Good
                : Judgement::Bad;
            auto judge = std::min(endJudge, lnBeginPoints[lane].getJudgement());
            auto delta = hitOffset - noteTime;
            // Beatoraja 0.8.9 finalizes a valid release immediately,
            // reporting the larger deviation. Only an early BAD is pending.
            const auto start =
              std::chrono::nanoseconds(lnBeginPoints[lane].getDeviation());
            const auto deviation =
              std::chrono::abs(start) > -delta ? start : delta;
            if (judge != Judgement::Bad ||
                deviation >= std::chrono::nanoseconds::zero()) {
                iter->hit = true;
                lnPressedKeys[lane].reset();
                return { column,
                         key,
                         iter->index,
                         hitOffset.count(),
                         BmsPoints{ hitValueFactory(deviation, judge),
                                    judge,
                                    deviation.count() },
                         HitEvent::Action::Release,
                         true };
            }
            releases[lane] = Release{
                hitOffset,
                BmsPoints{ hitValueFactory(delta, judge), judge, delta.count() }
            };
            return { column,       key,
                     std::nullopt, hitOffset.count(),
                     std::nullopt, HitEvent::Action::Release,
                     false };
        }
        // dropped too early
        if (hitOffset < noteTime + windowLow) {
            iter->hit = true;
            lnPressedKeys[lane] = std::nullopt;
            return { column,
                     key,
                     iter->index,
                     hitOffset.count(),
                     BmsPoints{
                       hitValueFactory(hitOffset - noteTime, Judgement::Bad),
                       Judgement::Bad,
                       (hitOffset - noteTime).count() },
                     HitEvent::Action::Release,
                     /*initialNoteRemoved=*/true };
        }
        // Held past the LN end time: judge with start judgement
        // (beatoraja behavior - line 619 of JudgeManager)
        if (hitOffset >= noteTime) {
            iter->hit = true;
            lnPressedKeys[lane] = std::nullopt;
            return { column,
                     key,
                     iter->index,
                     noteTime.count(),
                     BmsPoints{ lnBeginPoints[lane].getValue(),
                                lnBeginPoints[lane].getJudgement(),
                                popnRank ? lnBeginPoints[lane].getDeviation()
                                         : (hitOffset - noteTime).count() },
                     HitEvent::Action::Release,
                     /*initialNoteRemoved=*/true };
        }
        iter->hit = true;
        lnPressedKeys[lane] = std::nullopt;
        return { column,
                 key,
                 iter->index,
                 noteTime.count(),
                 BmsPoints{ lnBeginPoints[lane].getValue(),
                            lnBeginPoints[lane].getJudgement(),
                            (hitOffset - noteTime).count() },
                 HitEvent::Action::Release,
                 /*initialNoteRemoved=*/true };
    }
    return { column,
             key,
             std::nullopt,
             hitOffset.count(),
             std::nullopt,
             HitEvent::Action::Release,
             /*initialNoteRemoved=*/false };
}
