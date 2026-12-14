//
// Created by PC on 29/09/2024.
//

#include "GaugeFactory.h"
#include <spdlog/spdlog.h>
#include "gameplay/rules/Lr2Gauge.h"

namespace gameplay::rules {
auto
selectGauges(profiles::Profile* profile,
             std::vector<std::unique_ptr<gameplay::rules::BmsGauge>> gauges)
  -> QList<gameplay::rules::BmsGauge*>
{
    const auto* vars = profile->getVars()->getGeneralVars();
    const auto gaugeMode = vars->getGaugeMode();
    const auto selectedGauge = vars->getGaugeType();
    const auto equivalents = QHash<QString, QString>{
        { "DAN", "NORMAL" }, { "EXDAN", "HARD" }, { "EXHARDDAN", "EXHARD" }
    };
    auto selectedIt = std::ranges::find_if(gauges, [&](const auto& elem) {
        return elem->getName() == selectedGauge ||
               equivalents[elem->getName()] == selectedGauge;
    });
    auto bottomIt = gauges.end();
    if (gaugeMode == profiles::GaugeMode::SelectToUnder) {
        const auto bottomGauge = vars->getBottomShiftableGauge();
        bottomIt = std::ranges::find_if(gauges, [&](const auto& elem) {
            return elem->getName() == bottomGauge ||
                   equivalents[elem->getName()] == bottomGauge;
        });
        if (bottomIt != std::ranges::end(gauges) &&
            selectedIt != std::ranges::end(gauges) && bottomIt != selectedIt) {
            if (std::distance(bottomIt, selectedIt) > 0) {
                bottomIt = selectedIt;
            }
        }
        if (bottomIt != std::ranges::end(gauges)) {
            ++bottomIt;
        }
    }
    // invalid gauge selected
    if (selectedIt == std::ranges::end(gauges)) {
        selectedIt = gauges.begin();
    }
    if (gaugeMode == profiles::GaugeMode::Exclusive) {
        return { selectedIt->release() };
    }
    auto ret = QList<gameplay::rules::BmsGauge*>{};
    if (gaugeMode == profiles::GaugeMode::SelectToUnder) {
        std::transform(selectedIt,
                       bottomIt,
                       std::back_insert_iterator(ret),
                       [](auto& elem) { return elem.release(); });
    }
    if (gaugeMode == profiles::GaugeMode::Best) {
        std::ranges::transform(gauges,
                               std::back_insert_iterator(ret),
                               [](auto& elem) { return elem.release(); });
    }
    return ret;
}
auto
GaugeFactory::getStandardGauges(profiles::Profile* profile,
                                double total,
                                int noteCount) const
  -> QList<gameplay::rules::BmsGauge*>
{
    auto gauges = gameplay::rules::Lr2Gauge::getGauges(total, noteCount);
    return selectGauges(profile, std::move(gauges));
}
auto
GaugeFactory::getCourseGauges(profiles::Profile* profile,
                              const QHash<QString, double>& initialValues) const
  -> QList<gameplay::rules::BmsGauge*>
{
    auto gauges = gameplay::rules::Lr2Gauge::getDanGauges(initialValues);
    return selectGauges(profile, std::move(gauges));
}
} // namespace gameplay::rules
