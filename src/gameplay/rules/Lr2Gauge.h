//
// Created by bobini on 10.09.23.
//

#ifndef RHYTHMGAME_LR2GAUGE_H
#define RHYTHMGAME_LR2GAUGE_H

#include "BmsGauge.h"
#include "TimingWindows.h"

#include <QObject>
#include <functional>
namespace gameplay::rules {
class Lr2Gauge : public BmsGauge
{
    bool permanentDeath;
    std::function<double(double, Judgement)> judgementValueFactory;

  public:
    explicit Lr2Gauge(
      QString gaugeName,
      double newGaugeMax,
      double initialValue,
      double newThreshold,
      bool initialPermanentDeath,
      bool newCourseGauge,
      std::function<double(double, Judgement)> initialJudgementValueFactory,
      QObject* parent = nullptr);
    void addHit(std::chrono::nanoseconds offsetFromStart,
                std::chrono::nanoseconds hitOffset,
                Judgement judgement) override;
    void addMineHit(std::chrono::nanoseconds offsetFromStart,
                    double penalty) override;

    static auto getPopnGauges(double total,
                              int noteCount,
                              const QHash<QString, double>* course = nullptr)
      -> std::vector<std::unique_ptr<BmsGauge>>;
    static auto getGauges(double total, int noteCount)
      -> std::vector<std::unique_ptr<BmsGauge>>;

    static auto getDanGauges(const QHash<QString, double>& initialValues)
      -> std::vector<std::unique_ptr<BmsGauge>>;
};

} // namespace gameplay::rules

#endif // RHYTHMGAME_LR2GAUGE_H
