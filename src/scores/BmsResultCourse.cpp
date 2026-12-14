//
// Created by PC on 17/07/2025.
//

#include "BmsResultCourse.h"
#include "BmsScore.h"

#include "library/Tables.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <stdexcept>
#include <tuple>
auto
scores::BmsResultCourse::load(const DTO& dto, const QList<BmsResult*>& results)
  -> std::unique_ptr<BmsResultCourse>
{
    auto constraints =
      QString::fromStdString(dto.constraints).split(' ', Qt::SkipEmptyParts);
    auto result =
      std::make_unique<BmsResultCourse>(QString::fromStdString(dto.guid),
                                        QString::fromStdString(dto.identifier),
                                        results,
                                        QString::fromStdString(dto.clearType),
                                        dto.maxCombo,
                                        std::move(constraints),
                                        dto.gameVersion);
    result->unixTimestamp = dto.unixTimestamp;
    return result;
}
void
scores::BmsResultCourse::save(db::SqliteCppDb& db) const
{
    if (guid.isEmpty()) {
        return;
    }
    if (!isComplete()) {
        throw std::runtime_error(
          "Cannot save a course result with missing stages");
    }
    auto statement = db.createStatement(
      "INSERT OR IGNORE INTO score_course "
      "(guid, identifier, score_guids, clear_type, max_combo, constraints, "
      "unix_timestamp, game_version) "
      "VALUES (?, ?, ?, ?, ?, ?, ?, ?)");
    statement.bind(1, guid.toStdString());
    statement.bind(2, identifier.toStdString());
    QStringList scoreGuids;
    for (const auto* result : results) {
        scoreGuids.append((result != nullptr) ? result->getGuid() : QString{});
    }
    statement.bind(3, scoreGuids.join(' ').toStdString());
    statement.bind(4, clearType.toStdString());
    statement.bind(5, maxCombo);
    statement.bind(6, constraints.join(' ').toStdString());
    statement.bind(7, getUnixTimestamp());
    statement.bind(8, static_cast<int64_t>(gameVersion));
    statement.execute();
}
scores::BmsResultCourse::BmsResultCourse(
  QString initialGuid,
  QString initialIdentifier,
  const QList<BmsResult*>& initialResults,
  QString initialClearType,
  int initialMaxCombo,
  QStringList initialConstraints,
  uint64_t initialGameVersion,
  QObject* parent)
  : QObject(parent)
  , identifier(std::move(initialIdentifier))
  , clearType(std::move(initialClearType))
  , guid(std::move(initialGuid))
  , maxCombo(initialMaxCombo)
  , constraints(std::move(initialConstraints))
  , gameVersion(initialGameVersion)
{
    for (auto* result : initialResults) {
        auto copy = (result != nullptr) ? result->clone() : nullptr;
        if (copy) {
            copy->setParent(this);
        }
        this->results.append(copy.release());
    }
    if (!initialResults.isEmpty() && (initialResults.last() != nullptr)) {
        unixTimestamp = initialResults.last()->getUnixTimestamp();
    }
}

namespace {
auto
stageResults(const QList<scores::BmsScore*>& scores)
  -> QList<scores::BmsResult*>
{
    QList<scores::BmsResult*> results;
    for (auto* score : scores) {
        results.append((score != nullptr) ? score->getResult() : nullptr);
    }
    return results;
}
}

scores::BmsResultCourse::BmsResultCourse(QString initialGuid,
                                         QString initialIdentifier,
                                         const QList<BmsScore*>& scores,
                                         QString initialClearType,
                                         int initialMaxCombo,
                                         QStringList initialConstraints,
                                         uint64_t initialGameVersion,
                                         QObject* parent)
  : BmsResultCourse(std::move(initialGuid),
                    std::move(initialIdentifier),
                    stageResults(scores),
                    std::move(initialClearType),
                    initialMaxCombo,
                    std::move(initialConstraints),
                    initialGameVersion,
                    parent)
{
}

bool
scores::BmsResultCourse::updateFrom(const BmsResultCourse& other)
{
    Q_ASSERT(guid == other.guid);
    const auto fields = [](auto& value) {
        return std::tie(value.identifier,
                        value.clearType,
                        value.randomSequence,
                        value.maxCombo,
                        value.constraints,
                        value.gameVersion,
                        value.unixTimestamp);
    };
    bool updated = fields(*this) != fields(other);
    fields(*this) = fields(other);
    QList<BmsResult*> stages;
    for (auto* stage : other.results) {
        if (stage == nullptr) {
            stages.append(nullptr);
            continue;
        }
        auto* existing = results.value(stages.size());
        if ((existing != nullptr) && existing->getGuid() == stage->getGuid()) {
            updated = existing->updateFrom(*stage) || updated;
        } else {
            auto copy = stage->clone();
            copy->setParent(this);
            existing = copy.release();
        }
        stages.append(existing);
    }
    updated = stages != results || updated;
    results = std::move(stages);
    if (updated) {
        emit changed();
    }
    return updated;
}

auto
scores::BmsResultCourse::clone() const -> std::unique_ptr<BmsResultCourse>
{
    auto copy = std::make_unique<BmsResultCourse>(
      guid, identifier, results, clearType, maxCombo, constraints, gameVersion);
    copy->unixTimestamp = unixTimestamp;
    return copy;
}

bool
scores::BmsResultCourse::isComplete() const
{
    return !results.isEmpty() && std::ranges::all_of(results, [](auto* result) {
        return result != nullptr;
    });
}

bool
scores::BmsResultCourse::isReplayAvailable() const
{
    return isComplete() && std::ranges::all_of(results, [](auto* result) {
               return result->isReplayAvailable();
           });
}

bool
scores::BmsResultCourse::isImported() const
{
    return std::ranges::any_of(
      results, [](auto* result) { return result && result->isImported(); });
}

auto
scores::BmsResultCourse::getMaxPoints() const -> double
{
    return std::accumulate(results.begin(),
                           results.end(),
                           0.0,
                           [](double sum, const BmsResult* result) {
                               return sum +
                                      (result ? result->getMaxPoints() : 0);
                           });
}
auto
scores::BmsResultCourse::getMaxHits() const -> int
{
    return std::accumulate(
      results.begin(), results.end(), 0, [](int sum, const BmsResult* result) {
          return sum + (result ? result->getMaxHits() : 0);
      });
}
auto
scores::BmsResultCourse::getNormalNoteCount() const -> int
{
    return std::accumulate(
      results.begin(), results.end(), 0, [](int sum, const BmsResult* result) {
          return sum + (result ? result->getNormalNoteCount() : 0);
      });
}

auto
scores::BmsResultCourse::getScratchCount() const -> int
{
    return std::accumulate(
      results.begin(), results.end(), 0, [](int sum, const BmsResult* result) {
          return sum + (result ? result->getScratchCount() : 0);
      });
}

auto
scores::BmsResultCourse::getLnCount() const -> int
{
    return std::accumulate(
      results.begin(), results.end(), 0, [](int sum, const BmsResult* result) {
          return sum + (result ? result->getLnCount() : 0);
      });
}
auto
scores::BmsResultCourse::getBssCount() const -> int
{
    return std::accumulate(
      results.begin(), results.end(), 0, [](int sum, const BmsResult* result) {
          return sum + (result ? result->getBssCount() : 0);
      });
}
auto
scores::BmsResultCourse::getMineCount() const -> int
{
    return std::accumulate(
      results.begin(), results.end(), 0, [](int sum, const BmsResult* result) {
          return sum + (result ? result->getMineCount() : 0);
      });
}
auto
scores::BmsResultCourse::getPoints() const -> double
{
    return std::accumulate(results.begin(),
                           results.end(),
                           0.0,
                           [](double sum, const BmsResult* result) {
                               return sum + (result ? result->getPoints() : 0);
                           });
}
auto
scores::BmsResultCourse::getMaxCombo() const -> int
{
    return maxCombo;
}
auto
scores::BmsResultCourse::getJudgementCounts() const -> QList<int>
{
    QList<int> counts(
      static_cast<qsizetype>(magic_enum::enum_count<gameplay::Judgement>()), 0);
    for (const auto* result : results) {
        if (result == nullptr) {
            continue;
        }
        const auto& scoreCounts = result->getJudgementCounts();
        for (int i = 0; i < counts.size(); ++i) {
            counts[i] += scoreCounts[i];
        }
    }
    return counts;
}

auto
scores::BmsResultCourse::getMineHits() const -> int
{
    return std::accumulate(
      results.begin(), results.end(), 0, [](int sum, const BmsResult* result) {
          return sum + (result ? result->getMineHits() : 0);
      });
}
auto
scores::BmsResultCourse::getClearType() const -> const QString&
{
    return clearType;
}
auto
scores::BmsResultCourse::getRandomSequence() -> QList<qint64>
{
    auto seq = QList<qint64>{};
    for (const auto* result : results) {
        if (result == nullptr) {
            continue;
        }
        const auto& scoreSeq = result->getRandomSequence();
        seq.append(scoreSeq);
    }
    return seq;
}
auto
scores::BmsResultCourse::getUnixTimestamp() const -> int64_t
{
    return unixTimestamp;
}
auto
scores::BmsResultCourse::getGuid() const -> QString
{
    return guid;
}
auto
scores::BmsResultCourse::getSha256() const -> QString
{
    QString sha256;
    for (const auto* result : results) {
        if (result == nullptr) {
            continue;
        }
        if (!sha256.isEmpty()) {
            sha256 += ' ';
        }
        sha256 += result->getSha256();
    }
    return sha256;
}
auto
scores::BmsResultCourse::getMd5() const -> QString
{
    QString md5;
    for (const auto* result : results) {
        if (result == nullptr) {
            continue;
        }
        if (!md5.isEmpty()) {
            md5 += ' ';
        }
        md5 += result->getMd5();
    }
    return md5;
}
auto
scores::BmsResultCourse::getNoteOrderAlgorithm() const
  -> profiles::NoteOrderAlgorithm
{
    return (results.isEmpty() || (results.first() == nullptr))
             ? profiles::NoteOrderAlgorithm::Normal
             : results.first()->getNoteOrderAlgorithm();
}

auto
scores::BmsResultCourse::getNoteOrderAlgorithmP2() const
  -> profiles::NoteOrderAlgorithm
{
    return (results.isEmpty() || (results.first() == nullptr))
             ? profiles::NoteOrderAlgorithm::Normal
             : results.first()->getNoteOrderAlgorithmP2();
}
auto
scores::BmsResultCourse::getGameVersion() const -> uint64_t
{
    return gameVersion;
}
auto
scores::BmsResultCourse::getResults() const -> const QList<BmsResult*>&
{
    return results;
}
auto
scores::BmsResultCourse::getConstraints() const -> QStringList
{
    return constraints;
}
auto
scores::BmsResultCourse::getTrophies() const -> QVariantList
{
    QVariantList trophyList;
    for (const auto& trophy : trophies) {
        trophyList.append(QVariant::fromValue(trophy));
    }
    return trophyList;
}
auto
scores::BmsResultCourse::getIdentifier() const -> QString
{
    return identifier;
}
auto
scores::BmsResultCourse::getDpOptions() const -> profiles::DpOptions
{
    return (results.isEmpty() || (results.first() == nullptr))
             ? profiles::DpOptions::Off
             : results.first()->getDpOptions();
}
auto
scores::BmsResultCourse::getLength() const -> int64_t
{
    return std::accumulate(results.begin(),
                           results.end(),
                           0LL,
                           [](int64_t sum, const BmsResult* result) {
                               return sum + (result ? result->getLength() : 0);
                           });
}
auto
scores::BmsResultCourse::getKeymode() const -> charts::ChartData::Keymode
{
    return (results.isEmpty() || (results.first() == nullptr))
             ? charts::ChartData::Keymode::K7
             : static_cast<charts::ChartData::Keymode>(
                 results.first()->getKeymode());
}
