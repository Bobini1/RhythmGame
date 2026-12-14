//
// Created by bobini on 23.06.23.
//

#ifndef RHYTHMGAME_BMSPOINTS_H
#define RHYTHMGAME_BMSPOINTS_H
#include <QObject>
#include "Judgement.h"
namespace gameplay {
class BmsPoints
{
    Q_GADGET
    Q_PROPERTY(double value READ getValue CONSTANT)
    Q_PROPERTY(Judgement judgement READ getJudgement CONSTANT)
    Q_PROPERTY(int64_t deviation READ getDeviation CONSTANT)
    double value;
    Judgement judgement;
    int64_t deviation;

  public:
    BmsPoints(double valueArg,
              Judgement initialJudgement,
              int64_t initialDeviation);
    BmsPoints() = default;
    auto getValue() const -> double;
    auto getJudgement() const -> Judgement;
    auto getDeviation() const -> int64_t;

    friend auto operator<<(QDataStream& stream, const BmsPoints& points)
      -> QDataStream&;
    friend auto operator>>(QDataStream& stream, BmsPoints& points)
      -> QDataStream&;
    auto operator==(const BmsPoints& other) const -> bool;
};
QDataStream&
operator<<(QDataStream& stream, const BmsPoints& points);
QDataStream&
operator>>(QDataStream& stream, BmsPoints& points);
} // namespace gameplay

Q_DECLARE_METATYPE(gameplay::BmsPoints)

#endif // RHYTHMGAME_BMSPOINTS_H
