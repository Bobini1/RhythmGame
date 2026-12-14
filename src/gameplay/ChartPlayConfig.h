#ifndef RHYTHMGAME_CHARTPLAYCONFIG_H
#define RHYTHMGAME_CHARTPLAYCONFIG_H

#include "profiles/Vars.h"

#include <QList>

#include <cstdint>
#include <utility>

namespace gameplay {

inline constexpr auto chartRandomizationVersion = 1;

/** Complete deterministic configuration used to load a chart run. */
struct ChartPlayConfig
{
    QList<qint64> randomSequence{};
    profiles::NoteOrderAlgorithm noteOrderP1{
        profiles::NoteOrderAlgorithm::Normal
    };
    profiles::NoteOrderAlgorithm noteOrderP2{
        profiles::NoteOrderAlgorithm::Normal
    };
    profiles::DpOptions dpMode{ profiles::DpOptions::Off };
    std::uint64_t laneSeed{};
    int randomizationVersion{ chartRandomizationVersion };

    [[nodiscard]] auto isSupported() const -> bool
    {
        return randomizationVersion == chartRandomizationVersion;
    }

    bool operator==(const ChartPlayConfig&) const = default;
};

/**
 * Strict cursor used while parsing #RANDOM. The parse is accepted only when
 * every supplied value was consumed and every directive had a supplied value
 * in its declared range.
 */
class ExactRandomSequence
{
    QList<qint64> values;
    qsizetype cursor{};
    bool valid{ true };

  public:
    explicit ExactRandomSequence(QList<qint64> initialValues)
      : values(std::move(initialValues))
    {
    }

    [[nodiscard]] auto next(qint64 upperBound) -> qint64
    {
        if (cursor >= values.size()) {
            valid = false;
            return 1;
        }
        const auto value = values[cursor++];
        if (value < 1 || value > upperBound) {
            valid = false;
            return 1;
        }
        return value;
    }

    [[nodiscard]] auto complete() const -> bool
    {
        return valid && cursor == values.size();
    }
};

} // namespace gameplay

#endif // RHYTHMGAME_CHARTPLAYCONFIG_H
