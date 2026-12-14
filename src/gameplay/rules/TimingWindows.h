//
// Created by bobini on 10.09.23.
//

#ifndef RHYTHMGAME_TIMINGWINDOWS_H
#define RHYTHMGAME_TIMINGWINDOWS_H
#include <chrono>
#include <boost/icl/split_interval_map.hpp>
#include "gameplay/Judgement.h"
namespace gameplay::rules {
using TimingWindows =
  boost::icl::split_interval_map<std::chrono::nanoseconds, Judgement>;
} // namespace gameplay::rules

#endif // RHYTHMGAME_TIMINGWINDOWS_H
