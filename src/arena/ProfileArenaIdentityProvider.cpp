#include "ProfileArenaIdentityProvider.h"

#include "profiles/ProfileList.h"
#include "profiles/Profile.h"

#include <utility>

namespace arena {
namespace {

auto
mapTicketFailure(profiles::ArenaTicketOperation::Error error)
  -> ArenaIdentityProvider::TicketFailure
{
    using Source = profiles::ArenaTicketOperation::Error;
    switch (error) {
        case Source::NotLoggedIn:
            return ArenaIdentityProvider::TicketFailure::NotLoggedIn;
        case Source::Network:
            return ArenaIdentityProvider::TicketFailure::Network;
        case Source::Rejected:
            return ArenaIdentityProvider::TicketFailure::Rejected;
        case Source::MalformedResponse:
            return ArenaIdentityProvider::TicketFailure::MalformedResponse;
    }
    return ArenaIdentityProvider::TicketFailure::MalformedResponse;
}

} // namespace

ProfileArenaIdentityProvider::ProfileArenaIdentityProvider(
  profiles::ProfileList* profileList,
  QObject* parent)
  : ArenaIdentityProvider(parent)
  , profileListValue(profileList)
{
    Q_ASSERT(profileList != nullptr);
    ticketOperations.reserve(1);
    connect(
      profileList, &profiles::ProfileList::mainProfileChanged, this, [this] {
          for (const auto& connection : std::as_const(profileConnections)) {
              disconnect(connection);
          }
          profileConnections.clear();
          cancelTicketOperations();
          profile.clear();
          bindActiveProfile();
          emit activeProfileChanged();
      });
    bindActiveProfile();
}

ProfileArenaIdentityProvider::~ProfileArenaIdentityProvider()
{
    if (!ticketOperations.isEmpty()) {
        cancelTicketOperations();
    }
    for (const auto& connection : std::as_const(profileConnections)) {
        disconnect(connection);
    }
}

void
ProfileArenaIdentityProvider::bindActiveProfile()
{
    const auto* profilesList = profileListValue.data();
    if (profilesList == nullptr) {
        return;
    }
    profile = profilesList->getMainProfile();
    if (!profile) {
        return;
    }
    profileConnections.push_back(
      connect(profile, &profiles::Profile::loginStateChanged, this, [this] {
          emit loginStateChanged();
      }));
    profileConnections.push_back(
      connect(profile, &profiles::Profile::onlineUserDataChanged, this, [this] {
          emit identityChanged();
      }));
    const QPointer<profiles::Profile> boundProfile(profile);
    profileConnections.push_back(
      connect(profile, &QObject::destroyed, this, [this, boundProfile] {
          if (profile == boundProfile) {
              cancelTicketOperations();
              profile.clear();
              emit loginStateChanged();
              emit identityChanged();
          }
      }));
}

auto
ProfileArenaIdentityProvider::loggedIn() const -> bool
{
    const auto* current = profile.data();
    return current != nullptr &&
           current->getLoginState() == profiles::Profile::LoginState::LoggedIn;
}

auto
ProfileArenaIdentityProvider::identity() const -> std::optional<PublicIdentity>
{
    const auto* current = profile.data();
    if (current == nullptr) {
        return std::nullopt;
    }
    const auto data = current->getOnlineUserDataValue();
    if (!data) {
        return std::nullopt;
    }
    return PublicIdentity{
        .userId = QString::number(data->userId),
        .displayName = data->username,
        .avatarUrl = data->image.isEmpty()
                       ? std::nullopt
                       : std::optional<QString>{ data->image },
    };
}

void
ProfileArenaIdentityProvider::requestTicket(quint64 requestId)
{
    if (!profile || !loggedIn()) {
        QMetaObject::invokeMethod(
          this,
          [this, requestId] {
              emit ticketFailed(requestId, TicketFailure::NotLoggedIn);
          },
          Qt::QueuedConnection);
        return;
    }
    if (!ticketOperations.isEmpty()) {
        cancelTicketOperations();
    }
    const QPointer<profiles::Profile> profileAtRequest(profile);
    auto* operation = profile->requestArenaTicket();
    ticketOperations.push_back(operation);
    connect(
      operation,
      &profiles::ArenaTicketOperation::succeeded,
      this,
      [this, operation, profileAtRequest, requestId](const QString& ticket) {
          removeTicketOperation(operation);
          if (!profile || profile != profileAtRequest) {
              return;
          }
          emit ticketReady(requestId, ticket);
      });
    connect(operation,
            &profiles::ArenaTicketOperation::failed,
            this,
            [this, operation, profileAtRequest, requestId](
              profiles::ArenaTicketOperation::Error error) {
                removeTicketOperation(operation);
                if (!profile || profile != profileAtRequest) {
                    return;
                }
                emit ticketFailed(requestId, mapTicketFailure(error));
            });
}

void
ProfileArenaIdentityProvider::removeTicketOperation(
  profiles::ArenaTicketOperation* operation)
{
    for (auto it = ticketOperations.begin(); it != ticketOperations.end();) {
        if (!*it || *it == operation) {
            it = ticketOperations.erase(it);
        } else {
            ++it;
        }
    }
}

void
ProfileArenaIdentityProvider::cancelTicketOperations()
{
    const auto operations = std::exchange(
      ticketOperations, QVector<QPointer<profiles::ArenaTicketOperation>>{});
    for (const auto& operation : operations) {
        if (auto* pending = operation.data()) {
            pending->cancel();
        }
    }
}

} // namespace arena
