#include "ArenaOpponentTarget.h"

#include "ArenaTypes.h"

#include <QSet>

#include <algorithm>
#include <optional>
#include <utility>

namespace arena {
namespace {

struct Candidate
{
    QString memberId;
    QString displayName;
    qint64 exScore{};
    bool finished{};
};

auto
candidateFor(const LiveStandingEntry& entry, const PublicIdentity& identity)
  -> std::optional<Candidate>
{
    if (const auto* active = std::get_if<LiveActiveStanding>(&entry.state)) {
        if (!active->telemetry) {
            return std::nullopt;
        }
        return Candidate{ .memberId = entry.memberId,
                          .displayName = identity.displayName,
                          .exScore = active->telemetry->exScore,
                          .finished = false };
    }
    if (const auto* finished =
          std::get_if<LiveFinishedStanding>(&entry.state)) {
        return Candidate{ .memberId = entry.memberId,
                          .displayName = identity.displayName,
                          .exScore = finished->result.exScore,
                          .finished = true };
    }
    return std::nullopt;
}

} // namespace

ArenaOpponentTarget::ArenaOpponentTarget(QObject* parent)
  : QObject(parent)
{
}

auto
ArenaOpponentTarget::memberId() const -> const QString&
{
    return currentMemberId;
}

auto
ArenaOpponentTarget::displayName() const -> const QString&
{
    return currentDisplayName;
}

auto
ArenaOpponentTarget::exScore() const -> qint64
{
    return currentExScore;
}

auto
ArenaOpponentTarget::finished() const -> bool
{
    return currentFinished;
}

void
ArenaOpponentTarget::update(const LiveStandingsSnapshot& snapshot,
                            QStringView selfMemberId,
                            const QHash<QString, PublicIdentity>& identities)
{
    const auto sameRound = roundId == snapshot.roundId;
    if (snapshot.roundId.isEmpty() || snapshot.standingsRevision < 1 ||
        snapshot.entries.isEmpty() || snapshot.entries.size() > RoomCapacity ||
        (sameRound && snapshot.standingsRevision <= revision)) {
        return;
    }

    QVector<Candidate> candidates;
    candidates.reserve(snapshot.entries.size());
    QSet<QString> memberIds;
    for (const auto& entry : snapshot.entries) {
        const auto identity = identities.constFind(entry.memberId);
        if (entry.memberId.isEmpty() || memberIds.contains(entry.memberId) ||
            identity == identities.cend() || identity->displayName.isEmpty()) {
            return;
        }
        memberIds.insert(entry.memberId);
        if (entry.memberId == selfMemberId) {
            continue;
        }
        if (const auto candidate = candidateFor(entry, *identity)) {
            candidates.push_back(*candidate);
        }
    }

    std::optional<Candidate> selected{ std::nullopt };
    if (!candidates.isEmpty()) {
        const auto strongest = std::ranges::max_element(
          std::as_const(candidates),
          [](const Candidate& left, const Candidate& right) {
              return left.exScore < right.exScore;
          });
        selected = *strongest;
        if (sameRound && !currentMemberId.isEmpty()) {
            const auto retained = std::ranges::find_if(
              std::as_const(candidates), [&](const Candidate& candidate) {
                  return candidate.memberId == currentMemberId &&
                         candidate.exScore == strongest->exScore;
              });
            if (retained != candidates.cend()) {
                selected = *retained;
            }
        }
    }

    const auto memberIdValue = selected ? selected->memberId : QString{};
    const auto displayNameValue = selected ? selected->displayName : QString{};
    const auto exScoreValue = selected ? selected->exScore : 0;
    const auto finishedValue = selected && selected->finished;
    const auto visibleChanged = currentMemberId != memberIdValue ||
                                currentDisplayName != displayNameValue ||
                                currentExScore != exScoreValue ||
                                currentFinished != finishedValue;

    currentMemberId = memberIdValue;
    currentDisplayName = displayNameValue;
    currentExScore = exScoreValue;
    currentFinished = finishedValue;
    roundId = snapshot.roundId;
    revision = snapshot.standingsRevision;
    if (visibleChanged) {
        emit changed();
    }
}

void
ArenaOpponentTarget::clear()
{
    const auto visibleChanged = !currentMemberId.isEmpty() ||
                                !currentDisplayName.isEmpty() ||
                                currentExScore != 0 || currentFinished;
    currentMemberId.clear();
    currentDisplayName.clear();
    currentExScore = 0;
    currentFinished = false;
    roundId.clear();
    revision = 0;
    if (visibleChanged) {
        emit changed();
    }
}

} // namespace arena
