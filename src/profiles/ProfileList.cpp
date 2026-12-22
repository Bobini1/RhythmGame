//
// Created by bobini on 30.09.23.
//

#include "ProfileList.h"

#include "support/QStringToPath.h"
#include "support/PathToUtfString.h"
#include "support/UtfStringToPath.h"

#include <QQmlEngine>
#include <utility>
#include <spdlog/spdlog.h>
#include <QUuid>

void
profiles::ProfileList::saveMainProfile()
{
    auto statement =
      songDb->createStatement("INSERT OR REPLACE INTO properties(key, value) "
                              "VALUES('main_profile', :value)");
    const auto relativePath = support::pathToUtfString(
      relative(mainProfile->getPath(), profilesFolder));
    statement.bind(":value", relativePath);
    statement.execute();
}
void
profiles::ProfileList::saveActiveProfiles()
{
    if ((battleProfiles.player1Profile == nullptr) ||
        (battleProfiles.player2Profile == nullptr)) {
        setBattleActive(/*active=*/false);
    }
    auto statement =
      songDb->createStatement("INSERT OR REPLACE INTO properties(key, value) "
                              "VALUES('active_profiles', :value)");
    auto activeProfilesString = std::string{};
    if (battleProfiles.player1Profile != nullptr) {
        activeProfilesString += support::pathToUtfString(
          relative(battleProfiles.player1Profile->getPath(), profilesFolder));
    }
    activeProfilesString += ":";
    if (battleProfiles.player2Profile != nullptr) {
        activeProfilesString += support::pathToUtfString(
          relative(battleProfiles.player2Profile->getPath(), profilesFolder));
    }
    statement.bind(":value", activeProfilesString);
    statement.execute();
}

profiles::ProfileList::ProfileList(
  std::filesystem::path initialMainDbPath,
  db::SqliteCppDb* initialSongDb,
  const QMap<QString, themes::ThemeFamily>& initialThemeFamilies,
  std::filesystem::path initialProfilesFolder,
  QList<QString> initialAssetsPaths,
  QNetworkAccessManager* initialNetworkAccessManager,
  library::SongAssetStore* initialSongAssetStore,
  QObject* parent)
  : QObject(parent)
  , profilesFolder(std::move(initialProfilesFolder))
  , mainDbPath(std::move(initialMainDbPath))
  , songDb(initialSongDb)
  , themeFamilies(initialThemeFamilies)
  , assetsPaths(std::move(initialAssetsPaths))
  , networkAccessManager(initialNetworkAccessManager)
  , songAssetStore(initialSongAssetStore)
{
    if (!exists(this->profilesFolder)) {
        create_directory(this->profilesFolder);
    }
    if (!is_directory(this->profilesFolder)) {
        throw std::runtime_error("profiles folder is not a directory");
    }
    for (const auto& entry :
         std::filesystem::directory_iterator(this->profilesFolder)) {
        if (entry.is_directory()) {
            try {
                auto* profile =
                  new profiles::Profile(this->mainDbPath,
                                        entry.path() / "profile.sqlite",
                                        initialThemeFamilies,
                                        this->assetsPaths,
                                        initialNetworkAccessManager,
                                        initialSongAssetStore,
                                        this);
                QQmlEngine::setObjectOwnership(profile,
                                               QQmlEngine::CppOwnership);
                profiles.append(profile);
            } catch (const std::exception& e) {
                spdlog::error("Failed to load profile {}: {}",
                              entry.path().string(),
                              e.what());
            }
        }
    }
    if (profiles.empty()) {
        spdlog::info("No profiles found, creating default profile");
        if (auto* profile = createProfile(); profile == nullptr) {
            throw std::runtime_error("Failed to create default profile");
        }
    }

    const auto dbActiveProfiles =
      initialSongDb
        ->createStatement(
          "SELECT value FROM properties WHERE key = 'active_profiles'")
        .executeAndGet<std::string>()
        .value_or(":");
    if (std::ranges::find(dbActiveProfiles, ':') != dbActiveProfiles.end()) {
        if (const auto firstProfile =
              dbActiveProfiles.substr(0, dbActiveProfiles.find(':'));
            !firstProfile.empty()) {
            for (auto* profile : profiles) {
                if (profile->getPath() == this->profilesFolder / firstProfile) {
                    battleProfiles.setPlayer1Profile(profile);
                    break;
                }
            }
        }
        if (const auto secondProfile =
              dbActiveProfiles.substr(dbActiveProfiles.find(':') + 1);
            !secondProfile.empty()) {
            for (auto* profile : profiles) {
                if (profile->getPath() ==
                    this->profilesFolder / secondProfile) {
                    battleProfiles.setPlayer2Profile(profile);
                    break;
                }
            }
        }
    }

    const auto dbCurrentProfile =
      initialSongDb
        ->createStatement(
          "SELECT value FROM properties WHERE key = 'main_profile'")
        .executeAndGet<std::string>();
    if (!dbCurrentProfile.has_value()) {
        setMainProfile(profiles[0]);
    } else {
        const auto profilePath =
          support::utfStringToPath(dbCurrentProfile.value());
        const auto absoluteProfilePath = this->profilesFolder / profilePath;
        for (auto* profile : profiles) {
            if (profile->getPath() == absoluteProfilePath) {
                setMainProfile(profile);
                break;
            }
        }
        if (mainProfile == nullptr) {
            setMainProfile(profiles[0]);
        }
    }

    connect(&battleProfiles,
            &BattleProfiles::player1ProfileChanged,
            this,
            &ProfileList::saveActiveProfiles);
    connect(&battleProfiles,
            &BattleProfiles::player2ProfileChanged,
            this,
            &ProfileList::saveActiveProfiles);
}
auto
profiles::ProfileList::createProfile() -> profiles::Profile*
{
    try {
        auto* profile = new profiles::Profile(
          this->mainDbPath,
          profilesFolder / QUuid::createUuid().toString().toStdString() /
            "profile.sqlite",
          themeFamilies,
          assetsPaths,
          networkAccessManager,
          songAssetStore,
          this);
        QQmlEngine::setObjectOwnership(profile, QQmlEngine::CppOwnership);
        profiles.append(profile);
        emit profilesChanged();
        return profile;
    } catch (const std::exception& e) {
        spdlog::error("Failed to create profile: {}", e.what());
        return nullptr;
    }
}

void
profiles::ProfileList::removeProfile(profiles::Profile* profile)
{
    if (profile == nullptr) {
        return;
    }
    const auto index = profiles.indexOf(profile);
    if (index < 0) {
        return;
    }
    if (profiles.size() == 1) {
        auto* currentProfile = createProfile();
        if (currentProfile == nullptr) {
            return;
        }
    }
    profiles.remove(index);
    if (profile == mainProfile) {
        setMainProfile(profiles[0]);
    }
    if (battleProfiles.player1Profile == profile) {
        battleProfiles.setPlayer1Profile(nullptr);
    }
    if (battleProfiles.player2Profile == profile) {
        battleProfiles.setPlayer2Profile(nullptr);
    }
    auto guid = profile->getGuid();
    profile->deleteLater();
    // We should delete the profile after the profile object (with a db
    // connection) is destroyed.
    connect(
      profile,
      &profiles::Profile::destroyed,
      this,
      [path = profile->getPath().parent_path(), guid = std::move(guid), this] {
          auto ec = std::error_code{};
          remove_all(path, ec);
          if (ec) {
              spdlog::error("Failed to remove profile: {}", ec.message());
          }

          auto* job = new QKeychain::DeletePasswordJob(
            profiles::Profile::keychainService(), this);
          job->setKey(profiles::Profile::credentialKey(guid));
          job->start();
      });
    emit profilesChanged();
}
void
profiles::ProfileList::setMainProfile(profiles::Profile* profile)
{
    if (profile == nullptr || profile == mainProfile) {
        return;
    }
    if (!profiles.contains(profile)) {
        spdlog::warn("ProfileList::setMainProfile: Profile is not in the list "
                     "of profiles. Probably being deleted.");
        return;
    }
    mainProfile = profile;
    saveMainProfile();
    emit mainProfileChanged();
}
auto
profiles::ProfileList::getMainProfile() const -> profiles::Profile*
{
    return mainProfile;
}
auto
profiles::ProfileList::getBattleProfiles() -> BattleProfiles*
{
    return &battleProfiles;
}
auto
profiles::ProfileList::getBattleActive() const -> bool
{
    return battleActive;
}
void
profiles::ProfileList::setBattleActive(bool active)
{
    if (active && !battleAllowed) {
        return;
    }
    if (active == battleActive) {
        return;
    }
    if (active && !((battleProfiles.player1Profile != nullptr) &&
                    (battleProfiles.player2Profile != nullptr))) {
        spdlog::warn("Can't start battle mode before setting battle profiles");
        return;
    }
    battleActive = active;
    emit battleActiveChanged();
}

auto
profiles::ProfileList::getBattleAllowed() const -> bool
{
    return battleAllowed;
}

void
profiles::ProfileList::setBattleAllowed(bool allowed)
{
    if (battleAllowed == allowed) {
        return;
    }
    battleAllowed = allowed;
    if (!allowed) {
        setBattleActive(false);
    }
    emit battleAllowedChanged();
}

void
profiles::BattleProfiles::setPlayer1Profile(profiles::Profile* profile)
{
    if (profile == player1Profile ||
        (profile == player2Profile && (profile != nullptr))) {
        return;
    }
    player1Profile = profile;
    emit player1ProfileChanged();
}
auto
profiles::BattleProfiles::getPlayer1Profile() const -> profiles::Profile*
{
    return player1Profile;
}
void
profiles::BattleProfiles::setPlayer2Profile(profiles::Profile* profile)
{
    if (profile == player2Profile ||
        (profile == player1Profile && (profile != nullptr))) {
        return;
    }
    player2Profile = profile;
    emit player2ProfileChanged();
}

auto
profiles::BattleProfiles::getPlayer2Profile() const -> profiles::Profile*
{
    return player2Profile;
}

void
profiles::ProfileList::reloadThemes(
  const QMap<QString, themes::ThemeFamily>& families)
{
    themeFamilies = families;
    for (auto* profile : std::as_const(profiles)) {
        profile->reloadThemes(families);
    }
}

auto
profiles::ProfileList::getProfiles() -> const QList<profiles::Profile*>&
{
    return profiles;
}

auto
profiles::ProfileList::at(const int index) const -> profiles::Profile*
{
    return profiles.value(index);
}
