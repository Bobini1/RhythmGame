//
// Created by bobini on 10.09.23.
//

#ifndef RHYTHMGAME_BMSGAUGE_H
#define RHYTHMGAME_BMSGAUGE_H

#include "gameplay/Judgement.h"

#include <QObject>
#include <QVariant>

/**
 * @brief Namespace for logic that affects how the game plays exactly.
 * @details Look here to modify timing windows, judgement values,
 * note hit logic, etc.
 */
namespace gameplay::rules {
class GaugeHistoryEntry
{
    Q_GADGET
    Q_PROPERTY(int64_t offsetFromStart READ getOffsetFromStart CONSTANT)
    Q_PROPERTY(double gauge READ getGauge CONSTANT)
    int64_t offsetFromStart;
    double gauge;

  public:
    GaugeHistoryEntry() = default;
    GaugeHistoryEntry(int64_t initialOffsetFromStart, double initialGauge);
    [[nodiscard]] auto getOffsetFromStart() const -> int64_t;
    [[nodiscard]] auto getGauge() const -> double;

    friend auto operator<<(QDataStream& stream, const GaugeHistoryEntry& entry)
      -> QDataStream&;
    friend auto operator>>(QDataStream& stream, GaugeHistoryEntry& entry)
      -> QDataStream&;
};

class BmsGauge : public QObject
{
    Q_OBJECT

    /**
     * @brief The name of the gauge.
     */
    Q_PROPERTY(QString name READ getName CONSTANT)
    /**
     * @brief Whether the gauge is a course gauge.
     * @details Course gauges are only used in courses and have different
     * behavior. They give NOPLAY clears on the charts that constitute the
     * course.
     */
    Q_PROPERTY(bool courseGauge READ isCourseGauge CONSTANT)
    /**
     * @brief The current value of the gauge.
     */
    Q_PROPERTY(double gauge READ getGauge NOTIFY gaugeChanged)
    /**
     * @brief The maximum possible value of the gauge.
     */
    Q_PROPERTY(double gaugeMax READ getGaugeMax CONSTANT)
    /**
     * @brief The threshold value of the gauge.
     * @details If the gauge is below this value at the end of the song,
     * the player fails.
     */
    Q_PROPERTY(double threshold READ getThreshold CONSTANT)
    /**
     * @brief The history of the gauge.
     * @details A list of entries that record the value of the gauge at the
     * timestamps when it changed.
     */
    Q_PROPERTY(QList<gameplay::rules::GaugeHistoryEntry> gaugeHistory READ
                 getGaugeHistory NOTIFY gaugeChanged)
    QString name;

    double gaugeMax{};
    double threshold = 0;
    QList<GaugeHistoryEntry> gaugeHistory;
    bool courseGauge{};

    BmsGauge() = default;

  public:
    explicit BmsGauge(QString initialName,
                      double initialGaugeMax,
                      double initialValue,
                      double initialThreshold,
                      bool initialCourseGauge,
                      QObject* parent = nullptr);
    auto getGauge() const -> double;
    auto getGaugeMax() const -> double;
    // 0 for hard clear, 80 for normal clear, etc.
    auto getThreshold() const -> double;
    auto getGaugeHistory() const -> const QList<GaugeHistoryEntry>&;
    virtual void addHit(std::chrono::nanoseconds offsetFromStart,
                        std::chrono::nanoseconds hitOffset,
                        Judgement judgement) = 0;
    virtual void addMineHit(std::chrono::nanoseconds offsetFromStart,
                            double penalty) = 0;
    auto getName() const -> QString;
    auto isCourseGauge() const -> bool;

  protected:
    void addGaugeHistoryEntry(GaugeHistoryEntry entry);

  signals:
    void gaugeChanged();
};
} // namespace gameplay::rules

#endif // RHYTHMGAME_BMSGAUGE_H
