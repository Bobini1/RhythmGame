//
// Created by bobini on 07.07.2022.
//

#ifndef RHYTHMGAME_BMSCHARTREADER_H
#define RHYTHMGAME_BMSCHARTREADER_H

#include "ParsedBmsChart.h"
#include <array>
#include <functional>
namespace charts {
// Effective GREAT and GOOD window percentages for PMS #RANK 0 through 4.
inline constexpr std::array pmsRanks{ 33, 50, 70, 100, 133 };

auto
readBmsChart(
  std::string_view chart,
  const std::function<ParsedBmsChart::RandomRange(ParsedBmsChart::RandomRange)>&
    randomGenerator) -> ParsedBmsChart;
} // namespace charts
#endif // RHYTHMGAME_BMSCHARTREADER_H
