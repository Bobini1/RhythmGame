//
// Created by PC on 08/05/2025.
//

#include "Rg.h"

namespace qml {
Rg::Rg(
  app::ProgramSettings* programSettings,
  input::InputTranslator* inputTranslator,
  gameplay::ChartLoader* chartLoader,
  library::RootSongFoldersConfig* rootSongFoldersConfig,
  library::SongFolderFactory* songFolderFactory,
  library::SongDirectoryFilePathFetcher* songDirectoryFilePathFetcher,
  platform::FileQuery* fileQuery,
  themes::Themes* themes,
  input::GamepadManager* gamepadManager,
  profiles::ProfileList* profileList,
  arena::ArenaSession* arenaSession,
  arena::ArenaSession* arenaDirectorySession,
  library::Tables* tables,
  app::Languages* languages,
  audio::AudioEngine* audioEngine,
  online::OnlineScores* onlineScores,
  library::SongAssetStore* songAssets,
  QObject* parent)
  : QObject(parent)
  , programSettings(programSettings)
  , inputTranslator(inputTranslator)
  , chartLoader(chartLoader)
  , rootSongFoldersConfig(rootSongFoldersConfig)
  , songFolderFactory(songFolderFactory)
  , songDirectoryFilePathFetcher(songDirectoryFilePathFetcher)
  , fileQuery(fileQuery)
  , themes(themes)
  , gamepadManager(gamepadManager)
  , profileList(profileList)
  , arenaSession(arenaSession)
  , arenaDirectorySession(arenaDirectorySession)
  , tables(tables)
  , languages(languages)
  , audioEngine(audioEngine)
  , onlineScores(onlineScores)
  , songAssets(songAssets)
{
    for (auto* session : { arenaSession, arenaDirectorySession }) {
        if (!session)
            continue;
        connect(session,
                &arena::ArenaSession::activeChanged,
                this,
                &Rg::arenaActivityChanged);
        connect(session,
                &arena::ArenaSession::stateChanged,
                this,
                &Rg::arenaActivityChanged);
        connect(session,
                &arena::ArenaSession::directoryReadyChanged,
                this,
                &Rg::arenaActivityChanged);
        connect(session->getRooms(),
                &arena::ArenaRoomListModel::countChanged,
                this,
                &Rg::arenaActivityChanged);
    }
}

auto
Rg::arenaRoomCount() const -> int
{
    auto* session = arenaSession && arenaSession->getActive()
                      ? arenaSession
                      : arenaDirectorySession;
    if (!session || !session->getDirectoryReady() ||
        (session->getState() != arena::ArenaSession::State::Browsing &&
         session->getState() != arena::ArenaSession::State::InRoom))
        return -1;
    return session->getRooms()->rowCount();
}
Rg*
Rg::create(QQmlEngine* qmlEngine, QJSEngine*)
{
    QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
    return instance;
}
} // namespace qml
