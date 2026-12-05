//
// Created by bobini on 25.06.23.
//

#include "BmsLiveScore.h"
#include <magic_enum/magic_enum.hpp>
#include <utility>
#include <spdlog/spdlog.h>
#include <QDateTime>

namespace gameplay_logic {
BmsLiveScore::BmsLiveScore(
  int normalNoteCount,
  int scratchCount,
  int lnCount,
  int bssCount,
  int mineCount,
  int maxHits,
  double maxHitValue,
  QList<rules::BmsGauge*> gauges,
  QList<qint64> randomSequence,
  resource_managers::NoteOrderAlgorithm noteOrderAlgorithm,
  resource_managers::NoteOrderAlgorithm noteOrderAlgorithmP2,
  resource_managers::DpOptions dpOptions,
  QList<int> permutation,
  uint64_t seed,
  int64_t length,
  QString sha256,
  QString md5,
  ChartData::Keymode keymode,
  int64_t savedTimestamp,
  QString guid,
  BmsScore::SubmissionState submissionState,
  QObject* parent)
  : QObject(parent)
  , maxHitValue(maxHitValue)
  , maxPoints(maxHitValue * maxHits)
  , mineCount(mineCount)
  , normalNoteCount(normalNoteCount)
  , scratchCount(scratchCount)
  , lnCount(lnCount)
  , bssCount(bssCount)
  , maxHits(maxHits)
  , gauges(std::move(gauges))
  , randomSequence(std::move(randomSequence))
  , noteOrderAlgorithm(noteOrderAlgorithm)
  , noteOrderAlgorithmP2(noteOrderAlgorithmP2)
  , dpOptions(dpOptions)
  , permutation(std::move(permutation))
  , sha256(std::move(sha256))
  , md5(std::move(md5))
  , keymode(keymode)
  , guid(std::move(guid))
  , randomSeed(seed)
  , length(length)
  , savedTimestamp(savedTimestamp)
  , submissionState(submissionState)
{
    for (auto* gauge : this->gauges) {
        gauge->setParent(this);
    }
}
auto
BmsLiveScore::getMaxPoints() const -> double
{
    return maxPoints;
}
auto
BmsLiveScore::getMaxHits() const -> int
{
    return maxHits;
}
auto
BmsLiveScore::getPoints() const -> double
{
    return points;
}
auto
BmsLiveScore::getMaxPointsNow() const -> double
{
    return maxPointsNow;
}
auto
BmsLiveScore::getJudgementCounts() -> JudgementCounts*
{
    return &judgementCounts;
}

auto
BmsLiveScore::getJudgementCounts() const -> const JudgementCounts*
{
    return &judgementCounts;
}

int
BmsLiveScore::judgementCount(int judgement) const
{
    const auto& counts = judgementCounts.getJudgementCounts();
    if (judgement < 0 || judgement >= counts.size()) {
        return 0;
    }
    return counts[judgement];
}

void
BmsLiveScore::sendVisualOnlyTap(HitEvent tap)
{
    emit hit(tap);
}
auto
BmsLiveScore::getCombo() const -> int
{
    return combo;
}
auto
BmsLiveScore::getMaxCombo() const -> int
{
    return maxCombo;
}
auto
BmsLiveScore::getGauges() const -> QList<rules::BmsGauge*>
{
    return gauges;
}
auto
BmsLiveScore::getRandomSequence() const -> const QList<qint64>&
{
    return randomSequence;
}
auto
BmsLiveScore::getNoteOrderAlgorithm() const
  -> resource_managers::NoteOrderAlgorithm
{
    return noteOrderAlgorithm;
}
auto
BmsLiveScore::getNoteOrderAlgorithmP2() const
  -> resource_managers::NoteOrderAlgorithm
{
    return noteOrderAlgorithmP2;
}
auto
BmsLiveScore::getDpOptions() const -> resource_managers::DpOptions
{
    return dpOptions;
}
auto
BmsLiveScore::getPermutation() const -> const QList<int>&
{
    return permutation;
}
auto
BmsLiveScore::getRandomSeed() const -> uint64_t
{
    return randomSeed;
}
auto
BmsLiveScore::getGuid() const -> QString
{
    return guid;
}
auto
BmsLiveScore::getKeymode() const -> ChartData::Keymode
{
    return keymode;
}
void
BmsLiveScore::increaseCombo()
{
    combo++;
    if (combo > maxCombo) {
        maxCombo = combo;
        emit maxComboChanged();
    }
    emit comboChanged();
    emit comboIncreased();
}
void
BmsLiveScore::addHit(const HitEvent& tap)
{
    hits.append(tap);
    if (!tap.getPointsOptional()) {
        if (keymode == ChartData::Keymode::K9 && tap.getNoteRemoved()) {
            maxPointsNow += maxHitValue;
            emit maxPointsNowChanged();
        }
        emit hit(tap);
        return;
    }
    if (auto points = tap.getPointsOptional();
        tap.getNoteRemoved() && points &&
        points->getJudgement() <= Judgement::Perfect) {
        maxPointsNow += maxHitValue;
        if (maxHitValue != 0.0) [[likely]] {
            emit maxPointsNowChanged();
        }
    }
    const auto points = tap.getPointsOptional();
    judgementCounts.addJudgement(points->getJudgement());
    switch (points->getJudgement()) {
        case Judgement::Poor:
            resetCombo();
            this->points += points->getValue();
            if (points->getValue() != 0) {
                emit pointsChanged();
            }
            for (auto* gauge : gauges) {
                gauge->addHit(
                  std::chrono::nanoseconds(tap.getOffsetFromStart()),
                  std::chrono::nanoseconds(points->getDeviation()),
                  Judgement::Poor);
            }
            break;
        case Judgement::MineHit:
            // OpenLR2 includes mines in the POOR total without breaking
            // combo or charging the regular empty-POOR gauge penalty.
            if (keymode != ChartData::Keymode::K9)
                judgementCounts.addJudgement(Judgement::EmptyPoor);
            for (auto* gauge : gauges) {
                gauge->addMineHit(
                  std::chrono::nanoseconds(tap.getOffsetFromStart()),
                  points->getValue());
            }
            ++mineHits;
            emit mineHitsChanged();
            break;
        case Judgement::MineAvoided:
        case Judgement::LnEndSkip:
            break;
        default:
            this->points += points->getValue();
            auto judgement = points->getJudgement();
            for (auto* gauge : gauges) {
                gauge->addHit(
                  std::chrono::nanoseconds(tap.getOffsetFromStart()),
                  std::chrono::nanoseconds(points->getDeviation()),
                  judgement);
            }
            if (points->getValue() != 0.0) {
                emit pointsChanged();
            }
            if (judgement == Judgement::Bad ||
                (keymode == ChartData::Keymode::K9 &&
                 judgement == Judgement::EmptyPoor)) {
                resetCombo();
            } else if (judgement != Judgement::EmptyPoor &&
                       judgement != Judgement::LnBeginHit) {
                increaseCombo();
            }
    }
    emit hit(tap);
}
JudgementCounts::JudgementCounts(QObject* parent)
  : QAbstractListModel(parent)
{
}
auto
JudgementCounts::rowCount(const QModelIndex& parent) const -> int
{
    return judgementCounts.size();
}
QHash<int, QByteArray>
JudgementCounts::roleNames() const
{
    return { { JudgementRole, "judgement" }, { CountRole, "count" } };
}
auto
JudgementCounts::data(const QModelIndex& index, int role) const -> QVariant
{
    if (!index.isValid() || index.row() >= judgementCounts.size()) {
        return {};
    }
    if (role == JudgementRole) {
        return QVariant::fromValue(static_cast<Judgement>(index.row()));
    }
    if (role == CountRole) {
        return judgementCounts[index.row()];
    }

    return {};
}
void
JudgementCounts::addJudgement(Judgement judgement)
{
    auto index = magic_enum::enum_integer(judgement);
    judgementCounts[index]++;
    emit dataChanged(
      createIndex(index, 0), createIndex(index, 0), { CountRole });
}
auto
JudgementCounts::getJudgementCounts() const -> const QList<int>&
{
    return judgementCounts;
}
void
BmsLiveScore::resetCombo()
{
    combo = 0;
    emit comboChanged();
    emit comboDropped();
}
auto
BmsLiveScore::getResult() const -> std::unique_ptr<BmsResult>
{
    auto allCourses = std::ranges::all_of(
      gauges, [](const auto* gauge) { return gauge->isCourseGauge(); });
    auto clearType =
      allCourses ? QStringLiteral("NOPLAY") : QStringLiteral("FAILED");
    for (auto* gauge : gauges) {
        if (gauge->getGauge() > gauge->getThreshold() ||
            (keymode == ChartData::Keymode::K9 && gauge->getGauge() > 0 &&
             gauge->getGauge() == gauge->getThreshold())) {
            if (!gauge->isCourseGauge()) {
                clearType = gauge->getName();
            }
            break;
        }
    }
    const bool comboClear =
      keymode != ChartData::Keymode::K9 ||
      (combo == maxHits && clearType != QStringLiteral("FAILED"));
    if (comboClear && points == maxPoints) {
        clearType = QStringLiteral("MAX");
    } else if (comboClear &&
               judgementCounts.getJudgementCounts()[static_cast<int>(
                 Judgement::Perfect)] +
                   judgementCounts.getJudgementCounts()[static_cast<int>(
                     Judgement::Great)] ==
                 maxHits) {
        clearType = QStringLiteral("PERFECT");
    } else if (comboClear && maxCombo == maxHits) {
        clearType = QStringLiteral("FC");
    }
    auto mineHitsSize = std::ranges::count_if(hits, [](const auto& hit) {
        return hit.getPointsOptional() &&
               hit.getPointsOptional()->getJudgement() == Judgement::MineHit;
    });
    return std::make_unique<BmsResult>(
      maxPoints,
      maxHits,
      normalNoteCount,
      scratchCount,
      lnCount,
      bssCount,
      mineCount,
      clearType,
      judgementCounts.getJudgementCounts(),
      mineHitsSize,
      points,
      maxCombo,
      savedTimestamp ? savedTimestamp : QDateTime::currentSecsSinceEpoch(),
      length,
      randomSequence,
      randomSeed,
      noteOrderAlgorithm,
      noteOrderAlgorithmP2,
      dpOptions,
      keymode,
      guid,
      sha256,
      md5);
}
auto
BmsLiveScore::getReplayData() const -> std::unique_ptr<BmsReplayData>
{
    auto hitsCopy = hits;
    std::ranges::sort(hitsCopy, [](const auto& hit, const auto& hit2) {
        return hit.getOffsetFromStart() < hit2.getOffsetFromStart();
    });
    return std::make_unique<BmsReplayData>(hitsCopy, guid);
}
auto
BmsLiveScore::getGaugeHistory() const -> std::unique_ptr<BmsGaugeHistory>
{
    auto gaugeHistory = QHash<QString, QList<rules::GaugeHistoryEntry>>{};
    auto gaugeInfo = QList<BmsGaugeInfo>{};
    for (const auto* gauge : gauges) {
        gaugeHistory[gauge->getName()] = gauge->getGaugeHistory();
        gaugeInfo.emplace_back(gauge->getGaugeMax(),
                               gauge->getThreshold(),
                               gauge->getName(),
                               gauge->isCourseGauge(),
                               gauge->getGaugeHistory());
    }
    return std::make_unique<BmsGaugeHistory>(std::move(gaugeInfo), guid);
}
void
BmsLiveScore::sendVisualOnlyRelease(const HitEvent& release)
{
    emit hit(release);
}
auto
BmsLiveScore::getMineHits() const -> int
{
    return mineHits;
}
auto
BmsLiveScore::getNormalNoteCount() const -> int
{
    return normalNoteCount;
}
auto
BmsLiveScore::getScratchCount() const -> int
{
    return scratchCount;
}
auto
BmsLiveScore::getLnCount() const -> int
{
    return lnCount;
}
auto
BmsLiveScore::getBssCount() const -> int
{
    return bssCount;
}
auto
BmsLiveScore::getMineCount() const -> int
{
    return mineCount;
}

} // namespace gameplay_logic
