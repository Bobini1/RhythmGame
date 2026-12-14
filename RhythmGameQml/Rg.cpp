//
// Created by PC on 08/05/2025.
//

#include "Rg.h"

namespace qml {
Rg::Rg(
  app::ProgramSettings* initialProgramSettings,
  input::InputTranslator* initialInputTranslator,
  gameplay::ChartLoader* initialChartLoader,
  library::RootSongFoldersConfig* initialRootSongFoldersConfig,
  library::SongFolderFactory* initialSongFolderFactory,
  library::SongDirectoryFilePathFetcher* initialSongDirectoryFilePathFetcher,
  platform::FileQuery* initialFileQuery,
  themes::Themes* initialThemes,
  input::GamepadManager* initialGamepadManager,
  profiles::ProfileList* initialProfileList,
  arena::ArenaSession* initialArenaSession,
  arena::ArenaSession* initialArenaDirectorySession,
  library::Tables* initialTables,
  app::Languages* initialLanguages,
  audio::AudioEngine* initialAudioEngine,
  online::OnlineScores* initialOnlineScores,
  library::SongAssetStore* initialSongAssets,
  QObject* parent)
  : QObject(parent)
  , programSettings(initialProgramSettings)
  , inputTranslator(initialInputTranslator)
  , chartLoader(initialChartLoader)
  , rootSongFoldersConfig(initialRootSongFoldersConfig)
  , songFolderFactory(initialSongFolderFactory)
  , songDirectoryFilePathFetcher(initialSongDirectoryFilePathFetcher)
  , fileQuery(initialFileQuery)
  , themes(initialThemes)
  , gamepadManager(initialGamepadManager)
  , profileList(initialProfileList)
  , arenaSession(initialArenaSession)
  , arenaDirectorySession(initialArenaDirectorySession)
  , tables(initialTables)
  , languages(initialLanguages)
  , audioEngine(initialAudioEngine)
  , onlineScores(initialOnlineScores)
  , songAssets(initialSongAssets)
{
    for (auto* session :
         { initialArenaSession, initialArenaDirectorySession }) {
        if (session == nullptr) {
            continue;
        }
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
    auto* session = (arenaSession != nullptr) && arenaSession->getActive()
                      ? arenaSession
                      : arenaDirectorySession;
    if ((session == nullptr) || !session->getDirectoryReady() ||
        (session->getState() != arena::ArenaSession::State::Browsing &&
         session->getState() != arena::ArenaSession::State::InRoom)) {
        return -1;
    }
    return session->getRooms()->rowCount();
}
Rg*
Rg::create(QQmlEngine* /*qmlEngine*/, QJSEngine*)
{
    QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
    return instance;
}
} // namespace qml
