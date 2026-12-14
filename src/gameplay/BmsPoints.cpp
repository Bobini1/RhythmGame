//
// Created by bobini on 23.06.23.
//

#include <magic_enum/magic_enum.hpp>
#include "BmsPoints.h"
gameplay::BmsPoints::BmsPoints(double value,
                                     gameplay::Judgement judgement,
                                     int64_t deviation)
  : value(value)
  , judgement(judgement)
  , deviation(deviation)
{
}
auto
gameplay::BmsPoints::getValue() const -> double
{
    return value;
}
auto
gameplay::BmsPoints::getJudgement() const -> gameplay::Judgement
{
    return judgement;
}
auto
gameplay::BmsPoints::getDeviation() const -> int64_t
{
    return deviation;
}
auto
gameplay::BmsPoints::operator==(const BmsPoints& other) const -> bool
{
    return value == other.value && judgement == other.judgement &&
           deviation == other.deviation;
}
auto
gameplay::operator<<(QDataStream& stream,
                           const gameplay::BmsPoints& points)
  -> QDataStream&
{
    stream << points.value << points.judgement
           << static_cast<qint64>(points.deviation);
    return stream;
}
auto
gameplay::operator>>(QDataStream& stream, BmsPoints& points)
  -> QDataStream&
{
    qint64 deviation;
    stream >> points.value >> points.judgement >> deviation;
    points.deviation = deviation;
    return stream;
}
