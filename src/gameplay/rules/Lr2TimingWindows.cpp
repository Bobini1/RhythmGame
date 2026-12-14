//
// Created by bobini on 10.09.23.
//

#include "Lr2TimingWindows.h"
namespace gameplay::rules::lr2_timing_windows {
using namespace std::chrono_literals;

auto
judgeEasy() -> TimingWindows
{
    using Nanos = boost::icl::interval<std::chrono::nanoseconds>;
    static auto map = [] {
        auto localMap = TimingWindows{};
        localMap.set({ Nanos::open(-1000ms, 0ms), Judgement::EmptyPoor });
        localMap.set({ Nanos::closed(-200ms, +200ms), Judgement::Bad });
        localMap.set({ Nanos::closed(-120ms, +120ms), Judgement::Good });
        localMap.set({ Nanos::closed(-60ms, +60ms), Judgement::Great });
        localMap.set({ Nanos::closed(-21ms, +21ms), Judgement::Perfect });
        return localMap;
    }();
    return map;
}

auto
judgeNormal() -> TimingWindows
{
    using Nanos = boost::icl::interval<std::chrono::nanoseconds>;
    static auto map = [] {
        auto localMap = TimingWindows{};
        localMap.set({ Nanos::open(-1000ms, 0ms), Judgement::EmptyPoor });
        localMap.set({ Nanos::closed(-200ms, +200ms), Judgement::Bad });
        localMap.set({ Nanos::closed(-100ms, +100ms), Judgement::Good });
        localMap.set({ Nanos::closed(-40ms, +40ms), Judgement::Great });
        localMap.set({ Nanos::closed(-18ms, +18ms), Judgement::Perfect });
        return localMap;
    }();
    return map;
}

auto
judgeHard() -> TimingWindows
{
    using Nanos = boost::icl::interval<std::chrono::nanoseconds>;
    static auto map = [] {
        auto localMap = TimingWindows{};
        localMap.set({ Nanos::open(-1000ms, 0ms), Judgement::EmptyPoor });
        localMap.set({ Nanos::closed(-200ms, +200ms), Judgement::Bad });
        localMap.set({ Nanos::closed(-60ms, +60ms), Judgement::Good });
        localMap.set({ Nanos::closed(-30ms, +30ms), Judgement::Great });
        localMap.set({ Nanos::closed(-15ms, +15ms), Judgement::Perfect });
        return localMap;
    }();
    return map;
}

auto
judgeVeryHard() -> TimingWindows
{
    using Nanos = boost::icl::interval<std::chrono::nanoseconds>;
    static auto map = [] {
        auto localMap = TimingWindows{};
        localMap.set({ Nanos::open(-1000ms, 0ms), Judgement::EmptyPoor });
        localMap.set({ Nanos::closed(-200ms, +200ms), Judgement::Bad });
        localMap.set({ Nanos::closed(-40ms, +40ms), Judgement::Good });
        localMap.set({ Nanos::closed(-24ms, +24ms), Judgement::Great });
        localMap.set({ Nanos::closed(-8ms, +8ms), Judgement::Perfect });
        return localMap;
    }();
    return map;
}
auto
getTimingWindows(BmsRank type) -> TimingWindows
{
    switch (type) {
        case BmsRank::Easy:
            return judgeEasy();
        case BmsRank::Normal:
            return judgeNormal();
        case BmsRank::Hard:
            return judgeHard();
        case BmsRank::VeryHard:
            return judgeVeryHard();
    }
    throw std::invalid_argument("Invalid rank");
}

} // namespace gameplay::rules::lr2_timing_windows
