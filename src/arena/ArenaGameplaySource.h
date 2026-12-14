#pragma once

#include "ArenaTypes.h"

#include <QObject>
#include <QString>

#include <expected>

namespace scores {
class BmsScore;
} // namespace scores
namespace gameplay {
class ChartRunner;
} // namespace gameplay

namespace arena {

enum class ArenaGameplayCaptureFailure
{
    NoRunner,
    WrongScore,
    InvalidNumber,
    UnsupportedGauge,
    InvalidResult,
};

class ArenaGameplaySource : public QObject
{
    Q_OBJECT

  public:
    using QObject::QObject;
    ~ArenaGameplaySource() override = default;

    virtual auto attach(gameplay::ChartRunner* runner)
      -> std::expected<QString, ArenaGameplayCaptureFailure> = 0;
    virtual void detach() = 0;
    [[nodiscard]] virtual auto sample(quint32 sequence) const
      -> std::expected<TelemetrySnapshot, ArenaGameplayCaptureFailure> = 0;
    [[nodiscard]] virtual auto captureFinal(scores::BmsScore* score)
      const -> std::expected<FinalResult, ArenaGameplayCaptureFailure> = 0;
};

} // namespace arena
