#include "Lr2SelectDetailState.h"

#include "scores/BmsScore.h"
#include "scores/BmsScoreCourse.h"
#include "charts/ChartData.h"
#include "gameplay/Judgement.h"

#include <QList>
#include <QObject>
#include <QStringView>
#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace qml::lr2 {
namespace {

constexpr int selectedRevisionLimit = 4096;

QVariant
valueAt(const QVariantList& list, int index)
{
    return index >= 0 && index < list.size() ? list.at(index) : QVariant{};
}

const Lr2SelectScoreSummaryData&
emptyScoreSummaryData()
{
    static const Lr2SelectScoreSummaryData emptySummary;
    return emptySummary;
}

Lr2SelectScoreSummaryCacheKey
scoreSummaryCacheKeyForIdentifier(const QString& identifier,
                                  int scoreGeneration)
{
    return {
        .identifier = identifier,
        .scoreGeneration = scoreGeneration,
    };
}

bool
isValidScoreSummaryCacheKey(const Lr2SelectScoreSummaryCacheKey& cacheKey)
{
    return !cacheKey.identifier.isEmpty();
}

enum class ClearKind
{
    Noplay,
    Failed,
    AssistEasy,
    Easy,
    Normal,
    Hard,
    ExHard,
    FullCombo,
    Perfect,
    Max,
};

ClearKind
clearKindValue(QStringView value)
{
    if (value.isEmpty() || value == QStringLiteral("NOPLAY")) {
        return ClearKind::Noplay;
    }
    if (value == QStringLiteral("FAILED")) {
        return ClearKind::Failed;
    }
    if (value == QStringLiteral("AEASY")) {
        return ClearKind::AssistEasy;
    }
    if (value == QStringLiteral("EASY")) {
        return ClearKind::Easy;
    }
    if (value == QStringLiteral("DAN")) {
        return ClearKind::Normal;
    }
    if (value == QStringLiteral("NORMAL")) {
        return ClearKind::Normal;
    }
    if (value == QStringLiteral("EXDAN")) {
        return ClearKind::Hard;
    }
    if (value == QStringLiteral("HARD")) {
        return ClearKind::Hard;
    }
    if (value == QStringLiteral("EXHARD") ||
        value == QStringLiteral("EXHARDDAN")) {
        return ClearKind::ExHard;
    }
    if (value == QStringLiteral("FC")) {
        return ClearKind::FullCombo;
    }
    if (value == QStringLiteral("PERFECT")) {
        return ClearKind::Perfect;
    }
    if (value == QStringLiteral("MAX")) {
        return ClearKind::Max;
    }
    return ClearKind::Noplay;
}

ClearKind
clearKind(const QString& clearType)
{
    return clearKindValue(QStringView(clearType));
}

ClearKind
compatibleClearKind(const QString& clearType, bool useBeatorajaSemantics)
{
    const ClearKind value = clearKind(clearType);
    if (useBeatorajaSemantics) {
        return value;
    }
    if (value == ClearKind::AssistEasy) {
        return ClearKind::Failed;
    }
    if (value == ClearKind::ExHard) {
        return ClearKind::Hard;
    }
    return value;
}

QString
clearKindString(ClearKind kind)
{
    switch (kind) {
        case ClearKind::Failed:
            return QStringLiteral("FAILED");
        case ClearKind::AssistEasy:
            return QStringLiteral("AEASY");
        case ClearKind::Easy:
            return QStringLiteral("EASY");
        case ClearKind::Normal:
            return QStringLiteral("NORMAL");
        case ClearKind::Hard:
            return QStringLiteral("HARD");
        case ClearKind::ExHard:
            return QStringLiteral("EXHARD");
        case ClearKind::FullCombo:
            return QStringLiteral("FC");
        case ClearKind::Perfect:
            return QStringLiteral("PERFECT");
        case ClearKind::Max:
            return QStringLiteral("MAX");
        default:
            return QStringLiteral("NOPLAY");
    }
}

scores::BmsScore*
scoreFromVariant(const QVariant& value)
{
    if (auto* score = value.value<scores::BmsScore*>()) {
        return score;
    }
    if (auto* object = value.value<QObject*>()) {
        return qobject_cast<scores::BmsScore*>(object);
    }
    return nullptr;
}

scores::BmsScoreCourse*
courseScoreFromVariant(const QVariant& value)
{
    if (auto* score = value.value<scores::BmsScoreCourse*>()) {
        return score;
    }
    if (auto* object = value.value<QObject*>()) {
        return qobject_cast<scores::BmsScoreCourse*>(object);
    }
    return nullptr;
}

charts::ChartData*
chartDataFromVariant(const QVariant& value)
{
    if (auto* chart = value.value<charts::ChartData*>()) {
        return chart;
    }
    if (auto* object = value.value<QObject*>()) {
        return qobject_cast<charts::ChartData*>(object);
    }
    return nullptr;
}

int
clearKindPriority(ClearKind kind)
{
    switch (kind) {
        case ClearKind::Failed:
            return 1;
        case ClearKind::AssistEasy:
            return 2;
        case ClearKind::Easy:
            return 4;
        case ClearKind::Normal:
            return 5;
        case ClearKind::Hard:
            return 6;
        case ClearKind::ExHard:
            return 7;
        case ClearKind::FullCombo:
            return 8;
        case ClearKind::Perfect:
            return 9;
        case ClearKind::Max:
            return 10;
        default:
            return 0;
    }
}

int
clearKindLamp(ClearKind kind, bool useBeatorajaSemantics)
{
    if (useBeatorajaSemantics) {
        switch (kind) {
            case ClearKind::Failed:
                return 1;
            case ClearKind::AssistEasy:
                return 2;
            case ClearKind::Easy:
                return 4;
            case ClearKind::Normal:
                return 5;
            case ClearKind::Hard:
                return 6;
            case ClearKind::ExHard:
                return 7;
            case ClearKind::FullCombo:
                return 8;
            case ClearKind::Perfect:
                return 9;
            case ClearKind::Max:
                return 10;
            default:
                break;
        }
        return 0;
    }
    switch (kind) {
        case ClearKind::Failed:
            return 1;
        case ClearKind::AssistEasy:
        case ClearKind::Easy:
            return 2;
        case ClearKind::Normal:
            return 3;
        case ClearKind::Hard:
        case ClearKind::ExHard:
            return 4;
        case ClearKind::FullCombo:
        case ClearKind::Perfect:
        case ClearKind::Max:
            return 5;
        default:
            break;
    }
    return 0;
}

int
rankForScoreRate(double rate)
{
    if (rate >= 1.0) {
        return 9;
    }
    if (rate >= 8.0 / 9.0) {
        return 8;
    }
    if (rate >= 7.0 / 9.0) {
        return 7;
    }
    if (rate >= 6.0 / 9.0) {
        return 6;
    }
    if (rate >= 5.0 / 9.0) {
        return 5;
    }
    if (rate >= 4.0 / 9.0) {
        return 4;
    }
    if (rate >= 3.0 / 9.0) {
        return 3;
    }
    if (rate >= 2.0 / 9.0) {
        return 2;
    }
    return rate > 0.0 ? 1 : 0;
}

int
percentInteger(double value, double total)
{
    return total > 0.0 ? static_cast<int>(
                           std::floor(std::max(0.0, value) * 100.0 / total))
                       : 0;
}

int
percentAfterDot(double value, double total)
{
    return total > 0.0 ? static_cast<int>(
                           std::floor(std::max(0.0, value) * 10000.0 / total)) %
                           100
                       : 0;
}

double
normalized(double value, double total)
{
    return total > 0.0 ? value / total : 0.0;
}

int
chartPlayableNoteCount(charts::ChartData* chart)
{
    return (chart != nullptr)
             ? chart->getNormalNoteCount() + chart->getScratchCount() +
                 chart->getLnCount() + chart->getBssCount()
             : 0;
}

int
chartLengthSeconds(charts::ChartData* chart)
{
    if (chart == nullptr) {
        return -1;
    }
    return static_cast<int>(std::max<qint64>(0, chart->getLength()) /
                            1000000000);
}

int
chartKeymode(charts::ChartData* chart)
{
    return (chart != nullptr) ? static_cast<int>(chart->getKeymode()) : 0;
}

int
levelBarFlashThreshold(charts::ChartData* chart)
{
    const int keymode = chartKeymode(chart);
    if (keymode == 5 || keymode == 10) {
        return 9;
    }
    return 12;
}

int
chartDensityValue(charts::ChartData* chart, double density, bool afterDot)
{
    if (chart == nullptr) {
        return -1;
    }
    density = std::max(0.0, density);
    return afterDot ? static_cast<int>(std::floor(density * 100.0)) % 100
                    : static_cast<int>(std::floor(density));
}

int
scorePrintValue(const Lr2SelectScoreStatsData* stats, charts::ChartData* chart)
{
    if ((stats == nullptr) || !stats->valid) {
        return 0;
    }
    int totalNotes = chartPlayableNoteCount(chart);
    if (totalNotes <= 0) {
        totalNotes = static_cast<int>(std::floor(stats->maxPoints / 2.0));
    }
    if (totalNotes <= 0) {
        return 0;
    }
    const int keymode = chartKeymode(chart);
    if (keymode == 5 || keymode == 10) {
        return static_cast<int>(std::floor(
          (100000.0 * stats->pg + 100000.0 * stats->gr + 50000.0 * stats->gd) /
          totalNotes));
    }
    if (keymode == 7 || keymode == 14) {
        return static_cast<int>(
                 std::floor((150000.0 * stats->pg + 100000.0 * stats->gr +
                             20000.0 * stats->gd) /
                            totalNotes)) +
               static_cast<int>(
                 std::floor(50000.0 * stats->maxCombo / totalNotes));
    }
    return static_cast<int>(std::floor(
      (1000000.0 * stats->pg + 700000.0 * stats->gr + 400000.0 * stats->gd) /
      totalNotes));
}

int
nextRankDelta(const Lr2SelectScoreStatsData* stats, charts::ChartData* chart)
{
    if ((stats == nullptr) || !stats->valid) {
        return 0;
    }
    const double scoreMaxPoints = stats->maxPoints;
    double targetMaxPoints = chartPlayableNoteCount(chart) * 2.0;
    if (targetMaxPoints <= 0.0) {
        targetMaxPoints = scoreMaxPoints;
    }
    if (scoreMaxPoints <= 0.0 || targetMaxPoints <= 0.0) {
        return 0;
    }
    const double rate = std::max(0.0, stats->exscore) / scoreMaxPoints;
    for (int rank = 0; rank < 27; ++rank) {
        const bool qualified = rate >= rank / 27.0;
        if (rank % 3 == 0 && !qualified) {
            return static_cast<int>(std::llround(rank * targetMaxPoints / 27.0 -
                                                 rate * targetMaxPoints));
        }
    }
    return static_cast<int>(
      std::llround(targetMaxPoints - rate * targetMaxPoints));
}

QVariantMap
rankingEntryMap(const QVariant& value)
{
    if (value.canConvert<QVariantMap>()) {
        return value.toMap();
    }
    return {};
}

double
mapNumber(const QVariantMap& map, const QString& key)
{
    return std::max(0.0, map.value(key).toDouble());
}

std::optional<Lr2SelectScoreStatsData>
rankingScoreStatsFromMap(const QVariantMap& map)
{
    if (!map.value(QStringLiteral("__lr2RankingEntry")).toBool()) {
        return std::nullopt;
    }

    const int pg = static_cast<int>(mapNumber(map, QStringLiteral("pg")));
    const int gr = static_cast<int>(mapNumber(map, QStringLiteral("gr")));
    const int gd = static_cast<int>(mapNumber(map, QStringLiteral("gd")));
    const int bd = static_cast<int>(mapNumber(map, QStringLiteral("bd")));
    const int poor = static_cast<int>(mapNumber(map, QStringLiteral("poor")));
    const int miss = static_cast<int>(mapNumber(map, QStringLiteral("miss")));
    const int pr = poor + miss;
    const double maxPoints = mapNumber(map, QStringLiteral("maxPoints"));
    int totalJudgements = pg + gr + gd + bd + pr;
    if (totalJudgements <= 0 && maxPoints > 0.0) {
        totalJudgements = static_cast<int>(std::floor(maxPoints / 2.0));
    }
    const int bestComboBreaks =
      static_cast<int>(mapNumber(map, QStringLiteral("bestComboBreaks")));
    const int computedBadPoor = bd + pr;
    const int badPoor = computedBadPoor > 0 ? computedBadPoor : bestComboBreaks;
    int comboBreak = bd + poor;
    if (comboBreak <= 0 && computedBadPoor <= 0) {
        comboBreak = bestComboBreaks;
    }
    const double bestPoints = mapNumber(map, QStringLiteral("bestPoints"));
    return Lr2SelectScoreStatsData{
        .valid = true,
        .pg = pg,
        .gr = gr,
        .gd = gd,
        .bd = bd,
        .poor = poor,
        .miss = miss,
        .pr = pr,
        .totalJudgements = std::max(1, totalJudgements),
        .comboBreak = comboBreak,
        .badPoor = badPoor,
        .maxCombo =
          static_cast<int>(mapNumber(map, QStringLiteral("bestCombo"))),
        .score = bestPoints,
        .exscore = bestPoints,
        .maxPoints = maxPoints,
        .early = {},
        .late = {},
        .totalEarly = 0,
        .totalLate = 0,
    };
}

std::optional<Lr2SelectScoreStatsData>
rankingScoreStatsFromVariant(const QVariant& value)
{
    return rankingScoreStatsFromMap(rankingEntryMap(value));
}

int
judgementCount(const QList<int>& counts, gameplay::Judgement judgement)
{
    const int index = static_cast<int>(judgement);
    return index >= 0 && index < counts.size() ? counts.at(index) : 0;
}

int
badPoorForCounts(const QList<int>& counts)
{
    return judgementCount(counts, gameplay::Judgement::Bad) +
           judgementCount(counts, gameplay::Judgement::Poor) +
           judgementCount(counts, gameplay::Judgement::EmptyPoor);
}

Lr2SelectScoreStatsData
statsForValues(const QList<int>& counts,
               int maxCombo,
               double points,
               double maxPoints)
{
    const int pg = judgementCount(counts, gameplay::Judgement::Perfect);
    const int gr = judgementCount(counts, gameplay::Judgement::Great);
    const int gd = judgementCount(counts, gameplay::Judgement::Good);
    const int bd = judgementCount(counts, gameplay::Judgement::Bad);
    const int poor = judgementCount(counts, gameplay::Judgement::Poor);
    const int miss = judgementCount(counts, gameplay::Judgement::EmptyPoor);
    const int pr = poor + miss;
    return {
        .valid = true,
        .pg = pg,
        .gr = gr,
        .gd = gd,
        .bd = bd,
        .poor = poor,
        .miss = miss,
        .pr = pr,
        .totalJudgements = std::max(1, pg + gr + gd + bd + pr),
        .comboBreak = bd + poor,
        .badPoor = bd + pr,
        .maxCombo = maxCombo,
        .score = points,
        .exscore = points,
        .maxPoints = maxPoints,
    };
}

class ScoreOptionIds
{
  public:
    void insert(int id)
    {
        if (!currentIds.contains(id)) {
            currentIds.append(id);
        }
    }

    QVariantList toSortedVariantList() const
    {
        QList<int> sorted = currentIds;
        std::ranges::sort(sorted);
        QVariantList result;
        result.reserve(sorted.size());
        for (int id : sorted) {
            result.append(id);
        }
        return result;
    }

  private:
    QList<int> currentIds;
};

void
appendScoreClearOptionIds(ClearKind kind, ScoreOptionIds& ids)
{
    // Historical score flags are beatoraja trophy options. The exact
    // selected-bar clear options are added from the current summary only.
    if (kind == ClearKind::AssistEasy) {
        ids.insert(124);
    } else if (kind == ClearKind::Easy) {
        ids.insert(121);
    } else if (kind == ClearKind::Normal) {
        ids.insert(118);
    } else if (kind == ClearKind::Hard) {
        ids.insert(119);
    } else if (kind == ClearKind::ExHard) {
        ids.insert(125);
    }
}

void
appendScoreOptionIdsForValues(int noteOrderAlgorithm,
                              int dpOptions,
                              int keymode,
                              ScoreOptionIds& ids)
{
    switch (noteOrderAlgorithm) {
        case 1:
            ids.insert(127);
            break;
        case 2:
        case 3:
        case 7:
        case 8:
        case 9:
        case 10:
            ids.insert(128);
            break;
        case 4:
        case 5:
            ids.insert(129);
            break;
        case 6:
            ids.insert(1128);
            ids.insert(130);
            break;
        default:
            ids.insert(126);
            break;
    }

    if (dpOptions == 2) {
        ids.insert(keymode == 5 || keymode == 7 ? 145 : 144);
    }
}

template<typename ForEachScore>
Lr2SelectScoreSummaryData
buildScoreSummaryDataForEach(bool useBeatorajaSemantics,
                             bool buildScoreOptionIds,
                             ForEachScore forEachScore)
{
    ScoreOptionIds optionIds;
    QVariant bestScore;
    Lr2SelectScoreStatsData bestStatsValue;
    double bestRate = -1.0;
    bool bestHasMaxPoints = false;
    QString bestClearType = QStringLiteral("NOPLAY");
    ClearKind bestClearKind = ClearKind::Noplay;
    int bestClearPriority = 0;
    int minBadPoor = -1;

    int play = 0;
    int clear = 0;
    int fail = 0;
    int noplay = 0;
    int assist = 0;
    int easy = 0;
    int normal = 0;
    int hard = 0;
    int exhard = 0;
    int fc = 0;
    int perfect = 0;
    int max = 0;

    auto processScore = [&](const QString& clearType,
                            const QList<int>& judgementCounts,
                            int maxCombo,
                            double maxPoints,
                            double points,
                            int noteOrderAlgorithm,
                            int dpOptions,
                            int keymode,
                            auto scoreValue) {
        ++play;
        const ClearKind clearKind =
          compatibleClearKind(clearType, useBeatorajaSemantics);
        if (buildScoreOptionIds) {
            appendScoreClearOptionIds(clearKind, optionIds);
            appendScoreOptionIdsForValues(
              noteOrderAlgorithm, dpOptions, keymode, optionIds);
        }

        const int priority = clearKindPriority(clearKind);
        if (priority > bestClearPriority) {
            bestClearPriority = priority;
            bestClearKind = clearKind;
            bestClearType = clearKindString(clearKind);
        }

        if (clearKind != ClearKind::Failed && clearKind != ClearKind::Noplay) {
            ++clear;
        }
        switch (clearKind) {
            case ClearKind::Failed:
                ++fail;
                break;
            case ClearKind::AssistEasy:
                ++assist;
                break;
            case ClearKind::Easy:
                ++easy;
                break;
            case ClearKind::Normal:
                ++normal;
                break;
            case ClearKind::Hard:
                ++hard;
                break;
            case ClearKind::ExHard:
                ++exhard;
                break;
            case ClearKind::FullCombo:
                ++fc;
                break;
            case ClearKind::Perfect:
                ++perfect;
                break;
            case ClearKind::Max:
                ++max;
                break;
            default:
                ++noplay;
                break;
        }

        const int badPoor = badPoorForCounts(judgementCounts);
        minBadPoor = minBadPoor < 0 ? badPoor : std::min(minBadPoor, badPoor);

        const bool hasMaxPoints = maxPoints > 0.0;
        const double rate = hasMaxPoints ? points / maxPoints : 0.0;
        if (rate < bestRate) {
            return;
        }
        if (qFuzzyCompare(rate + 1.0, bestRate + 1.0) &&
            (bestHasMaxPoints || !hasMaxPoints)) {
            return;
        }
        bestRate = rate;
        bestHasMaxPoints = hasMaxPoints;
        bestScore = scoreValue();
        bestStatsValue =
          statsForValues(judgementCounts, maxCombo, points, maxPoints);
    };

    forEachScore(processScore);

    const double scoreRate = std::max(0.0, bestRate);
    const Lr2SelectScoreCountsData counts{
        .play = play,
        .clear = clear,
        .fail = fail,
        .noplay = noplay,
        .assist = assist,
        .easy = easy,
        .normal = normal,
        .hard = hard,
        .exhard = exhard,
        .fc = fc,
        .perfect = perfect,
        .max = max,
        .minBadPoor = std::max(0, minBadPoor),
    };
    return {
        bestScore,
        bestStatsValue,
        counts,
        bestClearType,
        clearKindLamp(bestClearKind, useBeatorajaSemantics),
        bestScore.isValid() ? std::max(1, rankForScoreRate(scoreRate)) : 0,
        scoreRate,
        buildScoreOptionIds ? optionIds.toSortedVariantList() : QVariantList{},
    };
}

Lr2SelectScoreSummaryData
buildScoreSummaryData(const QVariantList& scoreList,
                      bool useBeatorajaSemantics,
                      bool buildScoreOptionIds)
{
    return buildScoreSummaryDataForEach(
      useBeatorajaSemantics,
      buildScoreOptionIds,
      [&](const auto& processScore) {
          for (const QVariant& scoreValue : scoreList) {
              if (auto* scoreObject = scoreFromVariant(scoreValue)) {
                  const scores::BmsResult* result = scoreObject->getResult();
                  if (!result) {
                      continue;
                  }
                  processScore(
                    result->getClearType(),
                    result->getJudgementCounts(),
                    result->getMaxCombo(),
                    result->getMaxPoints(),
                    result->getPoints(),
                    static_cast<int>(result->getNoteOrderAlgorithm()),
                    static_cast<int>(result->getDpOptions()),
                    static_cast<int>(result->getKeymode()),
                    [&]() { return scoreValue; });
                  continue;
              }

              if (auto* scoreCourse = courseScoreFromVariant(scoreValue)) {
                  const scores::BmsResultCourse* result =
                    scoreCourse->getResult();
                  if (!result) {
                      continue;
                  }
                  const QList<int> judgementCounts =
                    result->getJudgementCounts();
                  processScore(
                    result->getClearType(),
                    judgementCounts,
                    result->getMaxCombo(),
                    result->getMaxPoints(),
                    result->getPoints(),
                    static_cast<int>(result->getNoteOrderAlgorithm()),
                    static_cast<int>(result->getDpOptions()),
                    static_cast<int>(result->getKeymode()),
                    [&]() { return scoreValue; });
                  continue;
              }
          }
      });
}

} // namespace

bool
Lr2SelectScoreStatsData::operator==(const Lr2SelectScoreStatsData& other) const
{
    return valid == other.valid && pg == other.pg && gr == other.gr &&
           gd == other.gd && bd == other.bd && poor == other.poor &&
           miss == other.miss && pr == other.pr &&
           totalJudgements == other.totalJudgements &&
           comboBreak == other.comboBreak && badPoor == other.badPoor &&
           maxCombo == other.maxCombo &&
           qFuzzyCompare(score + 1.0, other.score + 1.0) &&
           qFuzzyCompare(exscore + 1.0, other.exscore + 1.0) &&
           qFuzzyCompare(maxPoints + 1.0, other.maxPoints + 1.0) &&
           early == other.early && late == other.late &&
           totalEarly == other.totalEarly && totalLate == other.totalLate;
}

Lr2SelectScoreCounts::Lr2SelectScoreCounts(QObject* parent)
  : QObject(parent)
{
}

int
Lr2SelectScoreCounts::play() const
{
    return playValue;
}
int
Lr2SelectScoreCounts::clear() const
{
    return clearValue;
}
int
Lr2SelectScoreCounts::fail() const
{
    return failValue;
}
int
Lr2SelectScoreCounts::noplay() const
{
    return noplayValue;
}
int
Lr2SelectScoreCounts::assist() const
{
    return assistValue;
}
int
Lr2SelectScoreCounts::easy() const
{
    return easyValue;
}
int
Lr2SelectScoreCounts::normal() const
{
    return normalValue;
}
int
Lr2SelectScoreCounts::hard() const
{
    return hardValue;
}
int
Lr2SelectScoreCounts::exhard() const
{
    return exhardValue;
}
int
Lr2SelectScoreCounts::fc() const
{
    return fcValue;
}
int
Lr2SelectScoreCounts::perfect() const
{
    return perfectValue;
}
int
Lr2SelectScoreCounts::max() const
{
    return maxValue;
}
int
Lr2SelectScoreCounts::minBadPoor() const
{
    return minBadPoorValue;
}

bool
Lr2SelectScoreCounts::hasValues() const
{
    return playValue != 0 || clearValue != 0 || failValue != 0 ||
           noplayValue != 0 || assistValue != 0 || easyValue != 0 ||
           normalValue != 0 || hardValue != 0 || exhardValue != 0 ||
           fcValue != 0 || perfectValue != 0 || maxValue != 0 ||
           minBadPoorValue != 0;
}

bool
Lr2SelectScoreCounts::setValues(const Lr2SelectScoreCountsData& values)
{
    if (playValue == values.play && clearValue == values.clear &&
        failValue == values.fail && noplayValue == values.noplay &&
        assistValue == values.assist && easyValue == values.easy &&
        normalValue == values.normal && hardValue == values.hard &&
        exhardValue == values.exhard && fcValue == values.fc &&
        perfectValue == values.perfect && maxValue == values.max &&
        minBadPoorValue == values.minBadPoor) {
        return false;
    }

    playValue = values.play;
    clearValue = values.clear;
    failValue = values.fail;
    noplayValue = values.noplay;
    assistValue = values.assist;
    easyValue = values.easy;
    normalValue = values.normal;
    hardValue = values.hard;
    exhardValue = values.exhard;
    fcValue = values.fc;
    perfectValue = values.perfect;
    maxValue = values.max;
    minBadPoorValue = values.minBadPoor;
    emit changed();
    return true;
}

void
Lr2SelectScoreCounts::clearValues()
{
    setValues(Lr2SelectScoreCountsData{});
}

Lr2SelectScoreStats::Lr2SelectScoreStats(QObject* parent)
  : QObject(parent)
{
}

bool
Lr2SelectScoreStats::hasValues() const
{
    return currentValues.valid;
}
int
Lr2SelectScoreStats::pg() const
{
    return currentValues.pg;
}
int
Lr2SelectScoreStats::gr() const
{
    return currentValues.gr;
}
int
Lr2SelectScoreStats::gd() const
{
    return currentValues.gd;
}
int
Lr2SelectScoreStats::bd() const
{
    return currentValues.bd;
}
int
Lr2SelectScoreStats::poor() const
{
    return currentValues.poor;
}
int
Lr2SelectScoreStats::miss() const
{
    return currentValues.miss;
}
int
Lr2SelectScoreStats::pr() const
{
    return currentValues.pr;
}
int
Lr2SelectScoreStats::totalJudgements() const
{
    return currentValues.totalJudgements;
}
int
Lr2SelectScoreStats::comboBreak() const
{
    return currentValues.comboBreak;
}
int
Lr2SelectScoreStats::badPoor() const
{
    return currentValues.badPoor;
}
int
Lr2SelectScoreStats::maxCombo() const
{
    return currentValues.maxCombo;
}
double
Lr2SelectScoreStats::score() const
{
    return currentValues.score;
}
double
Lr2SelectScoreStats::exscore() const
{
    return currentValues.exscore;
}
double
Lr2SelectScoreStats::maxPoints() const
{
    return currentValues.maxPoints;
}
QVariant
Lr2SelectScoreStats::early() const
{
    return currentValues.early;
}
QVariant
Lr2SelectScoreStats::late() const
{
    return currentValues.late;
}
int
Lr2SelectScoreStats::totalEarly() const
{
    return currentValues.totalEarly;
}
int
Lr2SelectScoreStats::totalLate() const
{
    return currentValues.totalLate;
}

const Lr2SelectScoreStatsData&
Lr2SelectScoreStats::values() const
{
    return currentValues;
}

bool
Lr2SelectScoreStats::setValues(const Lr2SelectScoreStatsData& value)
{
    if (currentValues == value) {
        return false;
    }
    currentValues = value;
    emit changed();
    return true;
}

void
Lr2SelectScoreStats::clearValues()
{
    setValues(Lr2SelectScoreStatsData{});
}

Lr2SelectScoreSummary::Lr2SelectScoreSummary(QObject* parent)
  : QObject(parent)
  , currentBestStats(this)
  , currentScoreCounts(this)
{
}

QVariant
Lr2SelectScoreSummary::bestScore() const
{
    return bestScoreValue;
}
bool
Lr2SelectScoreSummary::hasScore() const
{
    return bestScoreValue.isValid() && !bestScoreValue.isNull();
}
QObject*
Lr2SelectScoreSummary::bestStatsObject() const
{
    return currentBestStats.hasValues()
             ? const_cast<Lr2SelectScoreStats*>(&currentBestStats)
             : nullptr;
}
Lr2SelectScoreStats*
Lr2SelectScoreSummary::bestStatsStats() const
{
    return const_cast<Lr2SelectScoreStats*>(&currentBestStats);
}
QObject*
Lr2SelectScoreSummary::scoreCountsObject() const
{
    return scoreCounts();
}
Lr2SelectScoreCounts*
Lr2SelectScoreSummary::scoreCounts() const
{
    return const_cast<Lr2SelectScoreCounts*>(&currentScoreCounts);
}
QString
Lr2SelectScoreSummary::clearType() const
{
    return clearTypeValue;
}
int
Lr2SelectScoreSummary::lamp() const
{
    return lampValue;
}
int
Lr2SelectScoreSummary::rank() const
{
    return rankValue;
}
double
Lr2SelectScoreSummary::scoreRate() const
{
    return scoreRateValue;
}
QVariant
Lr2SelectScoreSummary::optionIds() const
{
    return currentOptionIds;
}

bool
Lr2SelectScoreSummary::setValues(const Lr2SelectScoreSummaryData& values)
{
    bool didChange = currentScoreCounts.setValues(values.counts);
    if (bestScoreValue != values.bestScore) {
        bestScoreValue = values.bestScore;
        didChange = true;
    }
    if (currentBestStats.setValues(values.bestStats)) {
        didChange = true;
    }
    if (clearTypeValue != values.clearType) {
        clearTypeValue = values.clearType;
        didChange = true;
    }
    if (lampValue != values.lamp) {
        lampValue = values.lamp;
        didChange = true;
    }
    if (rankValue != values.rank) {
        rankValue = values.rank;
        didChange = true;
    }
    if (!qFuzzyCompare(scoreRateValue + 1.0, values.scoreRate + 1.0)) {
        scoreRateValue = values.scoreRate;
        didChange = true;
    }
    if (currentOptionIds != values.optionIds) {
        currentOptionIds = values.optionIds;
        didChange = true;
    }
    if (didChange) {
        emit changed();
    }
    return didChange;
}

void
Lr2SelectScoreSummary::clearValues()
{
    setValues(Lr2SelectScoreSummaryData{});
}

Lr2SelectDifficultyModel::Lr2SelectDifficultyModel(QObject* parent)
  : QAbstractListModel(parent)
{
}

bool
Lr2SelectDifficultyModel::Row::operator==(const Row& other) const
{
    return difficulty == other.difficulty && count == other.count &&
           playLevel == other.playLevel && lamp == other.lamp;
}

int
Lr2SelectDifficultyModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(currentRows.size());
}

QVariant
Lr2SelectDifficultyModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 ||
        index.row() >= currentRows.size()) {
        return {};
    }
    const Row& row = currentRows.at(index.row());
    switch (role) {
        case DifficultyRole:
            return row.difficulty;
        case CountRole:
            return row.count;
        case PlayLevelRole:
            return row.playLevel;
        case LampRole:
            return row.lamp;
        default:
            return {};
    }
}

QHash<int, QByteArray>
Lr2SelectDifficultyModel::roleNames() const
{
    return {
        { DifficultyRole, "difficulty" },
        { CountRole, "count" },
        { PlayLevelRole, "playLevel" },
        { LampRole, "lamp" },
    };
}

int
Lr2SelectDifficultyModel::countForDifficulty(int difficulty) const
{
    const Row* row = rowForDifficulty(difficulty);
    return (row != nullptr) ? row->count : 0;
}

int
Lr2SelectDifficultyModel::playLevelForDifficulty(int difficulty) const
{
    const Row* row = rowForDifficulty(difficulty);
    return (row != nullptr) ? row->playLevel : 0;
}

int
Lr2SelectDifficultyModel::lampForDifficulty(int difficulty) const
{
    const Row* row = rowForDifficulty(difficulty);
    return (row != nullptr) ? row->lamp : 0;
}

QVariantList
Lr2SelectDifficultyModel::optionIdsForKeymode(int keymode,
                                              bool includeLamps) const
{
    const int flashThreshold = keymode == 5 || keymode == 10 ? 9 : 12;
    QVariantList result;
    result.reserve(includeLamps ? 15 : 10);
    for (int difficulty = 1; difficulty <= 5; ++difficulty) {
        const Row* row = rowForDifficulty(difficulty);
        const int count = (row != nullptr) ? row->count : 0;
        const int playLevel = (row != nullptr) ? row->playLevel : 0;
        if (count > 0) {
            result.append(504 + difficulty);
            result.append(playLevel > flashThreshold ? 74 + difficulty
                                                     : 69 + difficulty);
        } else {
            result.append(499 + difficulty);
        }

        if (count == 1) {
            result.append(509 + difficulty);
        } else if (count > 1) {
            result.append(514 + difficulty);
        }

        if (includeLamps) {
            const int lamp = (row != nullptr) ? row->lamp : 0;
            result.append(510 + difficulty * 10 + lamp);
        }
    }
    return result;
}

bool
Lr2SelectDifficultyModel::setRows(const QVariantList& counts,
                                  const QVariantList& levels,
                                  const QVariantList& lamps,
                                  int selectedDifficulty,
                                  int selectedLamp)
{
    return setRows(
      rowsFromValues(counts, levels, lamps, selectedDifficulty, selectedLamp));
}

bool
Lr2SelectDifficultyModel::setRows(QList<Row> nextRows)
{
    if (currentRows == nextRows) {
        return false;
    }

    if (currentRows.size() != nextRows.size()) {
        beginResetModel();
        currentRows = std::move(nextRows);
        endResetModel();
        return true;
    }

    int firstChanged = -1;
    int lastChanged = -1;
    for (int row = 0; row < currentRows.size(); ++row) {
        if (currentRows.at(row) == nextRows.at(row)) {
            continue;
        }
        if (firstChanged < 0) {
            firstChanged = row;
        }
        lastChanged = row;
    }
    currentRows = std::move(nextRows);
    if (firstChanged >= 0) {
        static const QList<int> roles{
            DifficultyRole,
            CountRole,
            PlayLevelRole,
            LampRole,
        };
        emit dataChanged(index(firstChanged, 0), index(lastChanged, 0), roles);
    }
    return true;
}

const Lr2SelectDifficultyModel::Row*
Lr2SelectDifficultyModel::rowForDifficulty(int difficulty) const
{
    for (const Row& row : currentRows) {
        if (row.difficulty == difficulty) {
            return &row;
        }
    }
    return nullptr;
}

QList<Lr2SelectDifficultyModel::Row>
Lr2SelectDifficultyModel::rowsFromValues(const QVariantList& counts,
                                         const QVariantList& levels,
                                         const QVariantList& lamps,
                                         int selectedDifficulty,
                                         int selectedLamp)
{
    if (counts.isEmpty() && levels.isEmpty() && lamps.isEmpty()) {
        return {};
    }
    QList<Row> rows;
    rows.reserve(5);
    for (int difficulty = 1; difficulty <= 5; ++difficulty) {
        rows.append(Row{
          difficulty,
          valueAt(counts, difficulty).toInt(),
          valueAt(levels, difficulty).toInt(),
          !lamps.isEmpty() && difficulty == selectedDifficulty
            ? selectedLamp
            : valueAt(lamps, difficulty).toInt(),
        });
    }
    return rows;
}

Lr2SelectDetailState::Lr2SelectDetailState(QObject* parent)
  : QObject(parent)
  , summaryValue(this)
  , difficultyModelValue(this)
{
}

int
Lr2SelectDetailState::scoreGeneration() const
{
    return scoreGenerationValue;
}
void
Lr2SelectDetailState::setScoreGeneration(int value)
{
    if (scoreGenerationValue == value) {
        return;
    }
    scoreGenerationValue = value;
    emit scoreGenerationChanged();
}

int
Lr2SelectDetailState::listGeneration() const
{
    return listGenerationValue;
}
void
Lr2SelectDetailState::setListGeneration(int value)
{
    if (listGenerationValue == value) {
        return;
    }
    listGenerationValue = value;
    emit listGenerationChanged();
}

QVariant
Lr2SelectDetailState::item() const
{
    return itemValue;
}
void
Lr2SelectDetailState::setItem(const QVariant& value)
{
    if (itemValue == value) {
        return;
    }
    itemValue = value;
    emit itemChanged();
}

QVariant
Lr2SelectDetailState::chartData() const
{
    return chartDataValue;
}
void
Lr2SelectDetailState::setChartData(const QVariant& value)
{
    if (chartDataValue == value) {
        return;
    }
    chartDataValue = value;
    emit chartDataChanged();
}

QObject*
Lr2SelectDetailState::summaryObject() const
{
    return summary();
}

Lr2SelectScoreSummary*
Lr2SelectDetailState::summary() const
{
    return const_cast<Lr2SelectScoreSummary*>(&summaryValue);
}

QObject*
Lr2SelectDetailState::bestStatsObject() const
{
    return summaryValue.bestStatsObject();
}

QObject*
Lr2SelectDetailState::scoreCountsObject() const
{
    return scoreCounts();
}

Lr2SelectScoreCounts*
Lr2SelectDetailState::scoreCounts() const
{
    return summaryValue.scoreCounts();
}

QVariant
Lr2SelectDetailState::scoreOptionIds() const
{
    return currentScoreOptionIds;
}
void
Lr2SelectDetailState::setScoreOptionIds(const QVariant& value)
{
    if (currentScoreOptionIds == value) {
        return;
    }
    currentScoreOptionIds = value;
    emit scoreOptionIdsChanged();
}

Lr2SelectDifficultyModel*
Lr2SelectDetailState::difficultyModel()
{
    return &difficultyModelValue;
}

int
Lr2SelectDetailState::selectedItemRevision() const
{
    return selectedItemRevisionValue;
}

int
Lr2SelectDetailState::selectedChartRevision() const
{
    return selectedChartRevisionValue;
}

int
Lr2SelectDetailState::selectedScoreRevision() const
{
    return selectedScoreRevisionValue;
}

int
Lr2SelectDetailState::selectedDifficultyRevision() const
{
    return selectedDifficultyRevisionValue;
}

bool
Lr2SelectDetailState::selectedRefreshMatches(const QString& itemKey,
                                             const QString& targetItemKey,
                                             bool rankingMode,
                                             int scoreGeneration,
                                             int listGeneration,
                                             bool useBeatorajaSemantics,
                                             bool buildScoreOptionIds,
                                             bool difficultyStateUsed,
                                             bool difficultyLampStateUsed) const
{
    return selectedIdentityValid && selectedItemKey == itemKey &&
           selectedTargetItemKey == targetItemKey &&
           selectedRankingMode == rankingMode &&
           scoreGenerationValue == scoreGeneration &&
           listGenerationValue == listGeneration &&
           currentUseBeatorajaSemantics == useBeatorajaSemantics &&
           currentBuildScoreOptionIds == buildScoreOptionIds &&
           selectedDifficultyStateUsed == difficultyStateUsed &&
           selectedDifficultyLampStateUsed == difficultyLampStateUsed;
}

void
Lr2SelectDetailState::rememberSelectedIdentity(const QString& itemKey,
                                               const QString& targetItemKey,
                                               bool rankingMode,
                                               bool difficultyStateUsed,
                                               bool difficultyLampStateUsed)
{
    selectedIdentityValid = true;
    selectedItemKey = itemKey;
    selectedTargetItemKey = targetItemKey;
    selectedRankingMode = rankingMode;
    selectedDifficultyStateUsed = difficultyStateUsed;
    selectedDifficultyLampStateUsed = difficultyLampStateUsed;
}

void
Lr2SelectDetailState::clearSelectedIdentity()
{
    selectedIdentityValid = false;
    selectedItemKey.clear();
    selectedTargetItemKey.clear();
    selectedRankingMode = false;
    selectedDifficultyStateUsed = true;
    selectedDifficultyLampStateUsed = true;
}

void
Lr2SelectDetailState::advanceSelectedRevisions(bool itemDidChange,
                                               bool chartDidChange,
                                               bool scoreDidChange,
                                               bool difficultyDidChange)
{
    auto advance = [](int& revision) {
        revision = revision >= selectedRevisionLimit ? 1 : revision + 1;
    };

    if (itemDidChange) {
        advance(selectedItemRevisionValue);
        emit selectedItemRevisionChanged();
    }
    if (chartDidChange) {
        advance(selectedChartRevisionValue);
        emit selectedChartRevisionChanged();
    }
    if (scoreDidChange) {
        advance(selectedScoreRevisionValue);
        emit selectedScoreRevisionChanged();
    }
    if (difficultyDidChange) {
        advance(selectedDifficultyRevisionValue);
        emit selectedDifficultyRevisionChanged();
    }
}

bool
Lr2SelectDetailState::applyRefreshData(
  int scoreGeneration,
  int listGeneration,
  const QVariant& item,
  const QVariant& chartData,
  bool useBeatorajaSemantics,
  bool buildScoreOptionIds,
  const Lr2SelectScoreSummaryData& scoreSummary,
  bool& itemDidChange,
  bool& chartDidChange,
  bool& scoreDidChange)
{
    currentUseBeatorajaSemantics = useBeatorajaSemantics;
    currentBuildScoreOptionIds = buildScoreOptionIds;

    if (scoreGenerationValue != scoreGeneration) {
        scoreGenerationValue = scoreGeneration;
        emit scoreGenerationChanged();
    }
    if (listGenerationValue != listGeneration) {
        listGenerationValue = listGeneration;
        emit listGenerationChanged();
    }
    itemDidChange = itemValue != item;
    if (itemDidChange) {
        itemValue = item;
        emit itemChanged();
    }
    chartDidChange = chartDataValue != chartData;
    if (chartDidChange) {
        chartDataValue = chartData;
        emit chartDataChanged();
    }

    const bool hadBestStats = summaryValue.bestStatsObject() != nullptr;
    scoreDidChange = summaryValue.setValues(scoreSummary);
    if (hadBestStats != (summaryValue.bestStatsObject() != nullptr)) {
        emit bestStatsChanged();
    }

    const QVariant nextScoreOptionIds = scoreSummary.optionIds;
    if (currentScoreOptionIds != nextScoreOptionIds) {
        currentScoreOptionIds = nextScoreOptionIds;
        emit scoreOptionIdsChanged();
    }
    return true;
}

const Lr2SelectScoreSummaryData&
Lr2SelectDetailState::cachedScoreSummaryData(
  const Lr2SelectScoreSummaryCacheKey& cacheKey,
  const QVariantList& scoreList,
  bool useBeatorajaSemantics,
  bool buildScoreOptionIds)
{
    ensureScoreSummaryCacheSemantics(useBeatorajaSemantics,
                                     buildScoreOptionIds);
    if (!isValidScoreSummaryCacheKey(cacheKey)) {
        return emptyScoreSummaryData();
    }

    auto it = scoreSummaryCache.find(cacheKey);
    if (it != scoreSummaryCache.end()) {
        return it->data;
    }
    if (scoreList.isEmpty()) {
        return emptyScoreSummaryData();
    }

    CachedScoreSummary entry;
    entry.data = buildScoreSummaryData(
      scoreList, useBeatorajaSemantics, buildScoreOptionIds);
    it = scoreSummaryCache.insert(cacheKey, entry);
    return it->data;
}

QObject*
Lr2SelectDetailState::cachedScoreSummaryForIdentifier(
  const QString& identifier,
  int scoreGeneration,
  const QVariantList& scoreList,
  bool useBeatorajaSemantics,
  bool buildScoreOptionIds)
{
    const Lr2SelectScoreSummaryCacheKey cacheKey =
      scoreSummaryCacheKeyForIdentifier(identifier, scoreGeneration);
    ensureScoreSummaryCacheSemantics(useBeatorajaSemantics,
                                     buildScoreOptionIds);
    if (!isValidScoreSummaryCacheKey(cacheKey)) {
        return nullptr;
    }

    const auto result = scoreSummaryCache.tryEmplace(cacheKey);
    auto& entry = *result.iterator;
    if (result.inserted && !scoreList.isEmpty()) {
        entry.data = buildScoreSummaryData(
          scoreList, useBeatorajaSemantics, buildScoreOptionIds);
    }
    if (entry.object == nullptr) {
        entry.object = new Lr2SelectScoreSummary(this);
        entry.object->setValues(entry.data);
    }
    return entry.object;
}

bool
Lr2SelectDetailState::hasCachedScoreSummaryForIdentifier(
  const QString& identifier,
  int scoreGeneration,
  bool useBeatorajaSemantics,
  bool buildScoreOptionIds)
{
    ensureScoreSummaryCacheSemantics(useBeatorajaSemantics,
                                     buildScoreOptionIds);
    const Lr2SelectScoreSummaryCacheKey cacheKey =
      scoreSummaryCacheKeyForIdentifier(identifier, scoreGeneration);
    return isValidScoreSummaryCacheKey(cacheKey) &&
           scoreSummaryCache.constFind(cacheKey) !=
             scoreSummaryCache.constEnd();
}

bool
Lr2SelectDetailState::resolvesSelectedNumberValue(int num) const
{
    switch (num) {
        case 42:
        case 45:
        case 46:
        case 47:
        case 48:
        case 49:
        case 70:
        case 71:
        case 72:
        case 73:
        case 74:
        case 75:
        case 76:
        case 77:
        case 78:
        case 79:
        case 80:
        case 81:
        case 82:
        case 83:
        case 84:
        case 85:
        case 86:
        case 87:
        case 88:
        case 89:
        case 90:
        case 91:
        case 96:
        case 100:
        case 101:
        case 102:
        case 103:
        case 104:
        case 105:
        case 106:
        case 108:
        case 110:
        case 111:
        case 112:
        case 113:
        case 114:
        case 115:
        case 116:
        case 128:
        case 150:
        case 152:
        case 154:
        case 290:
        case 291:
        case 350:
        case 351:
        case 352:
        case 353:
        case 354:
        case 360:
        case 361:
        case 362:
        case 363:
        case 364:
        case 365:
        case 368:
        case 420:
        case 425:
        case 426:
        case 427:
        case 1163:
        case 1164:
            return true;
        default:
            return false;
    }
}

QVariant
Lr2SelectDetailState::resolvedSelectedNumberValue(int num) const
{
    if (!resolvesSelectedNumberValue(num)) {
        return QVariant{};
    }
    return selectedNumberValue(num);
}

int
Lr2SelectDetailState::selectedNumberValue(int num) const
{
    charts::ChartData* chart = chartDataFromVariant(chartDataValue);
    switch (num) {
        case 42:
        case 96:
            return (chart != nullptr) ? chart->getPlayLevel() : 0;
        case 45:
        case 46:
        case 47:
        case 48:
        case 49: {
            const int difficulty = num - 44;
            return difficultyModelValue.countForDifficulty(difficulty) > 0
                     ? difficultyModelValue.playLevelForDifficulty(difficulty)
                     : -1;
        }
        case 90:
        case 290: {
            if (chart == nullptr) {
                return -1;
            }
            const double bpm = chart->getMaxBpm() != 0.0 ? chart->getMaxBpm()
                                                         : chart->getMainBpm();
            return bpm != 0.0 ? static_cast<int>(std::llround(bpm)) : -1;
        }
        case 91:
        case 291: {
            if (chart == nullptr) {
                return -1;
            }
            const double bpm = chart->getMinBpm() != 0.0 ? chart->getMinBpm()
                                                         : chart->getMainBpm();
            return bpm != 0.0 ? static_cast<int>(std::llround(bpm)) : -1;
        }
        case 106:
            return chartPlayableNoteCount(chart);
        case 350:
            return (chart != nullptr) ? chart->getNormalNoteCount() : -1;
        case 351:
            return (chart != nullptr) ? chart->getLnCount() : -1;
        case 352:
            return (chart != nullptr) ? chart->getScratchCount() : -1;
        case 353:
            return (chart != nullptr) ? chart->getBssCount() : -1;
        case 354:
            return (chart != nullptr) ? chart->getMineCount() : -1;
        case 360:
            return chartDensityValue(
              chart, (chart != nullptr) ? chart->getPeakDensity() : 0.0, false);
        case 361:
            return chartDensityValue(
              chart, (chart != nullptr) ? chart->getPeakDensity() : 0.0, true);
        case 362:
            return chartDensityValue(
              chart, (chart != nullptr) ? chart->getEndDensity() : 0.0, false);
        case 363:
            return chartDensityValue(
              chart, (chart != nullptr) ? chart->getEndDensity() : 0.0, true);
        case 364:
            return chartDensityValue(
              chart, (chart != nullptr) ? chart->getAvgDensity() : 0.0, false);
        case 365:
            return chartDensityValue(
              chart, (chart != nullptr) ? chart->getAvgDensity() : 0.0, true);
        case 368:
            return (chart != nullptr)
                     ? static_cast<int>(std::floor(chart->getTotal()))
                     : -1;
        case 1163: {
            const int seconds = chartLengthSeconds(chart);
            return seconds >= 0 ? (seconds / 60) % 60 : -1;
        }
        case 1164: {
            const int seconds = chartLengthSeconds(chart);
            return seconds >= 0 ? seconds % 60 : -1;
        }
        default:
            break;
    }

    QVariantMap rankingMap;
    bool rankingEntry = false;
    std::optional<Lr2SelectScoreStatsData> rankingStats;
    if (selectedRankingMode) {
        rankingMap = rankingEntryMap(itemValue);
        rankingEntry =
          rankingMap.value(QStringLiteral("__lr2RankingEntry")).toBool();
        if (rankingEntry) {
            rankingStats = rankingScoreStatsFromMap(rankingMap);
        }
    }
    const Lr2SelectScoreStats* selectedStatsObject =
      summaryValue.bestStatsStats();
    const Lr2SelectScoreStatsData* stats =
      rankingStats
        ? &*rankingStats
        : (selectedStatsObject->hasValues() ? &selectedStatsObject->values()
                                            : nullptr);
    const Lr2SelectScoreCounts* counts = summaryValue.scoreCounts();
    const auto rankingNumber = [&](const QString& key) {
        return mapNumber(rankingMap, key);
    };

    switch (num) {
        case 70:
            return rankingEntry
                     ? static_cast<int>(std::llround(
                         rankingNumber(QStringLiteral("bestPoints"))))
                     : ((stats != nullptr)
                          ? static_cast<int>(std::llround(stats->score))
                          : 0);
        case 71:
            return rankingEntry
                     ? static_cast<int>(std::llround(
                         rankingNumber(QStringLiteral("bestPoints"))))
                     : ((stats != nullptr)
                          ? static_cast<int>(std::llround(stats->exscore))
                          : 0);
        case 72:
            return rankingEntry
                     ? static_cast<int>(std::llround(
                         rankingNumber(QStringLiteral("maxPoints"))))
                     : ((stats != nullptr)
                          ? static_cast<int>(std::llround(stats->maxPoints))
                          : 0);
        case 73: {
            if (rankingEntry) {
                const double maxPoints =
                  rankingNumber(QStringLiteral("maxPoints"));
                return maxPoints > 0.0
                         ? static_cast<int>(std::llround(
                             rankingNumber(QStringLiteral("bestPoints")) *
                             100.0 / maxPoints))
                         : 0;
            }
            return (stats != nullptr) && stats->maxPoints > 0.0
                     ? static_cast<int>(
                         std::llround(stats->score * 100.0 / stats->maxPoints))
                     : 0;
        }
        case 74:
            return rankingEntry
                     ? static_cast<int>(std::llround(
                         rankingNumber(QStringLiteral("maxPoints")) / 2.0))
                     : chartPlayableNoteCount(chart);
        case 75:
            return rankingEntry ? static_cast<int>(
                                    rankingNumber(QStringLiteral("bestCombo")))
                                : ((stats != nullptr) ? stats->maxCombo : 0);
        case 76:
            return rankingEntry && (stats != nullptr) ? stats->badPoor
                                                      : counts->minBadPoor();
        case 77:
            return rankingEntry ? static_cast<int>(
                                    rankingNumber(QStringLiteral("scoreCount")))
                                : counts->play();
        case 78:
            return counts->clear();
        case 79:
            return counts->fail();
        case 80:
            return (stats != nullptr) ? stats->pg : 0;
        case 81:
            return (stats != nullptr) ? stats->gr : 0;
        case 82:
            return (stats != nullptr) ? stats->gd : 0;
        case 83:
            return (stats != nullptr) ? stats->bd : 0;
        case 84:
            return (stats != nullptr) ? stats->poor : 0;
        case 85:
            return (stats != nullptr)
                     ? percentInteger(stats->pg, stats->totalJudgements)
                     : 0;
        case 86:
            return (stats != nullptr)
                     ? percentInteger(stats->gr, stats->totalJudgements)
                     : 0;
        case 87:
            return (stats != nullptr)
                     ? percentInteger(stats->gd, stats->totalJudgements)
                     : 0;
        case 88:
            return (stats != nullptr)
                     ? percentInteger(stats->bd, stats->totalJudgements)
                     : 0;
        case 89:
            return (stats != nullptr)
                     ? percentInteger(stats->poor, stats->totalJudgements)
                     : 0;
        case 100:
            return scorePrintValue(stats, chart);
        case 101:
        case 108:
        case 128:
        case 150:
        case 152:
            return (stats != nullptr)
                     ? static_cast<int>(std::llround(stats->exscore))
                     : 0;
        case 102:
            return (stats != nullptr)
                     ? percentInteger(stats->exscore, stats->maxPoints)
                     : 0;
        case 103:
            return (stats != nullptr)
                     ? percentAfterDot(stats->exscore, stats->maxPoints)
                     : 0;
        case 104:
        case 105:
            return (stats != nullptr) ? stats->maxCombo : 0;
        case 110:
            return (stats != nullptr) ? stats->pg : 0;
        case 111:
            return (stats != nullptr) ? stats->gr : 0;
        case 112:
            return (stats != nullptr) ? stats->gd : 0;
        case 113:
            return (stats != nullptr) ? stats->bd : 0;
        case 114:
            return (stats != nullptr) ? stats->poor : 0;
        case 115:
            return (stats != nullptr)
                     ? percentInteger(stats->exscore, stats->maxPoints)
                     : 0;
        case 116:
            return (stats != nullptr)
                     ? percentAfterDot(stats->exscore, stats->maxPoints)
                     : 0;
        case 154:
            return nextRankDelta(stats, chart);
        case 420:
            return (stats != nullptr) ? stats->miss : 0;
        case 425:
            return (stats != nullptr) ? stats->comboBreak : 0;
        case 426:
            return (stats != nullptr) ? stats->pr : 0;
        case 427:
            return (stats != nullptr) ? stats->badPoor : 0;
        default:
            return 0;
    }
}

double
Lr2SelectDetailState::selectedBarGraphValue(int type) const
{
    if ((type >= 110 && type <= 115) || (type >= 140 && type <= 147)) {
        return selectedBarGraphValue(type - 100);
    }

    charts::ChartData* chart = chartDataFromVariant(chartDataValue);
    std::optional<Lr2SelectScoreStatsData> rankingStats;
    if (selectedRankingMode) {
        rankingStats = rankingScoreStatsFromVariant(itemValue);
    }
    const Lr2SelectScoreStats* selectedStatsObject =
      summaryValue.bestStatsStats();
    const Lr2SelectScoreStatsData* stats =
      rankingStats
        ? &*rankingStats
        : (selectedStatsObject->hasValues() ? &selectedStatsObject->values()
                                            : nullptr);

    switch (type) {
        case 100:
        case 102:
        case 103:
            return 0.0;
        case 5:
        case 6:
        case 7:
        case 8:
        case 9: {
            const int level =
              difficultyModelValue.playLevelForDifficulty(type - 4);
            if (level <= 0) {
                return 0.0;
            }
            return static_cast<double>(level) /
                   std::max(1, levelBarFlashThreshold(chart));
        }
        case 40:
            return (stats != nullptr)
                     ? normalized(stats->pg, stats->totalJudgements)
                     : 0.0;
        case 41:
            return (stats != nullptr)
                     ? normalized(stats->gr, stats->totalJudgements)
                     : 0.0;
        case 42:
            return (stats != nullptr)
                     ? normalized(stats->gd, stats->totalJudgements)
                     : 0.0;
        case 43:
            return (stats != nullptr)
                     ? normalized(stats->bd, stats->totalJudgements)
                     : 0.0;
        case 44:
            return (stats != nullptr)
                     ? normalized(stats->pr, stats->totalJudgements)
                     : 0.0;
        case 45:
            return (stats != nullptr)
                     ? normalized(stats->maxCombo,
                                  chartPlayableNoteCount(chart))
                     : 0.0;
        case 46:
        case 47:
            return (stats != nullptr) && stats->maxPoints > 0.0
                     ? stats->exscore / stats->maxPoints
                     : 0.0;
        default:
            return 0.0;
    }
}

void
Lr2SelectDetailState::clearScoreSummaryCache()
{
    for (const CachedScoreSummary& entry : std::as_const(scoreSummaryCache)) {
        delete entry.object;
    }
    scoreSummaryCache.clear();
}

void
Lr2SelectDetailState::ensureScoreSummaryCacheSemantics(
  bool useBeatorajaSemantics,
  bool buildScoreOptionIds)
{
    if (scoreSummaryCacheSemanticsInitialized &&
        scoreSummaryCacheUseBeatorajaSemantics == useBeatorajaSemantics &&
        scoreSummaryCacheBuildScoreOptionIds == buildScoreOptionIds) {
        return;
    }
    if (scoreSummaryCacheSemanticsInitialized) {
        clearScoreSummaryCache();
    }
    scoreSummaryCacheSemanticsInitialized = true;
    scoreSummaryCacheUseBeatorajaSemantics = useBeatorajaSemantics;
    scoreSummaryCacheBuildScoreOptionIds = buildScoreOptionIds;
}

bool
Lr2SelectDetailState::selectedIdentityMatches(
  const QString& itemKey,
  const QString& targetItemKey,
  bool rankingMode,
  int scoreGeneration,
  int listGeneration,
  bool useBeatorajaSemantics,
  bool buildScoreOptionIds,
  bool difficultyStateUsed,
  bool difficultyLampStateUsed) const
{
    return selectedRefreshMatches(itemKey,
                                  targetItemKey,
                                  rankingMode,
                                  scoreGeneration,
                                  listGeneration,
                                  useBeatorajaSemantics,
                                  buildScoreOptionIds,
                                  difficultyStateUsed,
                                  difficultyLampStateUsed);
}

bool
Lr2SelectDetailState::refreshSelectedFromVariantIdentityForIdentifier(
  const QString& itemKey,
  const QString& targetItemKey,
  bool rankingMode,
  int scoreGeneration,
  int listGeneration,
  const QVariant& item,
  const QVariant& chartData,
  const QVariantList& scoreList,
  const QString& scoreIdentifier,
  int selectedDifficulty,
  const QVariantList& difficultyCounts,
  const QVariantList& difficultyLevels,
  const QVariantList& difficultyLamps,
  bool useBeatorajaSemantics,
  bool buildScoreOptionIds,
  bool difficultyStateUsed,
  bool difficultyLampStateUsed)
{
    const bool alreadyCurrent = selectedRefreshMatches(itemKey,
                                                       targetItemKey,
                                                       rankingMode,
                                                       scoreGeneration,
                                                       listGeneration,
                                                       useBeatorajaSemantics,
                                                       buildScoreOptionIds,
                                                       difficultyStateUsed,
                                                       difficultyLampStateUsed);
    if (alreadyCurrent) {
        return false;
    }

    Lr2SelectScoreSummaryData builtScoreSummary;
    const Lr2SelectScoreSummaryData* scoreSummary = nullptr;
    const Lr2SelectScoreSummaryCacheKey scoreCacheKey =
      scoreSummaryCacheKeyForIdentifier(scoreIdentifier, scoreGeneration);
    const bool validScoreCacheKey = isValidScoreSummaryCacheKey(scoreCacheKey);
    if (!validScoreCacheKey) {
        scoreSummary =
          scoreList.isEmpty()
            ? &emptyScoreSummaryData()
            : &(builtScoreSummary = buildScoreSummaryData(
                  scoreList, useBeatorajaSemantics, buildScoreOptionIds));
    } else {
        scoreSummary = &cachedScoreSummaryData(
          scoreCacheKey, scoreList, useBeatorajaSemantics, buildScoreOptionIds);
    }
    const bool difficultyChanged =
      difficultyModelValue.setRows(difficultyCounts,
                                   difficultyLevels,
                                   difficultyLamps,
                                   selectedDifficulty,
                                   scoreSummary->lamp);

    const bool rankingModeChanged = selectedRankingMode != rankingMode;
    rememberSelectedIdentity(itemKey,
                             targetItemKey,
                             rankingMode,
                             difficultyStateUsed,
                             difficultyLampStateUsed);

    bool itemDidChange = false;
    bool chartDidChange = false;
    bool scoreDidChange = false;
    const bool refreshed = applyRefreshData(scoreGeneration,
                                            listGeneration,
                                            item,
                                            chartData,
                                            useBeatorajaSemantics,
                                            buildScoreOptionIds,
                                            *scoreSummary,
                                            itemDidChange,
                                            chartDidChange,
                                            scoreDidChange);
    if (refreshed) {
        advanceSelectedRevisions(itemDidChange,
                                 chartDidChange,
                                 scoreDidChange || rankingModeChanged ||
                                   (itemDidChange && rankingMode),
                                 difficultyChanged);
    }
    return refreshed;
}

void
Lr2SelectDetailState::clear()
{
    auto setValue = [&](auto& target, const auto& next, auto signal) {
        if (target == next) {
            return;
        }
        target = next;
        emit(this->*signal)();
    };

    setValue(
      scoreGenerationValue, -1, &Lr2SelectDetailState::scoreGenerationChanged);
    setValue(
      listGenerationValue, -1, &Lr2SelectDetailState::listGenerationChanged);
    setValue(itemValue, QVariant(), &Lr2SelectDetailState::itemChanged);
    setValue(
      chartDataValue, QVariant(), &Lr2SelectDetailState::chartDataChanged);
    clearSelectedIdentity();
    const bool hadBestStats = summaryValue.bestStatsObject() != nullptr;
    summaryValue.clearValues();
    if (hadBestStats != (summaryValue.bestStatsObject() != nullptr)) {
        emit bestStatsChanged();
    }
    setValue(currentScoreOptionIds,
             QVariant(),
             &Lr2SelectDetailState::scoreOptionIdsChanged);
    difficultyModelValue.setRows({}, {}, {});
    advanceSelectedRevisions(true, true, true, true);
}
} // namespace qml::lr2
