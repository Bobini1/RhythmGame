#include <catch2/catch_test_macros.hpp>

#include "audio/ChartAudioPlayer.h"

using namespace std::chrono_literals;

TEST_CASE("chart audio schedules only sounds produced by autoplay",
          "[sounds][ChartAudioPlayer]")
{
    auto notes = charts::BmsNotesData{};
    notes.bgmNotes.emplace_back(charts::BmsNotesData::Time{ 10ns, 0.0, 0.0 },
                                1);
    notes.notes[0] = {
        { { 20ns, 0.0, 0.0 }, {}, charts::BmsNotesData::NoteType::Normal, 2 },
        { { 30ns, 0.0, 0.0 },
          {},
          charts::BmsNotesData::NoteType::LongNoteBegin,
          3 },
        { { 40ns, 0.0, 0.0 },
          {},
          charts::BmsNotesData::NoteType::LongNoteEnd,
          4 },
        { { 50ns, 0.0, 0.0 },
          {},
          charts::BmsNotesData::NoteType::Invisible,
          5 },
        { { 60ns, 0.0, 0.0 }, {}, charts::BmsNotesData::NoteType::Landmine, 6 },
    };

    const auto events = audio::createChartAudioEvents(notes);

    REQUIRE(events.size() == 3);
    CHECK(events[0] == audio::ChartAudioEvent{ 10ns, 1 });
    CHECK(events[1] == audio::ChartAudioEvent{ 20ns, 2 });
    CHECK(events[2] == audio::ChartAudioEvent{ 30ns, 3 });
}

TEST_CASE("chart audio loop keeps the chart tail before restarting",
          "[sounds][ChartAudioPlayer]")
{
    const auto events = std::vector<audio::ChartAudioEvent>{
        { 3s, 1 },
        { 12s, 2 },
    };

    CHECK(audio::chartAudioLoopLength(events, 10s) == 17s);
    CHECK(audio::chartAudioLoopLength(events, 20s) == 25s);
    CHECK(audio::chartAudioLoopLength({}, 0ns) == 5s);
}

TEST_CASE("chart audio preview skips only the leading scheduled silence",
          "[sounds][ChartAudioPlayer]")
{
    auto events = std::vector<audio::ChartAudioEvent>{
        { 5s, 1 },
        { 8s, 2 },
    };

    const auto skipped = audio::skipChartAudioLeadingSilence(events);

    CHECK(skipped == 5s);
    CHECK(events[0] == audio::ChartAudioEvent{ 0ns, 1 });
    CHECK(events[1] == audio::ChartAudioEvent{ 3s, 2 });
    CHECK(audio::chartAudioLoopLength(events, 12s - skipped) == 12s);

    auto emptyEvents = std::vector<audio::ChartAudioEvent>{};
    CHECK(audio::skipChartAudioLeadingSilence(emptyEvents) == 0ns);
}
