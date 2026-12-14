//
// Created by bobini on 22.07.2022.
//

#include "ParsedBmsChart.h"

#include <iterator>

auto
charts::ParsedBmsChart::mergeTags(Tags& first, Tags second) -> void
{
    if (second.title.has_value()) {
        first.title = std::move(second.title);
    }
    if (second.artist.has_value()) {
        first.artist = std::move(second.artist);
    }
    if (second.subTitle.has_value()) {
        first.subTitle = std::move(second.subTitle);
    }
    if (second.subArtist.has_value()) {
        first.subArtist = std::move(second.subArtist);
    }
    if (second.genre.has_value()) {
        first.genre = std::move(second.genre);
    }
    if (second.stageFile.has_value()) {
        first.stageFile = std::move(second.stageFile);
    }
    if (second.banner.has_value()) {
        first.banner = std::move(second.banner);
    }
    if (second.backBmp.has_value()) {
        first.backBmp = std::move(second.backBmp);
    }
    if (second.bpm.has_value()) {
        first.bpm = second.bpm;
    }
    if (second.total.has_value()) {
        first.total = second.total;
    }
    if (second.rank.has_value()) {
        first.rank = second.rank;
    }
    if (second.pmsRank.has_value()) {
        first.pmsRank = second.pmsRank;
    }
    if (second.playLevel.has_value()) {
        first.playLevel = second.playLevel;
    }
    if (second.difficulty.has_value()) {
        first.difficulty = second.difficulty;
    }
    if (second.lnObj.has_value()) {
        first.lnObj = second.lnObj;
    }
    if (second.lnType.has_value()) {
        first.lnType = second.lnType;
    }
    if (second.base.has_value()) {
        first.base = second.base;
    }
    auto appendMoved = [](auto& destination, auto& source) {
        destination.insert(destination.end(),
                           std::make_move_iterator(source.begin()),
                           std::make_move_iterator(source.end()));
    };
    appendMoved(first.exBpms, second.exBpms);
    appendMoved(first.stops, second.stops);
    appendMoved(first.scrolls, second.scrolls);
    appendMoved(first.speeds, second.speeds);
    appendMoved(first.wavs, second.wavs);
    appendMoved(first.bmps, second.bmps);
    for (auto& [key, measure] : second.measures) {
        auto& firstMeasure = first.measures[key];
        for (std::size_t column = 0; column < measure.p1VisibleNotes.size();
             ++column) {
            for (auto& definition : measure.p1VisibleNotes[column]) {
                firstMeasure.p1VisibleNotes[column].push_back(
                  std::move(definition));
            }
        }
        for (std::size_t column = 0; column < measure.p2VisibleNotes.size();
             ++column) {
            for (auto& definition : measure.p2VisibleNotes[column]) {
                firstMeasure.p2VisibleNotes[column].push_back(
                  std::move(definition));
            }
        }
        for (std::size_t column = 0; column < measure.p1InvisibleNotes.size();
             ++column) {
            for (auto& definition : measure.p1InvisibleNotes[column]) {
                firstMeasure.p1InvisibleNotes[column].push_back(
                  std::move(definition));
            }
        }
        for (std::size_t column = 0; column < measure.p2InvisibleNotes.size();
             ++column) {
            for (auto& definition : measure.p2InvisibleNotes[column]) {
                firstMeasure.p2InvisibleNotes[column].push_back(
                  std::move(definition));
            }
        }
        for (std::size_t column = 0; column < measure.p1LongNotes.size();
             ++column) {
            for (auto& definition : measure.p1LongNotes[column]) {
                firstMeasure.p1LongNotes[column].push_back(
                  std::move(definition));
            }
        }
        for (std::size_t column = 0; column < measure.p2LongNotes.size();
             ++column) {
            for (auto& definition : measure.p2LongNotes[column]) {
                firstMeasure.p2LongNotes[column].push_back(
                  std::move(definition));
            }
        }
        for (std::size_t column = 0; column < measure.p1Landmines.size();
             ++column) {
            for (auto& definition : measure.p1Landmines[column]) {
                firstMeasure.p1Landmines[column].push_back(
                  std::move(definition));
            }
        }
        for (std::size_t column = 0; column < measure.p2Landmines.size();
             ++column) {
            for (auto& definition : measure.p2Landmines[column]) {
                firstMeasure.p2Landmines[column].push_back(
                  std::move(definition));
            }
        }
        for (auto& definition : measure.bgaBase) {
            firstMeasure.bgaBase.push_back(std::move(definition));
        }
        for (auto& definition : measure.bgaPoor) {
            firstMeasure.bgaPoor.push_back(std::move(definition));
        }
        for (auto& definition : measure.bgaLayer) {
            firstMeasure.bgaLayer.push_back(std::move(definition));
        }
        for (auto& definition : measure.bgaLayer2) {
            firstMeasure.bgaLayer2.push_back(std::move(definition));
        }
        for (auto& definition : measure.bgmNotes) {
            firstMeasure.bgmNotes.push_back(std::move(definition));
        }
        for (auto& bpm : measure.bpmChanges) {
            firstMeasure.bpmChanges.push_back(std::move(bpm));
        }
        for (auto& exBpm : measure.exBpmChanges) {
            firstMeasure.exBpmChanges.push_back(std::move(exBpm));
        }
        for (auto& stop : measure.stops) {
            firstMeasure.stops.push_back(std::move(stop));
        }
        for (auto& scroll : measure.scrolls) {
            firstMeasure.scrolls.push_back(std::move(scroll));
        }
        appendMoved(firstMeasure.speeds, measure.speeds);
        if (measure.meter.has_value()) {
            firstMeasure.meter = measure.meter;
        }
    }
}
