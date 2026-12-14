//
// Created by PC on 12/04/2026.
//

#include "TimingWindowsFromHash.h"

#include <magic_enum/magic_enum.hpp>

namespace gameplay::rules {

auto
timingWindowsFromHash(
  const QHash<gameplay::Judgement, QPair<qint64, qint64>>& hash)
  -> gameplay::rules::TimingWindows
{
    using Nanos = boost::icl::interval<std::chrono::nanoseconds>;
    auto map = gameplay::rules::TimingWindows{};
    for (auto j = static_cast<int>(gameplay::Judgement::EmptyPoor);
         j <= static_cast<int>(gameplay::Judgement::Perfect);
         j++) {
        const auto judgement = static_cast<gameplay::Judgement>(j);
        const auto p = hash.value(judgement);
        const auto early = p.first;
        const auto late = p.second;
        map.set({ Nanos::closed(std::chrono::nanoseconds(early),
                                std::chrono::nanoseconds(late)),
                  judgement });
    }
    return map;
}
} // namespace gameplay::rules