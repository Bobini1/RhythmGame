#include <cstdio>
#include "platform/FindDataFolder.h"
#include "providers/IniImageProvider.h"
#include "providers/LiveImages.h"
#include "gameplay/rules/Lr2TimingWindows.h"
#include "app/ProgramSettings.h"
#include "gameplay/ChartLoader.h"
#if defined(_WIN32) && defined(RHYTHMGAME_USE_MIMALLOC)
#include <mimalloc-new-delete.h>
#endif
#include <QGuiApplication>
#include <QObject>
#include <QPixmapCache>
#include <QThreadPool>
#include <QtQuick>
#include <QQuickStyle>
#include <SDL_error.h>
#include <SDL_messagebox.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>
#include "app/Logger.h"
#include "gameplay/rules/Lr2HitValues.h"
#include "library/SongDbScanner.h"
#include "providers/SongAssetImageProvider.h"
#include "library/SongAssetStore.h"
#ifdef RHYTHMGAME_USE_BACKBEAT
#include "library/backbeat/BackbeatCatalog.h"
#endif
#include "db/DefineDb.h"
#include "input/GamepadManager.h"
#include "input/InputTranslator.h"
#include "input/MidiManager.h"
#include "library/RootSongFoldersConfig.h"
#include "library/SongFolderFactory.h"
#include "support/PathToQString.h"
#include "profiles/ProfileList.h"
#include "library/SongDirectoryFilePathFetcher.h"
#include "platform/FileQuery.h"
#include "Lr2/Lr2NativeCursor.h"
#include "InputAttached.h"
#include "DiscordIpcClient.h"
#include "QmlForeignTypes.h"
#include "Rg.h"
#include "scores/BmsScoreCourse.h"
#include "input/CustomNotifyApp.h"
#include "QmlUtils.h"
#include "themes/Themes.h"
#include "gameplay/rules/GaugeFactory.h"
#include "app/Languages.h"
#include "themes/ScanThemes.h"
#include "themes/ThemeHotReload.h"
#include "library/Tables.h"
#include "support/PathToUtfString.h"
#include "support/UtfStringToPath.h"
#include "gameplay/ChartRunner.h"
#include "gameplay/CourseRunner.h"
#include "online/OnlineProfileInfo.h"
#include "online/OnlineRankingModel.h"
#include "scores/ScoreReplayer.h"
#include "gameplay/BmsPoints.h"
#include "audio/AudioEngine.h"
#include "audio/AudioPlayer.h"
#include "audio/ChartAudioPlayer.h"
#include "audio/SoundBuffer.h"
#include "support/QtSink.h"
#include "providers/AvatarImageProvider.h"
#include "providers/DxaImageProvider.h"
#include "providers/Lr2FontImageProvider.h"
#include "support/QStringToPath.h"
#include "online/OnlineScores.h"
#include "themes/lr2/Lr2SkinModel.h"
#include "arena/ArenaSession.h"
#include "arena/ProfileArenaIdentityProvider.h"
#include "arena/QtArenaGameplaySource.h"
#include "arena/QtArenaRoundLoader.h"
#include "arena/QtArenaScheduler.h"
#include "arena/QtWebSocketArenaTransport.h"
#include "arena/SqliteArenaInventorySource.h"

#include <filesystem>
#include <chrono>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

Q_IMPORT_QML_PLUGIN(RhythmGameQmlPlugin)
Q_IMPORT_PLUGIN(TgaPlugin)
Q_IMPORT_PLUGIN(CimPlugin)
Q_IMPORT_PLUGIN(DdsPlugin)

namespace {

void
showFatalError(const char* message)
{
    spdlog::critical("Fatal: {}", message);
    if (SDL_ShowSimpleMessageBox(
          SDL_MESSAGEBOX_ERROR, "RhythmGame - Fatal error", message, nullptr) !=
        0) {
        spdlog::error("Failed to show fatal error dialog: {}", SDL_GetError());
    }
}

#ifdef Q_OS_WIN
void
honorTimerResolutionRequests()
{
    auto policy = PROCESS_POWER_THROTTLING_STATE{};
    policy.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    const auto process = GetCurrentProcess();
    constexpr auto flag = PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION;
    if ((GetProcessInformation(
           process, ProcessPowerThrottling, &policy, sizeof(policy)) == 0) ||
        ((policy.ControlMask & flag) != 0u)) {
        return;
    }

    // Windows may otherwise coalesce Qt's timers to 15.6 ms even while the
    // game window is active. Let Qt's resolution requests apply on all screens.
    policy.ControlMask |= flag;
    policy.StateMask &= static_cast<ULONG>(~flag);
    SetProcessInformation(
      process, ProcessPowerThrottling, &policy, sizeof(policy));
}
#endif

auto
arenaEndpointFromEnvironment() -> QUrl
{
    auto defaultEndpoint = QUrl(QStringLiteral("wss://arena.rhythmgame.eu/ws"));
    if (!qEnvironmentVariableIsSet("RHYTHMGAME_ARENA_ENDPOINT")) {
        return defaultEndpoint;
    }

    const auto value = qEnvironmentVariable("RHYTHMGAME_ARENA_ENDPOINT");
    const QUrl endpoint(value, QUrl::StrictMode);
    const auto scheme = endpoint.scheme().toLower();
    const auto host = endpoint.host().toLower();
    const auto localHost = host == QStringLiteral("localhost") ||
                           host == QStringLiteral("127.0.0.1") ||
                           host == QStringLiteral("::1");
    const auto port = endpoint.port(-1);
    const auto validPort = port == -1 || (port >= 1 && port <= 65'535);
    if (!endpoint.isValid() || endpoint.isRelative() ||
        (scheme != QStringLiteral("ws") && scheme != QStringLiteral("wss")) ||
        !localHost ||
        endpoint.path(QUrl::FullyDecoded) != QStringLiteral("/ws") ||
        !endpoint.userName().isEmpty() || !endpoint.password().isEmpty() ||
        endpoint.hasQuery() || endpoint.hasFragment() || !validPort) {
        throw std::runtime_error(
          "RHYTHMGAME_ARENA_ENDPOINT must be a local ws/wss /ws endpoint");
    }
    return endpoint;
}

void
removeLegacySongAssetCache(const std::filesystem::path& dataFolder)
{
    const auto cacheDirectory = dataFolder / "song-assets-cache";
    auto error = std::error_code{};
    std::filesystem::remove_all(cacheDirectory, error);
    if (error) {
        spdlog::warn("Could not remove the legacy song asset cache at {}: {}",
                     cacheDirectory.string(),
                     error.message());
    }
}

} // namespace

bool
shouldSuppressQtLog(QtMsgType type,
                    const QMessageLogContext& /*context*/,
                    const QString& msg)
{
    if (type != QtWarningMsg) {
        return false;
    }

    return msg ==
           QStringLiteral("QFFmpeg::Demuxer received AVPacket with pts == "
                          "AV_NOPTS_VALUE");
}

void
qtLogHandler(QtMsgType type,
             const QMessageLogContext& context,
             const QString& msg)
{
    if (shouldSuppressQtLog(type, context, msg)) {
        return;
    }

    auto loc = msg.toUtf8();

    switch (type) {
        case QtDebugMsg:
            spdlog::debug("{}", loc.constData());
            break;
        case QtInfoMsg:
            spdlog::info("{}", loc.constData());
            break;
        case QtWarningMsg:
            spdlog::warn("{}", loc.constData());
            break;
        case QtCriticalMsg:
        case QtFatalMsg:
            spdlog::critical("{}", loc.constData());
            break;
    }
}

void
createStandardDirectories()
{
    auto base = support::qStringToPath(
      QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    std::error_code ec;
    std::filesystem::create_directories(base / "avatars", ec);
    if (ec) {
        spdlog::error("Could not create avatars folder: {}", ec.message());
        throw std::runtime_error("Could not create avatars folder");
    }
    std::filesystem::create_directories(base / "bgm", ec);
    if (ec) {
        spdlog::error("Could not create bgm folder: {}", ec.message());
        throw std::runtime_error("Could not create bgm folder");
    }
    std::filesystem::create_directories(base / "soundsets", ec);
    if (ec) {
        spdlog::error("Could not create soundsets folder: {}", ec.message());
        throw std::runtime_error("Could not create soundsets folder");
    }
    std::filesystem::create_directories(base / "profiles", ec);
    if (ec) {
        spdlog::error("Could not create profiles folder: {}", ec.message());
        throw std::runtime_error("Could not create profiles folder");
    }
    std::filesystem::create_directories(base / "tables", ec);
    if (ec) {
        spdlog::error("Could not create tables folder: {}", ec.message());
        throw std::runtime_error("Could not create tables folder");
    }
    std::filesystem::create_directories(base / "themes", ec);
    if (ec) {
        spdlog::error("Could not create themes folder: {}", ec.message());
        throw std::runtime_error("Could not create themes folder");
    }
    std::filesystem::create_directories(base / "screenshots", ec);
    if (ec) {
        spdlog::error("Could not create screenshots folder: {}", ec.message());
        throw std::runtime_error("Could not create screenshots folder");
    }
}

auto
main(int argc, [[maybe_unused]] char* argv[]) -> int
try {
    qInstallMessageHandler(qtLogHandler);

    struct UnregisterHandler
    {
        UnregisterHandler() = default;
        UnregisterHandler(const UnregisterHandler&) = delete;
        auto operator=(const UnregisterHandler&) -> UnregisterHandler& = delete;
        ~UnregisterHandler() { qInstallMessageHandler(nullptr); }
    } unregisterHandler;

    auto log = app::Logger{ nullptr };
    qml::LoggerForeign::instance = &log;

    auto logger = support::qtLoggerMt("log", &log, "addLog");

    logger->sinks().push_back(
      std::make_shared<spdlog::sinks::stdout_color_sink_mt>());

#ifdef DEBUG
    spdlog::set_level(spdlog::level::debug);
#else
    spdlog::set_level(spdlog::level::info);
#endif
    set_default_logger(logger);
    spdlog::flush_on(spdlog::level::critical);

    if (!qEnvironmentVariableIsSet("QSG_NO_VSYNC")) {
        qputenv("QSG_NO_VSYNC", QByteArray("1"));
    }
#ifdef Q_OS_LINUX
    // With vsync disabled, Qt Quick's default animation driver falls back to
    // a timer based on the primary display, even when the game is on a faster
    // display. Advance animations with elapsed time on each update instead.
    if (qEnvironmentVariableIntValue("QSG_NO_VSYNC") != 0 &&
        !qEnvironmentVariableIsSet("QSG_USE_SIMPLE_ANIMATION_DRIVER")) {
        qputenv("QSG_USE_SIMPLE_ANIMATION_DRIVER", QByteArray("1"));
    }
#endif
    if (!qEnvironmentVariableIsSet("QT_QPA_UPDATE_IDLE_TIME")) {
        qputenv("QT_QPA_UPDATE_IDLE_TIME", QByteArray("0"));
    }
#ifdef Q_OS_WIN
    honorTimerResolutionRequests();
#endif
    auto app = input::CustomNotifyApp{ argc, argv };

    auto appPath =
      support::qStringToPath(QCoreApplication::applicationFilePath());
    auto isPortable = std::filesystem::exists(
      appPath.parent_path().parent_path() / "portable.ini");

    auto dataFolder = [&] {
        if (isPortable) {
            return platform::findDataFolder();
        }
        return support::qStringToPath(
          QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    }();
    auto logFile = dataFolder / "log.txt";
    auto installationDataFolder = platform::findDataFolder();
    logger->sinks().push_back(
      std::make_shared<spdlog::sinks::basic_file_sink_mt>(logFile, true));

    spdlog::flush_every(std::chrono::seconds(1));

    if (isPortable) {
        spdlog::info("Running in portable mode");
    } else {
        spdlog::info("Running in non-portable mode");
    }

    QGuiApplication::setOrganizationDomain("rhythmgame.eu");
    QGuiApplication::setApplicationName("RhythmGame");
    QGuiApplication::setApplicationVersion(QStringLiteral("%1.%2.%3")
                                             .arg(RHYTHMGAME_VERSION_MAJOR)
                                             .arg(RHYTHMGAME_VERSION_MINOR)
                                             .arg(RHYTHMGAME_VERSION_PATCH));

    try {
        qml::DiscordIpcClient::registerLaunchCommand();
        if (!isPortable) {
            createStandardDirectories();
        }
        qputenv("QML_XHR_ALLOW_FILE_READ", QByteArray("1"));

        QQuickStyle::setStyle("FluentWinUI3");
        QPixmapCache::setCacheLimit(512 * 1024);
        if (!qEnvironmentVariableIsSet("QSG_RHI_BACKEND")) {
            QQuickWindow::setGraphicsApi(QSGRendererInterface::Vulkan);
        }
        if (!qEnvironmentVariableIsSet("QV4_GC_TIMELIMIT")) {
            qputenv("QV4_GC_TIMELIMIT", QByteArray("1"));
        }

        auto db = db::SqliteCppDb{ dataFolder / "song_db.sqlite",
                                   std::chrono::seconds(5) };

        db::defineDb(db);
        auto catalogWriteDb = db::SqliteCppDb{ dataFolder / "song_db.sqlite",
                                               std::chrono::seconds(5) };

        removeLegacySongAssetCache(dataFolder);
        auto songAssets = library::SongAssetStore{};
#ifdef RHYTHMGAME_USE_BACKBEAT
        auto backbeat = std::make_shared<library::backbeat::BackbeatSource>();
        songAssets.setBackbeatSource(backbeat);
#endif
        auto songDbScanner =
          library::SongDbScanner{ &catalogWriteDb, &songAssets };
        auto avatarPath = support::pathToQString(dataFolder / "avatars/");
        if (!avatarPath.startsWith("/")) {
            avatarPath = "/" + avatarPath;
        }
        avatarPath = "file://" + avatarPath;

        auto screenshotsPath =
          support::pathToQString(dataFolder / "screenshots");

        auto programSettings =
          app::ProgramSettings{ avatarPath, screenshotsPath };

        qRegisterMetaType<input::Gamepad>("input::Gamepad");
        qRegisterMetaType<input::MidiDevice>("input::MidiDevice");
        qRegisterMetaType<gameplay::BmsPoints>("gameplay::BmsPoints");

        const auto bundledThemes = installationDataFolder / "themes";
        const auto userThemes =
          isPortable ? std::filesystem::path{} : dataFolder / "themes";
        QSet<QString> themeDependencies;
        auto availableThemes =
          themes::scanThemes(bundledThemes, userThemes, &themeDependencies);
        if (availableThemes.empty()) {
            throw std::runtime_error("No themes available");
        }
        auto gamepadManager = input::GamepadManager{};
        auto midiManager = input::MidiManager{};

        auto themes = themes::Themes{ availableThemes };

        auto inputTranslator = input::InputTranslator{ &db };
        auto assetsFolders = QStringList{};
        if (!isPortable) {
            assetsFolders.append(support::pathToQString(dataFolder) + "/");
        }
        assetsFolders.append(support::pathToQString(installationDataFolder) +
                             "/");

        auto networkManager = QNetworkAccessManager{};
        networkManager.setCookieJar(nullptr);
        auto profileList = profiles::ProfileList{ dataFolder / "song_db.sqlite",
                                                  &db,
                                                  availableThemes,
                                                  dataFolder / "profiles",
                                                  assetsFolders,
                                                  &networkManager,
                                                  &songAssets };
        auto arenaTransport = arena::QtWebSocketArenaTransport{};
        auto arenaIdentityProvider =
          arena::ProfileArenaIdentityProvider{ &profileList };
        auto arenaScheduler = arena::QtArenaScheduler{};
        auto arenaInventorySource =
          arena::SqliteArenaInventorySource{ dataFolder / "song_db.sqlite" };

        QObject::connect(&gamepadManager,
                         &input::GamepadManager::axisMoved,
                         &inputTranslator,
                         &input::InputTranslator::handleAxis);
        QObject::connect(&gamepadManager,
                         &input::GamepadManager::buttonPressed,
                         &inputTranslator,
                         &input::InputTranslator::handlePress);
        QObject::connect(&gamepadManager,
                         &input::GamepadManager::buttonReleased,
                         &inputTranslator,
                         &input::InputTranslator::handleRelease);
        QObject::connect(&midiManager,
                         &input::MidiManager::noteChanged,
                         &inputTranslator,
                         &input::InputTranslator::handleMidiNote);
        QObject::connect(&midiManager,
                         &input::MidiManager::controlChanged,
                         &inputTranslator,
                         &input::InputTranslator::handleMidiControl);
        QObject::connect(&midiManager,
                         &input::MidiManager::pitchBendChanged,
                         &inputTranslator,
                         &input::InputTranslator::handleMidiPitchBend);
        QObject::connect(&midiManager,
                         &input::MidiManager::deviceRemoved,
                         &inputTranslator,
                         &input::InputTranslator::handleMidiDeviceRemoved);

        auto audioEngine = audio::AudioEngine{};
        auto chartAudioThreadPool = QThreadPool{};
        chartAudioThreadPool.setMaxThreadCount(1);
        auto chartFactory =
          gameplay::ChartFactory{ &audioEngine, &inputTranslator, &songAssets };
        auto chartDataFactory = charts::ChartDataFactory{};
        auto gaugeFactoryGeneral = gameplay::rules::GaugeFactory{};
        auto gaugeFactory = [gaugeFactoryGeneral](profiles::Profile* profile,
                                                  double total,
                                                  int noteCount) {
            return gaugeFactoryGeneral.getStandardGauges(
              profile, total, noteCount);
        };
        auto gaugeFactoryCourse =
          [gaugeFactoryGeneral](profiles::Profile* profile,
                                const QHash<QString, double>& initialValues) {
              return gaugeFactoryGeneral.getCourseGauges(profile,
                                                         initialValues);
          };
        auto findChartPath = [&db](const QString& identifier,
                                   const std::filesystem::path& hint) {
            const auto id = identifier.toUpper();
            const bool sha256 = id.startsWith("SHA256/");
            const auto hash = sha256 ? id.mid(7) : id;
            auto statement = db.createStatement(
              "SELECT path FROM charts WHERE " +
              std::string(sha256 ? "sha256" : "md5") +
              " = ? ORDER BY CASE WHEN path = ? THEN 0 ELSE 1 END, id LIMIT 1");
            statement.bind(1, hash.toStdString());
            statement.bind(2, support::pathToUtfString(hint));
            const auto path = statement.executeAndGet<std::string>();
            return path ? std::optional{ support::utfStringToPath(*path) }
                        : std::optional<std::filesystem::path>{};
        };
        auto chartLoader = gameplay::ChartLoader{
            &profileList,
            &inputTranslator,
            &chartDataFactory,
            &songAssets,
            &gameplay::rules::lr2_hit_values::getLr2HitValue,
            gaugeFactory,
            gaugeFactoryCourse,
            findChartPath,
            &chartFactory,
            &db
        };
        auto arenaRoundLoader = arena::QtArenaRoundLoader{
            &profileList, &db, &chartLoader, &songAssets
        };
        auto arenaGameplaySource = arena::QtArenaGameplaySource{};
        auto arenaSession =
          arena::ArenaSession{ &arenaTransport,
                               &arenaIdentityProvider,
                               &arenaScheduler,
                               arenaEndpointFromEnvironment(),
                               QCoreApplication::applicationVersion(),
                               &arenaInventorySource,
                               &arenaRoundLoader,
                               &arenaGameplaySource };
        const auto applyArenaBattlePolicy = [&] {
            profileList.setBattleAllowed(!arenaSession.getActive());
        };
        QObject::connect(&arenaSession,
                         &arena::ArenaSession::activeChanged,
                         &profileList,
                         applyArenaBattlePolicy);
        applyArenaBattlePolicy();

        // Keep the public room directory available without entering Arena or
        // changing local play policy. The active Arena session has its own
        // directory subscription, so only one connection is needed at a time.
        auto arenaDirectoryTransport = arena::QtWebSocketArenaTransport{};
        auto arenaDirectorySession =
          arena::ArenaSession{ &arenaDirectoryTransport,
                               &arenaIdentityProvider,
                               &arenaScheduler,
                               arenaEndpointFromEnvironment(),
                               QCoreApplication::applicationVersion() };
        const auto applyArenaDirectoryPolicy = [&] {
            if (arenaSession.getActive()) {
                arenaDirectorySession.exitArena();
            } else {
                arenaDirectorySession.connectForBrowsing();
            }
        };
        QObject::connect(&arenaSession,
                         &arena::ArenaSession::activeChanged,
                         &arenaDirectorySession,
                         applyArenaDirectoryPolicy);
        applyArenaDirectoryPolicy();

        auto scanningQueue =
          library::ScanningQueue{ &catalogWriteDb, songDbScanner };

        auto folders = library::RootSongFolders{ &db, &scanningQueue };

        auto rootSongFoldersConfig =
          library::RootSongFoldersConfig{ &folders, &scanningQueue };
        QObject::connect(
          &scanningQueue,
          &library::ScanningQueue::queueDrained,
          &arenaInventorySource,
          &arena::SqliteArenaInventorySource::commitLibraryMutation);
        QObject::connect(
          &folders,
          &library::RootSongFolders::chartSetMutationCommitted,
          &arenaInventorySource,
          &arena::SqliteArenaInventorySource::commitLibraryMutation);

        auto searchReader = db::SqliteCppDb::openReadOnly(
          dataFolder / "song_db.sqlite", std::chrono::seconds(5));
        auto songFolderFactory =
          library::SongFolderFactory{ &db, searchReader };
        auto songDirectoryFilePathFetcher =
          library::SongDirectoryFilePathFetcher{ &db };

        auto fileQuery = platform::FileQuery{ &songAssets };

        auto tables =
          library::Tables{ &networkManager, dataFolder / "tables", &db };

        QObject::connect(&scanningQueue,
                         &library::ScanningQueue::queueDrained,
                         &songFolderFactory,
                         &library::SongFolderFactory::contentsChanged);
        QObject::connect(&folders,
                         &library::RootSongFolders::chartSetMutationCommitted,
                         &songFolderFactory,
                         &library::SongFolderFactory::contentsChanged);
#ifdef RHYTHMGAME_USE_BACKBEAT
        auto backbeatCatalog = library::backbeat::BackbeatCatalog{
            backbeat, dataFolder / "song_db.sqlite", &db, &catalogWriteDb
        };
        QObject::connect(&scanningQueue,
                         &library::ScanningQueue::queueDrained,
                         &backbeatCatalog,
                         [&] { backbeatCatalog.refresh(true); });
        QObject::connect(&folders,
                         &library::RootSongFolders::chartSetMutationCommitted,
                         &backbeatCatalog,
                         [&] { backbeatCatalog.refresh(true); });
        QObject::connect(&songFolderFactory,
                         &library::SongFolderFactory::refreshRequested,
                         &backbeatCatalog,
                         &library::backbeat::BackbeatCatalog::refresh);
        QObject::connect(&tables,
                         &library::Tables::externalReloadRequested,
                         &backbeatCatalog,
                         [&] { backbeatCatalog.refresh(true); });
        QObject::connect(&backbeatCatalog,
                         &library::backbeat::BackbeatCatalog::busyChanged,
                         &songFolderFactory,
                         &library::SongFolderFactory::setRefreshing);
        QObject::connect(&backbeatCatalog,
                         &library::backbeat::BackbeatCatalog::errorChanged,
                         &songFolderFactory,
                         &library::SongFolderFactory::setRefreshError);
        QObject::connect(
          &backbeatCatalog,
          &library::backbeat::BackbeatCatalog::chartSetChanged,
          &arenaInventorySource,
          &arena::SqliteArenaInventorySource::commitLibraryMutation);
        QObject::connect(&backbeatCatalog,
                         &library::backbeat::BackbeatCatalog::updated,
                         &songFolderFactory,
                         [&](const QList<library::Table>& collections) {
                             tables.setExternalTables(collections);
                             emit songFolderFactory.contentsChanged();
                         });
        backbeatCatalog.refresh();
#endif

        auto onlineScores = online::OnlineScores{ &networkManager };

#if defined(RHYTHMGAME_THEME_HOT_RELOAD) && !defined(QT_QML_DEBUG)
        // Preview normally disables AOT and invalidates the game's QML cache.
        // Only theme files on disk are editable. Keep the compiled UI in use.
        if (!qEnvironmentVariableIsSet("QML_DISK_CACHE") &&
            !qEnvironmentVariableIsSet("QML_DISABLE_DISK_CACHE") &&
            !qEnvironmentVariableIsSet("QML_FORCE_DISK_CACHE")) {
            qputenv("QML_FORCE_DISK_CACHE", "1");
        }
#endif
        auto engine = QQmlApplicationEngine{};
#ifdef RHYTHMGAME_THEME_HOT_RELOAD
        auto themeRoots =
          QList{ QUrl::fromLocalFile(support::pathToQString(bundledThemes)) };
        if (!userThemes.empty()) {
            themeRoots.append(
              QUrl::fromLocalFile(support::pathToQString(userThemes)));
        }
        themes::enableHotReload(engine, std::move(themeRoots));
        spdlog::info("Theme hot reload enabled");
#endif

        auto languages = app::Languages{ availableThemes, &engine };
        themes.watch(bundledThemes, userThemes, std::move(themeDependencies));
        QObject::connect(&themes,
                         &themes::Themes::availableThemeFamiliesChanged,
                         &profileList,
                         [&] {
                             availableThemes = themes.catalog();
                             profileList.reloadThemes(availableThemes);
                         });
        QObject::connect(&themes,
                         &themes::Themes::translationsChanged,
                         &languages,
                         [&] { languages.reloadThemes(themes.catalog()); });
        auto setLang = [&profileList,
                        &languages,
                        connection = QMetaObject::Connection{}]() mutable {
            languages.setSelectedLanguage(profileList.getMainProfile()
                                            ->getVars()
                                            ->getGeneralVars()
                                            ->getLanguage());
            QObject::disconnect(connection);
            connection = QObject::connect(
              profileList.getMainProfile()->getVars()->getGeneralVars(),
              &profiles::GeneralVars::languageChanged,
              &languages,
              [mainProfileVars =
                 profileList.getMainProfile()->getVars()->getGeneralVars(),
               &languages]() {
                  languages.setSelectedLanguage(mainProfileVars->getLanguage());
              });
        };
        QObject::connect(&profileList,
                         &profiles::ProfileList::mainProfileChanged,
                         &languages,
                         setLang);
        setLang();

        auto rg = qml::Rg{ &programSettings,
                           &inputTranslator,
                           &chartLoader,
                           &rootSongFoldersConfig,
                           &songFolderFactory,
                           &songDirectoryFilePathFetcher,
                           &fileQuery,
                           &themes,
                           &gamepadManager,
                           &profileList,
                           &arenaSession,
                           &arenaDirectorySession,
                           &tables,
                           &languages,
                           &audioEngine,
                           &onlineScores,
                           &songAssets };

        qml::Rg::instance = &rg;

        // add all other common types
        audio::AudioPlayer::engine = &audioEngine;
        audio::AudioPlayer::assetStore = &songAssets;
        audio::ChartAudioPlayer::engine = &audioEngine;
        audio::ChartAudioPlayer::assetStore = &songAssets;
        audio::ChartAudioPlayer::threadPool = &chartAudioThreadPool;
        qmlRegisterType<qml::lr2::Lr2NativeCursor>(
          "RhythmGameQml", 1, 0, "Lr2NativeCursor");
        online::OnlineRankingModel::networkManager = &networkManager;
        online::OnlineRankingModel::profileList = &profileList;
        online::OnlineRankingModel::onlineScores = &onlineScores;

        qmlRegisterUncreatableType<themes::lr2::Lr2Dst>(
          "RhythmGameQml", 1, 0, "lr2Dst", "Q_GADGET");
        qmlRegisterUncreatableType<themes::lr2::Lr2SrcImage>(
          "RhythmGameQml", 1, 0, "lr2SrcImage", "Q_GADGET");
        qmlRegisterUncreatableType<themes::lr2::Lr2SrcText>(
          "RhythmGameQml", 1, 0, "lr2SrcText", "Q_GADGET");
        qmlRegisterUncreatableType<themes::lr2::Lr2SrcNumber>(
          "RhythmGameQml", 1, 0, "lr2SrcNumber", "Q_GADGET");
        qmlRegisterUncreatableType<themes::lr2::Lr2SrcBarImage>(
          "RhythmGameQml", 1, 0, "lr2SrcBarImage", "Q_GADGET");
        qmlRegisterUncreatableType<themes::lr2::Lr2SrcBarText>(
          "RhythmGameQml", 1, 0, "lr2SrcBarText", "Q_GADGET");
        qmlRegisterUncreatableType<themes::lr2::Lr2SrcBarNumber>(
          "RhythmGameQml", 1, 0, "lr2SrcBarNumber", "Q_GADGET");
        qmlRegisterUncreatableType<themes::lr2::Lr2SrcBarGraph>(
          "RhythmGameQml", 1, 0, "lr2SrcBarGraph", "Q_GADGET");
        qmlRegisterUncreatableType<themes::lr2::Lr2SrcNoteChart>(
          "RhythmGameQml", 1, 0, "lr2SrcNoteChart", "Q_GADGET");
        qmlRegisterUncreatableType<themes::lr2::Lr2SrcBpmChart>(
          "RhythmGameQml", 1, 0, "lr2SrcBpmChart", "Q_GADGET");
        qmlRegisterUncreatableType<themes::lr2::Lr2SrcTimingChart>(
          "RhythmGameQml", 1, 0, "lr2SrcTimingChart", "Q_GADGET");
        qmlRegisterUncreatableType<themes::lr2::Lr2SrcTimingVisualizer>(
          "RhythmGameQml", 1, 0, "lr2SrcTimingVisualizer", "Q_GADGET");
        qmlRegisterUncreatableType<themes::lr2::Lr2Element>(
          "RhythmGameQml", 1, 0, "lr2Element", "Q_GADGET");
        qmlRegisterType<themes::lr2::Lr2SkinModel>(
          "RhythmGameQml", 1, 0, "Lr2SkinModel");

        qml::InputAttached::inputSignalProvider = &inputTranslator;
        qml::QmlUtilsAttached::getThemeNameForRootFile =
          [&availableThemes](const QUrl& rootFile) {
              for (const auto& [themeName, family] :
                   availableThemes.asKeyValueRange()) {
                  for (const auto& screen : family.getScreens()) {
                      if (screen.getScript() == rootFile) {
                          return themeName;
                      }
                  }
              }
              return QString{};
          };

        engine.addImageProvider("ini", new qml::providers::IniImageProvider{});
        engine.addImageProvider("dxa", new qml::providers::DxaImageProvider{});
        engine.addImageProvider("lr2font",
                                new qml::providers::Lr2FontImageProvider{});
        engine.addImageProvider(
          "song-assets",
          new qml::providers::SongAssetImageProvider{ &songAssets });
        auto assetsPaths = std::vector{ installationDataFolder };
        if (!isPortable) {
            assetsPaths.push_back(dataFolder);
        }
        QStringList avatarRoots;
        for (const auto& root : assetsPaths) {
            avatarRoots.append(support::pathToQString(root / "avatars"));
        }
        qml::providers::enableLiveImages(
          engine,
          { support::pathToQString(bundledThemes),
            support::pathToQString(userThemes) },
          avatarRoots);
        engine.addImageProvider(
          "avatar",
          new qml::providers::AvatarImageProvider{ std::move(assetsPaths) });

        engine.load(QUrl("qrc:///qt/qml/RhythmGameQml/ContentFrame.qml"));
        if (engine.rootObjects().isEmpty()) {
            throw std::runtime_error{ "Failed to load main qml" };
        }
        auto* rootWindow =
          qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
        if (rootWindow == nullptr) {
            throw std::runtime_error{ "Main QML root is not a QQuickWindow" };
        }
        programSettings.attachFrameRateLimiter(rootWindow);
        app.setInputTranslator(&inputTranslator);

        return app.exec();
    } catch (const std::exception& e) {
        showFatalError(e.what());
    } catch (...) {
        showFatalError("Unknown exception");
    }
    return 1;
} catch (const std::exception& error) {
    std::fprintf(stderr, "Startup failed: %s\n", error.what());
    return 1;
} catch (...) {
    std::fputs("Startup failed\n", stderr);
    return 1;
}
