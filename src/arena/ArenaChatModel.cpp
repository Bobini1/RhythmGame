#include "ArenaChatModel.h"

#include <QSet>

#include <algorithm>
#include <utility>

namespace arena {
namespace {

auto
validReplacement(const QVector<ChatMessage>& messages) -> bool
{
    if (messages.size() > MaxWireChatBacklog) {
        return false;
    }
    QSet<QString> ids;
    for (const auto& message : messages) {
        if (ids.contains(message.messageId)) {
            return false;
        }
        ids.insert(message.messageId);
    }
    return true;
}

} // namespace

ArenaChatModel::ArenaChatModel(QObject* parent)
  : QAbstractListModel(parent)
{
}

auto
ArenaChatModel::rowCount(const QModelIndex& parent) const -> int
{
    return parent.isValid() ? 0 : static_cast<int>(currentMessages.size());
}

auto
ArenaChatModel::data(const QModelIndex& index, int role) const -> QVariant
{
    if (!index.isValid() || index.parent().isValid() || index.column() != 0 ||
        index.row() < 0 || index.row() >= currentMessages.size()) {
        return {};
    }
    const auto& message = currentMessages[index.row()];
    switch (role) {
        case MessageIdRole:
            return message.messageId;
        case MemberIdRole:
            return message.authorMemberId;
        case DisplayNameRole:
            return message.authorDisplayName;
        case TextRole:
            return message.text;
        case TimestampRole:
            return message.sentAtMs;
        case SelfRole:
            return isSelf(message);
        default:
            return {};
    }
}

auto
ArenaChatModel::roleNames() const -> QHash<int, QByteArray>
{
    return { { MessageIdRole, "messageId" },     { MemberIdRole, "memberId" },
             { DisplayNameRole, "displayName" }, { TextRole, "text" },
             { TimestampRole, "timestamp" },     { SelfRole, "self" } };
}

auto
ArenaChatModel::replace(QVector<ChatMessage> messages,
                        QString selfMemberId,
                        QString roomId) -> bool
{
    if (!validReplacement(messages)) {
        return false;
    }
    const auto countChangedValue = messages.size() != currentMessages.size();
    beginResetModel();
    currentMessages = std::move(messages);
    if (roomIdValue != roomId) {
        selfMemberIds.clear();
        roomIdValue = std::move(roomId);
    }
    if (!selfMemberId.isEmpty()) {
        selfMemberIds.insert(std::move(selfMemberId));
    }
    endResetModel();
    if (countChangedValue) {
        emit countChanged();
    }
    return true;
}

auto
ArenaChatModel::containsMessage(QStringView messageId) const -> bool
{
    return std::ranges::any_of(std::as_const(currentMessages),
                               [&](const ChatMessage& message) {
                                   return message.messageId == messageId;
                               });
}

auto
ArenaChatModel::upsert(ChatMessage message) -> bool
{
    const auto found =
      std::ranges::find_if(currentMessages, [&](const ChatMessage& row) {
          return row.messageId == message.messageId;
      });
    if (found != currentMessages.end()) {
        QList<int> changedRoles;
        if (found->authorMemberId != message.authorMemberId) {
            changedRoles.push_back(MemberIdRole);
            const auto oldSelf = isSelf(*found);
            const auto newSelf = isSelf(message);
            if (oldSelf != newSelf) {
                changedRoles.push_back(SelfRole);
            }
        }
        if (found->authorDisplayName != message.authorDisplayName) {
            changedRoles.push_back(DisplayNameRole);
        }
        if (found->text != message.text) {
            changedRoles.push_back(TextRole);
        }
        if (found->sentAtMs != message.sentAtMs) {
            changedRoles.push_back(TimestampRole);
        }
        if (changedRoles.isEmpty()) {
            return false;
        }
        const auto row =
          static_cast<int>(std::distance(currentMessages.begin(), found));
        *found = std::move(message);
        emit dataChanged(index(row, 0), index(row, 0), changedRoles);
        return false;
    }

    const auto wasFull = currentMessages.size() == MaxWireChatBacklog;
    if (wasFull) {
        beginRemoveRows({}, 0, 0);
        currentMessages.removeFirst();
        endRemoveRows();
    }
    const auto row = static_cast<int>(currentMessages.size());
    beginInsertRows({}, row, row);
    currentMessages.push_back(std::move(message));
    endInsertRows();
    if (!wasFull) {
        emit countChanged();
    }
    return true;
}

auto
ArenaChatModel::remove(QStringView messageId) -> bool
{
    const auto found =
      std::ranges::find_if(currentMessages, [&](const ChatMessage& message) {
          return message.messageId == messageId;
      });
    if (found == currentMessages.end()) {
        return false;
    }
    const auto row =
      static_cast<int>(std::distance(currentMessages.begin(), found));
    beginRemoveRows({}, row, row);
    currentMessages.erase(found);
    endRemoveRows();
    emit countChanged();
    return true;
}

void
ArenaChatModel::setSelfMemberId(const QString& memberId)
{
    if (memberId.isEmpty() || selfMemberIds.contains(memberId)) {
        return;
    }
    selfMemberIds.insert(memberId);
    for (qsizetype i = 0; i < currentMessages.size(); ++i) {
        const auto& author = currentMessages[i].authorMemberId;
        if (author == memberId) {
            emit dataChanged(index(static_cast<int>(i), 0),
                             index(static_cast<int>(i), 0),
                             { SelfRole });
        }
    }
}

void
ArenaChatModel::resetSelfMemberIds()
{
    if (selfMemberIds.isEmpty() && roomIdValue.isEmpty()) {
        return;
    }
    const auto hadSelfMemberIds = !selfMemberIds.isEmpty();
    selfMemberIds.clear();
    roomIdValue.clear();
    if (hadSelfMemberIds && !currentMessages.isEmpty()) {
        emit dataChanged(index(0, 0),
                         index(static_cast<int>(currentMessages.size() - 1), 0),
                         { SelfRole });
    }
}

auto
ArenaChatModel::isSelf(const ChatMessage& message) const -> bool
{
    return selfMemberIds.contains(message.authorMemberId);
}

void
ArenaChatModel::clear()
{
    if (currentMessages.isEmpty()) {
        return;
    }
    beginResetModel();
    currentMessages.clear();
    endResetModel();
    emit countChanged();
}

} // namespace arena
