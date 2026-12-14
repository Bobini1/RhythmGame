//
// Created by bobini on 10.09.23.
//

#include "Lr2Gauge.h"

#include <utility>
void
gameplay::rules::Lr2Gauge::addHit(std::chrono::nanoseconds offsetFromStart,
                                  std::chrono::nanoseconds hitOffset,
                                  Judgement judgement)
{
    auto currentGauge = getGauge();
    if (permanentDeath && currentGauge == 0.0) {
        return;
    }
    const auto judgementValue = judgementValueFactory(currentGauge, judgement);
    const auto minVal = permanentDeath ? 0.0 : 2.0;
    auto newGauge =
      std::clamp(currentGauge + judgementValue, minVal, getGaugeMax());
    if (permanentDeath && newGauge < getThreshold()) {
        newGauge = 0.0;
    }
    if (newGauge != currentGauge) {
        addGaugeHistoryEntry({ offsetFromStart.count(), newGauge });
    }
}
gameplay::rules::Lr2Gauge::Lr2Gauge(
  QString gaugeName,
  double gaugeMax,
  double initialValue,
  double threshold,
  bool permanentDeath,
  bool courseGauge,
  std::function<double(double, Judgement)> judgementValueFactory,
  QObject* parent)
  : BmsGauge(std::move(gaugeName),
             gaugeMax,
             initialValue,
             threshold,
             courseGauge,
             parent)
  , permanentDeath(permanentDeath)
  , judgementValueFactory(std::move(judgementValueFactory))
{
}
auto
gameplay::rules::Lr2Gauge::getPopnGauges(double total,
                                         int noteCount,
                                         const QHash<QString, double>* course)
  -> std::vector<std::unique_ptr<BmsGauge>>
{
    std::vector<std::unique_ptr<BmsGauge>> gauges;
    const auto add = [&](QString name,
                         int border,
                         double perfect,
                         double great,
                         double good,
                         double bad,
                         double poor,
                         int step = 0) {
        gauges.push_back(std::make_unique<Lr2Gauge>(
          name,
          border ? 120 : 100,
          course   ? course->value(name, 100)
          : border ? 30
                   : 100,
          border,
          border == 0,
          course != nullptr,
          [=](double value, Judgement j) {
              const auto damageScale =
                step && value < 5 * step
                  ? 0.4 + 0.1 * static_cast<int>(value / step)
                  : 1.0;
              switch (j) {
                  case Judgement::Perfect:
                      return perfect;
                  case Judgement::Great:
                      return great;
                  case Judgement::Good:
                      return good;
                  case Judgement::Bad:
                      return bad * damageScale;
                  case Judgement::Poor:
                  case Judgement::EmptyPoor:
                      return poor * damageScale;
                  default:
                      return 0.0;
              }
          }));
    };
    if (course) {
        add("EXHARDDAN", 0, .15, .06, 0, -5, -10);
        add("EXDAN", 0, .15, .12, .03, -3, -6);
        add("DAN", 0, .15, .12, .06, -1.5, -3, 5);
    } else {
        auto gain = total / std::max(1, noteCount);
        auto hardGain =
          std::clamp((2 * total - 320) / std::max(1, noteCount), 0.0, 0.15);
        add("FC", 0, .15, .06, 0, -100, -100);
        add("EXHARD", 0, hardGain, .4 * hardGain, 0, -10, -15);
        add("HARD", 0, hardGain, .8 * hardGain, .2 * hardGain, -5, -10, 10);
        add("NORMAL", 85, gain, gain, gain * .5, -2, -6);
        add("EASY", 85, gain, gain, gain * .5, -1, -3);
        add("AEASY", 65, gain, gain, gain * .5, -1, -2);
    }
    return gauges;
}
auto
gameplay::rules::Lr2Gauge::getGauges(double total, int noteCount)
  -> std::vector<std::unique_ptr<BmsGauge>>
{
    auto totalRatio = total / noteCount;

    auto gauges = std::vector<std::unique_ptr<BmsGauge>>();
    auto fcGauge = std::make_unique<Lr2Gauge>(
      "FC",
      100,
      100,
      2,
      true,
      false,
      [](double currentGauge, Judgement judgement) {
          switch (judgement) {
              case Judgement::Perfect:
              case Judgement::Great:
              case Judgement::Good:
              case Judgement::EmptyPoor:
              case Judgement::MineAvoided:
              case Judgement::LnBeginHit:
                  return 0.0;
              default:
                  return -std::numeric_limits<double>::infinity();
          }
      });
    gauges.push_back(std::move(fcGauge));

    auto exhardGauge = std::make_unique<Lr2Gauge>(
      "EXHARD",
      100,
      100,
      0,
      true,
      false,
      [](double currentGauge, Judgement judgement) {
          switch (judgement) {
              case Judgement::Perfect:
                  return 0.1;
              case Judgement::Great:
                  return 0.1;
              case Judgement::Good:
                  return 0.05;
              case Judgement::Bad:
                  return (currentGauge > 32) ? -12.0 : -7.2;
              case Judgement::Poor:
                  return (currentGauge > 32) ? -20.0 : -12.0;
              case Judgement::EmptyPoor:
                  return (currentGauge > 32) ? -2.0 : -1.2;
              default:
                  return 0.0;
          }
      });
    gauges.push_back(std::move(exhardGauge));

    auto hardGauge = std::make_unique<Lr2Gauge>(
      "HARD",
      100,
      100,
      2,
      true,
      false,
      [](double currentGauge, Judgement judgement) {
          switch (judgement) {
              case Judgement::Perfect:
                  return 0.1;
              case Judgement::Great:
                  return 0.1;
              case Judgement::Good:
                  return 0.05;
              case Judgement::Bad:
                  return (currentGauge > 32) ? -6.0 : -3.6;
              case Judgement::Poor:
                  return (currentGauge > 32) ? -10.0 : -6.0;
              case Judgement::EmptyPoor:
                  return (currentGauge > 32) ? -2.0 : -1.2;
              default:
                  return 0.0;
          }
      });
    gauges.push_back(std::move(hardGauge));

    auto normalGauge = std::make_unique<Lr2Gauge>(
      "NORMAL",
      100,
      20,
      80,
      false,
      false,
      [totalRatio](double currentGauge, Judgement judgement) {
          switch (judgement) {
              case Judgement::Perfect:
                  return totalRatio;
              case Judgement::Great:
                  return totalRatio;
              case Judgement::Good:
                  return totalRatio * 0.5;
              case Judgement::Bad:
                  return -4.0;
              case Judgement::Poor:
                  return -6.0;
              case Judgement::EmptyPoor:
                  return -2.0;
              case Judgement::LnBeginHit:
                  return 0.0;
          }
          throw std::runtime_error("Invalid judgement");
      });
    gauges.push_back(std::move(normalGauge));

    auto easyGauge = std::make_unique<Lr2Gauge>(
      "EASY",
      100,
      20,
      80,
      false,
      false,
      [totalRatio](double currentGauge, Judgement judgement) {
          switch (judgement) {
              case Judgement::Perfect:
                  return totalRatio * 1.2;
              case Judgement::Great:
                  return totalRatio * 1.2;
              case Judgement::Good:
                  return totalRatio * 0.6;
              case Judgement::Bad:
                  return -3.2;
              case Judgement::Poor:
                  return -4.8;
              case Judgement::EmptyPoor:
                  return -1.6;
              case Judgement::LnBeginHit:
                  return 0.0;
          }
          throw std::runtime_error("Invalid judgement");
      });
    gauges.push_back(std::move(easyGauge));

    auto aeasyGauge = std::make_unique<Lr2Gauge>(
      "AEASY",
      100,
      20,
      60,
      false,
      false,
      [totalRatio](double currentGauge, Judgement judgement) {
          switch (judgement) {
              case Judgement::Perfect:
                  return totalRatio * 1.2;
              case Judgement::Great:
                  return totalRatio * 1.2;
              case Judgement::Good:
                  return totalRatio * 0.6;
              case Judgement::Bad:
                  return -3.2;
              case Judgement::Poor:
                  return -4.8;
              case Judgement::EmptyPoor:
                  return -1.6;
              case Judgement::LnBeginHit:
                  return 0.0;
          }
          throw std::runtime_error("Invalid judgement");
      });
    gauges.push_back(std::move(aeasyGauge));

    return gauges;
}
auto
gameplay::rules::Lr2Gauge::getDanGauges(
  const QHash<QString, double>& initialValues)
  -> std::vector<std::unique_ptr<BmsGauge>>
{
    auto gauges = std::vector<std::unique_ptr<BmsGauge>>{};

    auto exhardDanGauge =
      std::make_unique<Lr2Gauge>("EXHARDDAN",
                                 100,
                                 initialValues.value("EXHARDDAN", 100),
                                 0,
                                 true,
                                 true,
                                 [](double currentGauge, Judgement judgement) {
                                     switch (judgement) {
                                         case Judgement::Perfect:
                                             return 0.15;
                                         case Judgement::Great:
                                             return 0.08;
                                         case Judgement::Good:
                                             return 0.0;
                                         case Judgement::Bad:
                                             return -5.0;
                                         case Judgement::Poor:
                                             return -10.0;
                                         case Judgement::EmptyPoor:
                                             return -5.0;
                                         default:
                                             return 0.0;
                                     }
                                 });
    gauges.push_back(std::move(exhardDanGauge));

    auto exdanGauge =
      std::make_unique<Lr2Gauge>("EXDAN",
                                 100,
                                 initialValues.value("EXDAN", 100),
                                 0,
                                 true,
                                 true,
                                 [](double currentGauge, Judgement judgement) {
                                     switch (judgement) {
                                         case Judgement::Perfect:
                                             return 0.15;
                                         case Judgement::Great:
                                             return 0.06;
                                         case Judgement::Good:
                                             return 0.0;
                                         case Judgement::Bad:
                                             return -3.0;
                                         case Judgement::Poor:
                                             return -5.0;
                                         case Judgement::EmptyPoor:
                                             return -3.0;
                                         default:
                                             return 0.0;
                                     }
                                 });
    gauges.push_back(std::move(exdanGauge));

    auto danGauge = std::make_unique<Lr2Gauge>(
      "DAN",
      100,
      initialValues.value("DAN", 100),
      2,
      true,
      true,
      [](double currentGauge, Judgement judgement) {
          switch (judgement) {
              case Judgement::Perfect:
                  return 0.1;
              case Judgement::Great:
                  return 0.1;
              case Judgement::Good:
                  return 0.05;
              case Judgement::Bad:
                  return (currentGauge > 32) ? -2.0 : -1.2;
              case Judgement::Poor:
                  return (currentGauge > 32) ? -3.0 : -1.8;
              case Judgement::EmptyPoor:
                  return (currentGauge > 32) ? -2.0 : -1.2;
              default:
                  return 0.0;
          }
      });
    gauges.push_back(std::move(danGauge));

    return gauges;
}
void
gameplay::rules::Lr2Gauge::addMineHit(std::chrono::nanoseconds offsetFromStart,
                                      double penalty)
{
    auto currentGauge = getGauge();
    if (permanentDeath &&
        (currentGauge == 0 || currentGauge < getThreshold())) {
        return;
    }
    auto newGauge = std::clamp(
      currentGauge + penalty * 100, permanentDeath ? 0.0 : 2.0, getGaugeMax());
    if (newGauge != currentGauge) {
        addGaugeHistoryEntry({ offsetFromStart.count(), newGauge });
    }
}
