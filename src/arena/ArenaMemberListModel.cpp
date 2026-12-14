#include "ArenaMemberListModel.h"

#include <QSet>

#include <algorithm>
#include <utility>

namespace arena {
namespace {

auto
inventoryStateName(InventoryState state) -> QString
{
    switch (state) {
        case InventoryState::Missing:
            return QStringLiteral("missing");
        case InventoryState::Syncing:
            return QStringLiteral("syncing");
        case InventoryState::Ready:
            return QStringLiteral("ready");
    }
    return {};
}

auto
roundStateName(MemberRoundState state) -> QString
{
    switch (state) {
        case MemberRoundState::Eligible:
            return QStringLiteral("eligible");
        case MemberRoundState::Waiting:
            return QStringLiteral("waiting");
        case MemberRoundState::Probing:
            return QStringLiteral("probing");
        case MemberRoundState::Loading:
            return QStringLiteral("loading");
        case MemberRoundState::Loaded:
            return QStringLiteral("loaded");
        case MemberRoundState::Playing:
            return QStringLiteral("playing");
    }
    return {};
}

auto
uniqueMemberIds(const QVector<Member>& members) -> bool
{
    QSet<QString> ids;
    for (const auto& member : members) {
        if (ids.contains(member.memberId)) {
            return false;
        }
        ids.insert(member.memberId);
    }
    return true;
}

} // namespace

ArenaMemberListModel::ArenaMemberListModel(QObject* parent)
  : QAbstractListModel(parent)
{
}

auto
ArenaMemberListModel::rowCount(const QModelIndex& parent) const -> int
{
    return parent.isValid() ? 0 : static_cast<int>(currentMembers.size());
}

auto
ArenaMemberListModel::data(const QModelIndex& index, int role) const -> QVariant
{
    if (!index.isValid() || index.parent().isValid() || index.column() != 0 ||
        index.row() < 0 || index.row() >= currentMembers.size()) {
        return {};
    }
    const auto& member = currentMembers[index.row()];
    switch (role) {
        case MemberIdRole:
            return member.memberId;
        case DisplayNameRole:
            return member.identity.displayName;
        case AvatarUrlRole:
            return member.identity.avatarUrl.value_or(QString{});
        case ConnectedRole:
            return member.status == MemberStatus::Connected;
        case OwnerRole:
            return ownerMemberIdValue && member.memberId == *ownerMemberIdValue;
        case SelfRole:
            return member.memberId == selfMemberIdValue;
        case LobbyWinsRole:
            return member.lobbyWins;
        case ReadyRole:
            return member.ready;
        case InventoryStateRole:
            return inventoryStateName(member.inventoryState);
        case InventoryRevisionRole:
            return member.inventoryRevision;
        case AvailabilityAppliedRevisionRole:
            return member.availabilityAppliedRevision;
        case RoundStateRole:
            return roundStateName(member.roundState);
        default:
            return {};
    }
}

auto
ArenaMemberListModel::roleNames() const -> QHash<int, QByteArray>
{
    return {
        { MemberIdRole, "memberId" },
        { DisplayNameRole, "displayName" },
        { AvatarUrlRole, "avatarUrl" },
        { ConnectedRole, "connected" },
        { OwnerRole, "owner" },
        { SelfRole, "self" },
        { LobbyWinsRole, "lobbyWins" },
        { ReadyRole, "ready" },
        { InventoryStateRole, "inventoryState" },
        { InventoryRevisionRole, "inventoryRevision" },
        { AvailabilityAppliedRevisionRole, "availabilityAppliedRevision" },
        { RoundStateRole, "roundState" },
    };
}

auto
ArenaMemberListModel::displayNameForMemberId(QStringView memberId) const
  -> QString
{
    const auto found = std::ranges::find_if(
      std::as_const(currentMembers),
      [&](const Member& member) { return member.memberId == memberId; });
    return found == currentMembers.cend() ? QString{}
                                          : found->identity.displayName;
}

auto
ArenaMemberListModel::replace(QVector<Member> members,
                              std::optional<QString> ownerMemberId,
                              QString selfMemberId) -> bool
{
    if (!uniqueMemberIds(members)) {
        return false;
    }
    const auto countChangedValue = members.size() != currentMembers.size();
    beginResetModel();
    currentMembers = std::move(members);
    ownerMemberIdValue = std::move(ownerMemberId);
    selfMemberIdValue = std::move(selfMemberId);
    endResetModel();
    if (countChangedValue) {
        emit countChanged();
    }
    return true;
}

void
ArenaMemberListModel::upsert(Member member)
{
    const auto found =
      std::ranges::find_if(currentMembers, [&](const Member& row) {
          return row.memberId == member.memberId;
      });
    if (found == currentMembers.end()) {
        const auto row = static_cast<int>(currentMembers.size());
        beginInsertRows({}, row, row);
        currentMembers.push_back(std::move(member));
        endInsertRows();
        emit countChanged();
        return;
    }

    QList<int> changedRoles;
    if (found->identity.displayName != member.identity.displayName) {
        changedRoles.push_back(DisplayNameRole);
    }
    if (found->identity.avatarUrl != member.identity.avatarUrl) {
        changedRoles.push_back(AvatarUrlRole);
    }
    if (found->status != member.status) {
        changedRoles.push_back(ConnectedRole);
    }
    if (found->lobbyWins != member.lobbyWins) {
        changedRoles.push_back(LobbyWinsRole);
    }
    if (found->ready != member.ready) {
        changedRoles.push_back(ReadyRole);
    }
    if (found->inventoryState != member.inventoryState) {
        changedRoles.push_back(InventoryStateRole);
    }
    if (found->inventoryRevision != member.inventoryRevision) {
        changedRoles.push_back(InventoryRevisionRole);
    }
    if (found->availabilityAppliedRevision !=
        member.availabilityAppliedRevision) {
        changedRoles.push_back(AvailabilityAppliedRevisionRole);
    }
    if (found->roundState != member.roundState) {
        changedRoles.push_back(RoundStateRole);
    }
    if (changedRoles.isEmpty()) {
        // userId is intentionally not a visible role, but retain the latest
        // authoritative value in the owned row.
        found->identity.userId = std::move(member.identity.userId);
        return;
    }
    const auto row =
      static_cast<int>(std::distance(currentMembers.begin(), found));
    *found = std::move(member);
    emit dataChanged(index(row, 0), index(row, 0), changedRoles);
}

auto
ArenaMemberListModel::remove(QStringView memberId) -> bool
{
    const auto found =
      std::ranges::find_if(currentMembers, [&](const Member& member) {
          return member.memberId == memberId;
      });
    if (found == currentMembers.end()) {
        return false;
    }
    const auto row =
      static_cast<int>(std::distance(currentMembers.begin(), found));
    beginRemoveRows({}, row, row);
    currentMembers.erase(found);
    endRemoveRows();
    emit countChanged();
    return true;
}

void
ArenaMemberListModel::setOwnerMemberId(std::optional<QString> memberId)
{
    if (ownerMemberIdValue == memberId) {
        return;
    }
    const auto old = ownerMemberIdValue;
    ownerMemberIdValue = std::move(memberId);
    for (qsizetype i = 0; i < currentMembers.size(); ++i) {
        const auto& id = currentMembers[i].memberId;
        if ((old && id == *old) ||
            (ownerMemberIdValue && id == *ownerMemberIdValue)) {
            emit dataChanged(index(static_cast<int>(i), 0),
                             index(static_cast<int>(i), 0),
                             { OwnerRole });
        }
    }
}

void
ArenaMemberListModel::setSelfMemberId(QString memberId)
{
    if (selfMemberIdValue == memberId) {
        return;
    }
    const auto old = selfMemberIdValue;
    selfMemberIdValue = std::move(memberId);
    for (qsizetype i = 0; i < currentMembers.size(); ++i) {
        const auto& id = currentMembers[i].memberId;
        if (id == old || id == selfMemberIdValue) {
            emit dataChanged(index(static_cast<int>(i), 0),
                             index(static_cast<int>(i), 0),
                             { SelfRole });
        }
    }
}

void
ArenaMemberListModel::clear()
{
    if (currentMembers.isEmpty()) {
        ownerMemberIdValue.reset();
        selfMemberIdValue.clear();
        return;
    }
    beginResetModel();
    currentMembers.clear();
    ownerMemberIdValue.reset();
    selfMemberIdValue.clear();
    endResetModel();
    emit countChanged();
}

} // namespace arena
