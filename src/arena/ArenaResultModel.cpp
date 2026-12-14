#include "ArenaResultModel.h"

#include "ArenaTypes.h"

#include <QHash>

#include <algorithm>
#include <utility>

namespace arena {

ArenaResultModel::ArenaResultModel(QObject* parent)
  : QObject(parent)
  , currentStandings(this)
{
}

auto
ArenaResultModel::finalized() const -> bool
{
    return finalizedValue;
}

auto
ArenaResultModel::roundId() const -> const QString&
{
    return roundIdValue;
}

auto
ArenaResultModel::resultRevision() const -> qint64
{
    return resultRevisionValue;
}

auto
ArenaResultModel::participantCount() const -> int
{
    return participantCountValue;
}

auto
ArenaResultModel::winnerMemberIds() const -> const QStringList&
{
    return currentWinnerMemberIds;
}

auto
ArenaResultModel::winnerNames() const -> const QStringList&
{
    return currentWinnerNames;
}

auto
ArenaResultModel::localRank() const -> int
{
    return currentLocalRank;
}

auto
ArenaResultModel::localDnf() const -> bool
{
    return currentLocalDnf;
}

auto
ArenaResultModel::localWinner() const -> bool
{
    return localWinnerValue;
}

auto
ArenaResultModel::selectionTitle() const -> const QString&
{
    return selectionTitleValue;
}

auto
ArenaResultModel::selectionOptionsSummary() const -> const QString&
{
    return selectionOptionsSummaryValue;
}

auto
ArenaResultModel::standings() -> ArenaStandingsModel*
{
    return &currentStandings;
}

auto
ArenaResultModel::setPending(QString roundId,
                             int participantCount,
                             QString selectionTitle,
                             QString selectionOptionsSummary,
                             bool localDnf) -> bool
{
    if (roundId.isEmpty() || participantCount < 1 ||
        participantCount > RoomCapacity ||
        (!roundIdValue.isEmpty() &&
         (finalizedValue || roundIdValue != roundId))) {
        return false;
    }
    if (!roundIdValue.isEmpty() && participantCountValue == participantCount &&
        selectionTitleValue == selectionTitle &&
        selectionOptionsSummaryValue == selectionOptionsSummary &&
        currentLocalDnf == localDnf) {
        return false;
    }

    const auto generation = ++mutationGeneration;
    finalizedValue = false;
    roundIdValue = std::move(roundId);
    resultRevisionValue = 0;
    participantCountValue = participantCount;
    currentWinnerMemberIds.clear();
    currentWinnerNames.clear();
    currentLocalRank = 0;
    currentLocalDnf = localDnf;
    localWinnerValue = false;
    selectionTitleValue = std::move(selectionTitle);
    selectionOptionsSummaryValue = std::move(selectionOptionsSummary);
    currentStandings.clear();
    if (generation != mutationGeneration) {
        return true;
    }
    emit changed();
    return true;
}

auto
ArenaResultModel::replaceFinal(const RoundResultSnapshot& snapshot,
                               QStringView localMemberId,
                               QString selectionOptionsSummary) -> bool
{
    if (!roundIdValue.isEmpty() && !finalizedValue &&
        roundIdValue != snapshot.roundId) {
        return false;
    }
    if (!roundIdValue.isEmpty() && finalizedValue &&
        snapshot.resultRevision <= resultRevisionValue) {
        return false;
    }

    ArenaStandingsModel validatedStandings;
    if (!validatedStandings.replaceFinal(snapshot)) {
        return false;
    }

    QHash<QString, QString> namesByMemberId;
    namesByMemberId.reserve(snapshot.entries.size());
    int localRankValue = 0;
    bool localDnfValue = false;
    for (const auto& entry : snapshot.entries) {
        namesByMemberId.insert(entry.memberId, entry.identity.displayName);
        if (entry.memberId != localMemberId) {
            continue;
        }
        if (const auto* finished =
              std::get_if<FinalFinishedStanding>(&entry.state)) {
            localRankValue = finished->rank;
        } else if (std::get_if<FinalDnfStanding>(&entry.state) != nullptr) {
            localDnfValue = true;
        }
    }

    QStringList winnerMemberIdsValue;
    QStringList winnerNamesValue;
    winnerMemberIdsValue.reserve(snapshot.winnerMemberIds.size());
    winnerNamesValue.reserve(snapshot.winnerMemberIds.size());
    for (const auto& winnerId : snapshot.winnerMemberIds) {
        const auto name = namesByMemberId.constFind(winnerId);
        if (name == namesByMemberId.cend()) {
            return false;
        }
        winnerMemberIdsValue.push_back(winnerId);
        winnerNamesValue.push_back(*name);
    }

    const auto oldFinalized = finalizedValue;
    const auto oldRoundId = roundIdValue;
    const auto oldResultRevision = resultRevisionValue;
    const auto oldParticipantCount = participantCountValue;
    const auto oldWinnerMemberIds = currentWinnerMemberIds;
    const auto oldWinnerNames = currentWinnerNames;
    const auto oldLocalRank = currentLocalRank;
    const auto oldLocalDnf = currentLocalDnf;
    const auto oldLocalWinner = localWinnerValue;
    const auto oldSelectionTitle = selectionTitleValue;
    const auto oldSelectionOptionsSummary = selectionOptionsSummaryValue;
    const auto generation = ++mutationGeneration;
    finalizedValue = true;
    roundIdValue = snapshot.roundId;
    resultRevisionValue = snapshot.resultRevision;
    participantCountValue = snapshot.participantCount;
    currentWinnerMemberIds = std::move(winnerMemberIdsValue);
    currentWinnerNames = std::move(winnerNamesValue);
    currentLocalRank = localRankValue;
    currentLocalDnf = localDnfValue;
    localWinnerValue = std::ranges::any_of(
      std::as_const(currentWinnerMemberIds),
      [&](const QString& winnerId) { return winnerId == localMemberId; });
    selectionTitleValue = snapshot.selection.title;
    selectionOptionsSummaryValue = std::move(selectionOptionsSummary);
    if (!currentStandings.replaceFinal(snapshot)) {
        finalizedValue = oldFinalized;
        roundIdValue = oldRoundId;
        resultRevisionValue = oldResultRevision;
        participantCountValue = oldParticipantCount;
        currentWinnerMemberIds = oldWinnerMemberIds;
        currentWinnerNames = oldWinnerNames;
        currentLocalRank = oldLocalRank;
        currentLocalDnf = oldLocalDnf;
        localWinnerValue = oldLocalWinner;
        selectionTitleValue = oldSelectionTitle;
        selectionOptionsSummaryValue = oldSelectionOptionsSummary;
        return false;
    }
    if (generation != mutationGeneration) {
        return true;
    }
    emit changed();
    return true;
}

void
ArenaResultModel::clear()
{
    if (!finalizedValue && roundIdValue.isEmpty() && resultRevisionValue == 0 &&
        participantCountValue == 0 && currentWinnerMemberIds.isEmpty() &&
        currentWinnerNames.isEmpty() && currentLocalRank == 0 &&
        !currentLocalDnf && !localWinnerValue &&
        selectionTitleValue.isEmpty() &&
        selectionOptionsSummaryValue.isEmpty() &&
        currentStandings.rowCount() == 0) {
        return;
    }

    const auto generation = ++mutationGeneration;
    finalizedValue = false;
    roundIdValue.clear();
    resultRevisionValue = 0;
    participantCountValue = 0;
    currentWinnerMemberIds.clear();
    currentWinnerNames.clear();
    currentLocalRank = 0;
    currentLocalDnf = false;
    localWinnerValue = false;
    selectionTitleValue.clear();
    selectionOptionsSummaryValue.clear();
    currentStandings.clear();
    if (generation != mutationGeneration) {
        return;
    }
    emit changed();
}

} // namespace arena
