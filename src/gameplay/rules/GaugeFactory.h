//
// Created by PC on 29/09/2024.
//

#ifndef GAUGEFACTORY_H
#define GAUGEFACTORY_H

#include "profiles/Profile.h"
#include "gameplay/rules/BmsGauge.h"

namespace gameplay::rules {

auto
selectGauges(profiles::Profile* profile,
             std::vector<std::unique_ptr<gameplay::rules::BmsGauge>> gauges)
  -> QList<gameplay::rules::BmsGauge*>;

class GaugeFactory
{
  public:
    auto getStandardGauges(profiles::Profile* profile,
                           double total,
                           int noteCount) const
      -> QList<gameplay::rules::BmsGauge*>;
    auto getCourseGauges(profiles::Profile* profile,
                         const QHash<QString, double>& initialValues) const
      -> QList<gameplay::rules::BmsGauge*>;
};

} // namespace gameplay::rules

#endif // GAUGEFACTORY_H
