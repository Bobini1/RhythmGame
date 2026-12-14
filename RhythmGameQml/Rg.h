//
// Created by PC on 08/05/2025.
//

#ifndef RG_H
#define RG_H
#include "gameplay/ChartLoader.h"
#include "platform/FileQuery.h"
#include "app/ProgramSettings.h"
#include "library/RootSongFoldersConfig.h"
#include "library/SongDirectoryFilePathFetcher.h"
#include "library/SongFolderFactory.h"
#include "themes/Themes.h"
#include "input/InputTranslator.h"
#include "audio/AudioEngine.h"
#include "app/Languages.h"
#include "library/Tables.h"
#include "library/SongAssetStore.h"
#include "online/OnlineScores.h"
#include "arena/ArenaSession.h"

#include <QObject>
#include <qqmlintegration.h>

namespace qml {
/**
 * @brief The main singleton class that provides access to various components of
 * the application.
 * @details This class is exposed to QML as a singleton. Access it by importing
 * RhythmGameQml 1.0 and using the Rg type.
 */
class Rg final : public QObject
{
    Q_OBJECT
    QML_SINGLETON
    QML_ELEMENT

    Q_PROPERTY(app::ProgramSettings* programSettings MEMBER programSettings
                 CONSTANT FINAL)
    Q_PROPERTY(input::InputTranslator* inputTranslator MEMBER inputTranslator
                 CONSTANT FINAL)
    Q_PROPERTY(
      gameplay::ChartLoader* chartLoader MEMBER chartLoader CONSTANT FINAL)
    Q_PROPERTY(library::RootSongFoldersConfig* rootSongFoldersConfig MEMBER
                 rootSongFoldersConfig CONSTANT FINAL)
    Q_PROPERTY(library::SongFolderFactory* songFolderFactory MEMBER
                 songFolderFactory CONSTANT FINAL)
    Q_PROPERTY(
      library::SongDirectoryFilePathFetcher* songDirectoryFilePathFetcher MEMBER
        songDirectoryFilePathFetcher CONSTANT FINAL)
    Q_PROPERTY(platform::FileQuery* fileQuery MEMBER fileQuery CONSTANT FINAL)
    Q_PROPERTY(themes::Themes* themes MEMBER themes CONSTANT FINAL)
    Q_PROPERTY(input::GamepadManager* gamepadManager MEMBER gamepadManager
                 CONSTANT FINAL)
    Q_PROPERTY(
      profiles::ProfileList* profileList MEMBER profileList CONSTANT FINAL)
    Q_PROPERTY(
      arena::ArenaSession* arenaSession MEMBER arenaSession CONSTANT FINAL)
    /** Rooms advertised by Arena, or -1 while the directory is unavailable. */
    Q_PROPERTY(
      int arenaRoomCount READ arenaRoomCount NOTIFY arenaActivityChanged FINAL)
    Q_PROPERTY(library::Tables* tables MEMBER tables CONSTANT FINAL)
    Q_PROPERTY(app::Languages* languages MEMBER languages CONSTANT FINAL)
    Q_PROPERTY(
      audio::AudioEngine* audioEngine MEMBER audioEngine CONSTANT FINAL)
    Q_PROPERTY(
      online::OnlineScores* onlineScores MEMBER onlineScores CONSTANT FINAL)
    Q_PROPERTY(
      library::SongAssetStore* songAssets MEMBER songAssets CONSTANT FINAL)

    app::ProgramSettings* programSettings;
    input::InputTranslator* inputTranslator;
    gameplay::ChartLoader* chartLoader;
    library::RootSongFoldersConfig* rootSongFoldersConfig;
    library::SongFolderFactory* songFolderFactory;
    library::SongDirectoryFilePathFetcher* songDirectoryFilePathFetcher;
    platform::FileQuery* fileQuery;
    themes::Themes* themes;
    input::GamepadManager* gamepadManager;
    profiles::ProfileList* profileList;
    arena::ArenaSession* arenaSession;
    arena::ArenaSession* arenaDirectorySession;
    library::Tables* tables;
    app::Languages* languages;
    audio::AudioEngine* audioEngine;
    online::OnlineScores* onlineScores;
    library::SongAssetStore* songAssets;

  public:
    Rg(app::ProgramSettings* initialProgramSettings,
       input::InputTranslator* initialInputTranslator,
       gameplay::ChartLoader* initialChartLoader,
       library::RootSongFoldersConfig* initialRootSongFoldersConfig,
       library::SongFolderFactory* initialSongFolderFactory,
       library::SongDirectoryFilePathFetcher*
         initialSongDirectoryFilePathFetcher,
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
       QObject* parent = nullptr);
    inline static Rg* instance = nullptr;
    static auto create(QQmlEngine* qmlEngine, QJSEngine*) -> Rg*;
    auto arenaRoomCount() const -> int;
  signals:
    void arenaActivityChanged();
};
} // namespace qml

#endif // RG_H
