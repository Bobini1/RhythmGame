//
// Created by bobini on 30.09.23.
//

#ifndef RHYTHMGAME_PROFILELIST_H
#define RHYTHMGAME_PROFILELIST_H

#include "profiles/Profile.h"

#include <qproperty.h>

namespace themes {
class ThemeFamily;
} // namespace themes
namespace profiles {

/**
 * @brief The profiles used in battle mode.
 * @details This class contains the two profiles used in battle mode.
 * You need to set both profiles before setting ProfileList::battleActive.
 */
class BattleProfiles : public QObject
{
    Q_OBJECT

    Q_PROPERTY(profiles::Profile* player1Profile READ getPlayer1Profile
                 WRITE setPlayer1Profile NOTIFY player1ProfileChanged FINAL)
    Q_PROPERTY(profiles::Profile* player2Profile READ getPlayer2Profile
                 WRITE setPlayer2Profile NOTIFY player2ProfileChanged FINAL)

    profiles::Profile* player1Profile{};
    profiles::Profile* player2Profile{};

    friend class ProfileList;

  public:
    void setPlayer1Profile(profiles::Profile* profile);
    auto getPlayer1Profile() const -> profiles::Profile*;

    void setPlayer2Profile(profiles::Profile* profile);
    auto getPlayer2Profile() const -> profiles::Profile*;

  signals:
    void player1ProfileChanged();
    void player2ProfileChanged();
};

/**
 * @brief The list of local profiles.
 * @details Besides listing all local profiles, this class also contains the
 * list of active profiles (for battle mode) and the main profile, used to
 * select themes and theme settings.
 */
class ProfileList final : public QObject
{
    Q_OBJECT
    /**
     * @brief The profile that is used to select themes and theme settings.
     * Never null.
     * @details It also specifies the shared settings in battle mode.
     * The main profile does not need to be assigned to P1 or P2.
     */
    Q_PROPERTY(profiles::Profile* mainProfile READ getMainProfile WRITE
                 setMainProfile NOTIFY mainProfileChanged FINAL)
    /**
     * @brief The profiles used in battle mode.
     * @see battleActive
     */
    Q_PROPERTY(profiles::BattleProfiles* battleProfiles READ
                 getBattleProfiles CONSTANT FINAL)
    /**
     * @brief The list of all available profiles.
     */
    Q_PROPERTY(QList<profiles::Profile*> profiles READ getProfiles
                 NOTIFY profilesChanged FINAL)
    /**
     * @brief Launch SP charts in battle mode with two profiles.
     * @details Both battleProfiles.player1Profile and
     * battleProfiles.player2Profile must be set before enabling battle.
     */
    Q_PROPERTY(bool battleActive READ getBattleActive WRITE setBattleActive
                 NOTIFY battleActiveChanged FINAL)
    Q_PROPERTY(bool battleAllowed READ getBattleAllowed NOTIFY
                 battleAllowedChanged FINAL)

    std::filesystem::path profilesFolder;
    std::filesystem::path mainDbPath;
    QList<profiles::Profile*> profiles;
    db::SqliteCppDb* songDb;
    QMap<QString, themes::ThemeFamily> themeFamilies;
    profiles::Profile* mainProfile{};
    BattleProfiles battleProfiles;
    bool battleActive{};
    bool battleAllowed{ true };
    QList<QString> assetsPaths;
    QNetworkAccessManager* networkAccessManager;
    library::SongAssetStore* songAssetStore;

    void saveMainProfile();
    void saveActiveProfiles();

  public:
    explicit ProfileList(std::filesystem::path mainDbPath,
                         db::SqliteCppDb* songDb,
                         const QMap<QString, themes::ThemeFamily>& themeFamilies,
                         std::filesystem::path profilesFolder,
                         QList<QString> assetsPaths,
                         QNetworkAccessManager* networkAccessManager,
                         library::SongAssetStore* songAssetStore,
                         QObject* parent = nullptr);
    auto getProfiles() -> const QList<profiles::Profile*>&;

    Q_INVOKABLE profiles::Profile* at(int index) const;
    Q_INVOKABLE profiles::Profile* createProfile();
    /**
     * @brief Remove the selected profile, completely deleting it.
     * @warning Be careful.
     */
    Q_INVOKABLE void removeProfile(profiles::Profile* profile);
    void setMainProfile(profiles::Profile* profile);
    auto getMainProfile() const -> profiles::Profile*;

    auto getBattleProfiles() -> BattleProfiles*;

    auto getBattleActive() const -> bool;
    void setBattleActive(bool active);
    [[nodiscard]] auto getBattleAllowed() const -> bool;
    void setBattleAllowed(bool allowed);

  signals:
    void mainProfileChanged();
    void profilesChanged();
    void battleActiveChanged();
    void battleAllowedChanged();
};
} // namespace profiles

#endif // RHYTHMGAME_PROFILELIST_H
