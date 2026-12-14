#pragma once

#include "ArenaIdentityProvider.h"

#include <QMetaObject>
#include <QPointer>
#include <QVector>

namespace profiles {
class ProfileList;
class ArenaTicketOperation;
class Profile;
} // namespace profiles

namespace arena {

class ProfileArenaIdentityProvider final : public ArenaIdentityProvider
{
    Q_OBJECT
  public:
    explicit ProfileArenaIdentityProvider(
      profiles::ProfileList* profileList,
      QObject* parent = nullptr);
    ~ProfileArenaIdentityProvider() override;

    [[nodiscard]] auto loggedIn() const -> bool override;
    [[nodiscard]] auto identity() const
      -> std::optional<PublicIdentity> override;
    void requestTicket(quint64 requestId) override;

  private:
    QPointer<profiles::ProfileList> m_profileList;
    QPointer<profiles::Profile> m_profile;
    QVector<QMetaObject::Connection> m_profileConnections{};
    QVector<QPointer<profiles::ArenaTicketOperation>>
      m_ticketOperations{};

    void bindActiveProfile();
    void cancelTicketOperations();
    void removeTicketOperation(
      profiles::ArenaTicketOperation* operation);
};

} // namespace arena
