//
// Created by bobini on 23.06.23.
//

#ifndef RHYTHMGAME_TIMEPOINT_H
#define RHYTHMGAME_TIMEPOINT_H

#include <chrono>
namespace gameplay {

using TimePoint = std::chrono::time_point<std::chrono::steady_clock>;

} // namespace gameplay

#endif // RHYTHMGAME_TIMEPOINT_H
