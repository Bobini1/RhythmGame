cmake_minimum_required(VERSION 3.21)

include(cmake/prelude.cmake)
option(RhythmGame_USE_BACKBEAT "Enable the GPL-3.0 Backbeat chart library" ON)
# Manifest features must be selected before the vcpkg toolchain runs in project().
list(REMOVE_ITEM VCPKG_MANIFEST_FEATURES backbeat)
if (RhythmGame_USE_BACKBEAT)
    list(APPEND VCPKG_MANIFEST_FEATURES backbeat)
endif ()
project(
        RhythmGame
        VERSION 1.4.4
        DESCRIPTION "A customizable BMS player for Windows and Linux. "
        HOMEPAGE_URL "https://github.com/Bobini1/RhythmGame"
        LANGUAGES C CXX
)

include(cmake/project-is-top-level.cmake)
include(cmake/variables.cmake)

if (RhythmGame_USE_BACKBEAT)
    set(RhythmGame_LICENSE_FILE "${PROJECT_SOURCE_DIR}/LICENSE.GPL-3.0.md")
else ()
    set(RhythmGame_LICENSE_FILE "${PROJECT_SOURCE_DIR}/LICENSE.md")
endif ()

include(CheckIPOSupported)
check_ipo_supported(RESULT supported OUTPUT error)

if (supported)
    message(STATUS "IPO / LTO enabled")
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
endif ()

# <---- mimalloc (faster memory allocation) ---->

if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(RhythmGame_USE_MIMALLOC_DEFAULT OFF)
else ()
    set(RhythmGame_USE_MIMALLOC_DEFAULT ON)
endif ()
option(RhythmGame_USE_MIMALLOC "Use mimalloc as the global allocator" ${RhythmGame_USE_MIMALLOC_DEFAULT})

if (RhythmGame_USE_MIMALLOC)
    find_package(mimalloc CONFIG REQUIRED)
endif ()

# <------------ LibXml2 (html parsing) --------------->

find_package(LibXml2 REQUIRED)

# <------------ SQLiteCpp (db) --------------->

find_package(SQLiteCpp REQUIRED)

# <------------ lexy (parsing) --------------->

find_package(lexy REQUIRED)

# <------------ fmt (text formatting) --------------->

find_package(fmt REQUIRED)

# <------------ spdlog (logging) --------------->

find_package(spdlog REQUIRED)

# <------------ boost --------------->

find_package(Boost CONFIG REQUIRED COMPONENTS headers)

# <------------ miniaudio (audio playback) --------------->

find_path(MINIAUDIO_INCLUDE_DIRS "miniaudio.h")
find_path(MINIAUDIO_INCLUDE_DIRS "miniaudio.h" PATH_SUFFIXES miniaudio)
message(STATUS "miniaudio include dirs: ${MINIAUDIO_INCLUDE_DIRS}")

# <------------ Qt (gui) --------------->

find_package(Qt6 6.10 COMPONENTS ShaderTools Quick Concurrent Multimedia Svg LinguistTools QuickControls2 Network WebSockets REQUIRED)
qt_standard_project_setup(I18N_TRANSLATED_LANGUAGES pl jp zh_CN)
# Keep generated moc includes relative to target include directories.
set(CMAKE_AUTOMOC_PATH_PREFIX ON)

# <------------ QtKeychain (storing login data) --------------->
find_package(Qt6Keychain CONFIG REQUIRED)

# <------------ zstd (compression) --------------->

find_package(zstd REQUIRED)

# <------------ SDL2 (gamepad input handling) --------------->

find_package(SDL2 REQUIRED)
find_package(SDL2_image REQUIRED)

# <------------ libremidi (MIDI input handling) -------------->

find_package(libremidi CONFIG REQUIRED)

# <------------ magic_enum (enum reflection) --------------->

find_package(magic_enum REQUIRED)

# <------------ libzip (song packages) --------------->

find_package(Iconv REQUIRED)
find_package(libzip CONFIG REQUIRED)

# <------------ zlib / zlib-ng (archives and replay data) --------------->
# zlib-ng provides the native zng_* API used by the replay and CIM decoders.
# Classic zlib provides the crc32 API used by SongAssetStore and libzip.
find_package(ZLIB REQUIRED)
find_package(zlib-ng CONFIG REQUIRED)

# ---- Load library ----

qt_add_library(RhythmGame_lib OBJECT
        src/app/Languages.h
        src/app/Languages.cpp
        src/app/Logger.h
        src/app/Logger.cpp
        src/app/ProgramSettings.h
        src/app/ProgramSettings.cpp
        src/arena/ArenaAvailabilityIndex.h
        src/arena/ArenaAvailabilityIndex.cpp
        src/arena/ArenaBinaryProtocol.h
        src/arena/ArenaBinaryProtocol.cpp
        src/arena/ArenaChatModel.h
        src/arena/ArenaChatModel.cpp
        src/arena/ArenaGameplaySource.h
        src/arena/ArenaIdentityProvider.h
        src/arena/ArenaInventorySource.h
        src/arena/ArenaMemberListModel.h
        src/arena/ArenaMemberListModel.cpp
        src/arena/ArenaOpponentTarget.h
        src/arena/ArenaOpponentTarget.cpp
        src/arena/ArenaProtocol.h
        src/arena/ArenaProtocol.cpp
        src/arena/ArenaResultModel.h
        src/arena/ArenaResultModel.cpp
        src/arena/ArenaRoomListModel.h
        src/arena/ArenaRoomListModel.cpp
        src/arena/ArenaRoundLoader.h
        src/arena/ArenaScheduler.h
        src/arena/ArenaSession.h
        src/arena/ArenaSession.cpp
        src/arena/ArenaStandingsModel.h
        src/arena/ArenaStandingsModel.cpp
        src/arena/ArenaTransport.h
        src/arena/ArenaTypes.h
        src/arena/ProfileArenaIdentityProvider.h
        src/arena/ProfileArenaIdentityProvider.cpp
        src/arena/QtArenaGameplaySource.h
        src/arena/QtArenaGameplaySource.cpp
        src/arena/QtArenaRoundLoader.h
        src/arena/QtArenaRoundLoader.cpp
        src/arena/QtArenaScheduler.h
        src/arena/QtArenaScheduler.cpp
        src/arena/QtWebSocketArenaTransport.h
        src/arena/QtWebSocketArenaTransport.cpp
        src/arena/SqliteArenaInventorySource.h
        src/arena/SqliteArenaInventorySource.cpp
        src/audio/AudioEngine.h
        src/audio/AudioEngine.cpp
        src/audio/AudioPlayer.h
        src/audio/AudioPlayer.cpp
        src/audio/ChartAudioPlayer.h
        src/audio/ChartAudioPlayer.cpp
        src/audio/MiniaudioBackend.h
        src/audio/MiniaudioBackend.cpp
        src/audio/MultiSound.h
        src/audio/MultiSound.cpp
        src/audio/NormalSound.h
        src/audio/NormalSound.cpp
        src/audio/NormalSoundBuffer.h
        src/audio/NormalSoundBuffer.cpp
        src/audio/SlicedSoundBuffer.h
        src/audio/SlicedSoundBuffer.cpp
        src/audio/Sound.h
        src/audio/Sound.cpp
        src/audio/SoundBuffer.h
        src/audio/SoundBuffer.cpp
        src/charts/Base62.h
        src/charts/Base62.cpp
        src/charts/BmsNotes.h
        src/charts/BmsNotes.cpp
        src/charts/BmsNotesData.h
        src/charts/BmsNotesData.cpp
        src/charts/ChartData.h
        src/charts/ChartData.cpp
        src/charts/ChartDataFactory.h
        src/charts/ChartDataFactory.cpp
        src/charts/loadBmsSounds.h
        src/charts/loadBmsSounds.cpp
        src/charts/ParsedBmsChart.h
        src/charts/ParsedBmsChart.cpp
        src/charts/ParsedSnap.h
        src/charts/ParsedSnap.cpp
        src/charts/ReadBmsFile.h
        src/charts/ReadBmsFile.cpp
        src/db/DefineDb.h
        src/db/DefineDb.cpp
        src/db/SqliteCppDb.h
        src/db/SqliteCppDb.cpp
        src/gameplay/Bga.h
        src/gameplay/Bga.cpp
        src/gameplay/BmsGameReferee.h
        src/gameplay/BmsGameReferee.cpp
        src/gameplay/BmsLiveScore.h
        src/gameplay/BmsLiveScore.cpp
        src/gameplay/BmsPoints.h
        src/gameplay/BmsPoints.cpp
        src/gameplay/ChartFactory.h
        src/gameplay/ChartFactory.cpp
        src/gameplay/ChartLoader.h
        src/gameplay/ChartLoader.cpp
        src/gameplay/ChartPlayConfig.h
        src/gameplay/ChartRunner.h
        src/gameplay/ChartRunner.cpp
        src/gameplay/ChartStartGate.h
        src/gameplay/CourseRunner.h
        src/gameplay/CourseRunner.cpp
        src/gameplay/GeneratePermutation.h
        src/gameplay/GeneratePermutation.cpp
        src/gameplay/HitEvent.h
        src/gameplay/HitEvent.cpp
        src/gameplay/Judgement.h
        src/gameplay/Judgement.cpp
        src/gameplay/NoteState.h
        src/gameplay/NoteState.cpp
        src/gameplay/TimePoint.h
        src/gameplay/TimePoint.cpp
        src/gameplay/rules/BmsGauge.h
        src/gameplay/rules/BmsGauge.cpp
        src/gameplay/rules/BmsRanks.h
        src/gameplay/rules/GaugeFactory.h
        src/gameplay/rules/GaugeFactory.cpp
        src/gameplay/rules/HitRules.h
        src/gameplay/rules/HitRules.cpp
        src/gameplay/rules/Lr2Gauge.h
        src/gameplay/rules/Lr2Gauge.cpp
        src/gameplay/rules/Lr2HitValues.h
        src/gameplay/rules/Lr2HitValues.cpp
        src/gameplay/rules/Lr2TimingWindows.h
        src/gameplay/rules/Lr2TimingWindows.cpp
        src/gameplay/rules/TimingWindows.h
        src/gameplay/rules/TimingWindowsFromHash.h
        src/gameplay/rules/TimingWindowsFromHash.cpp
        src/input/BmsKeys.cpp
        src/input/CustomNotifyApp.h
        src/input/CustomNotifyApp.cpp
        src/input/GamepadManager.h
        src/input/GamepadManager.cpp
        src/input/InputTranslator.h
        src/input/InputTranslator.cpp
        src/input/MidiManager.h
        src/input/MidiManager.cpp
        src/library/ChartFolderModel.h
        src/library/ChartFolderModel.cpp
        src/library/RootSongFoldersConfig.h
        src/library/RootSongFoldersConfig.cpp
        src/library/SongAssetStore.h
        src/library/SongAssetStore.cpp
        src/library/SongDbScanner.h
        src/library/SongDbScanner.cpp
        src/library/SongDirectoryFilePathFetcher.h
        src/library/SongDirectoryFilePathFetcher.cpp
        src/library/SongFolderFactory.h
        src/library/SongFolderFactory.cpp
        src/library/Tables.h
        src/library/Tables.cpp
        src/online/ConvertTachiClearType.h
        src/online/ConvertTachiClearType.cpp
        src/online/OnlineProfileInfo.h
        src/online/OnlineProfileInfo.cpp
        src/online/OnlineRankingModel.h
        src/online/OnlineRankingModel.cpp
        src/online/OnlineScores.h
        src/online/OnlineScores.cpp
        src/online/ScoreSyncOperation.h
        src/online/ScoreSyncOperation.cpp
        src/platform/FileQuery.h
        src/platform/FileQuery.cpp
        src/platform/FindDataFolder.h
        src/platform/FindDataFolder.cpp
        src/platform/FrameRateLimiter.h
        src/platform/FrameRateLimiter.cpp
        src/profiles/Profile.h
        src/profiles/Profile.cpp
        src/profiles/ProfileList.h
        src/profiles/ProfileList.cpp
        src/profiles/SerializeConfig.h
        src/profiles/SerializeConfig.cpp
        src/profiles/Vars.h
        src/profiles/Vars.cpp
        src/scores/BmsGaugeHistory.h
        src/scores/BmsGaugeHistory.cpp
        src/scores/BmsReplayData.h
        src/scores/BmsReplayData.cpp
        src/scores/BmsResult.h
        src/scores/BmsResult.cpp
        src/scores/BmsResultCourse.h
        src/scores/BmsResultCourse.cpp
        src/scores/BmsScore.h
        src/scores/BmsScore.cpp
        src/scores/BmsScoreCourse.h
        src/scores/BmsScoreCourse.cpp
        src/scores/ScoreDb.h
        src/scores/ScoreDb.cpp
        src/scores/ScoreReplayer.h
        src/scores/ScoreReplayer.cpp
        src/scores/importers/BeatorajaReplayImporter.h
        src/scores/importers/BeatorajaReplayImporter.cpp
        src/scores/importers/ImportedScoreImporter.h
        src/scores/importers/ImportedScoreImporter.cpp
        src/scores/importers/ReplayImportOperation.h
        src/scores/importers/ReplayImportOperation.cpp
        src/support/Capitalize.h
        src/support/Capitalize.cpp
        src/support/Compress.h
        src/support/Compress.cpp
        src/support/CreateQmlPropertyMap.h
        src/support/CreateQmlPropertyMap.cpp
        src/support/dxa.h
        src/support/dxa.cpp
        src/support/EnableSharedFromBase.h
        src/support/EnableSharedFromBase.cpp
        src/support/Exception.h
        src/support/Exception.cpp
        src/support/FolderName.h
        src/support/NullVariant.h
        src/support/PathToQString.h
        src/support/PathToQString.cpp
        src/support/PathToUtfString.h
        src/support/PathToUtfString.cpp
        src/support/PendingReply.h
        src/support/PendingReply.cpp
        src/support/QStringToPath.h
        src/support/QStringToPath.cpp
        src/support/QtSink.h
        src/support/QtSink.cpp
        src/support/Sha256.h
        src/support/Sha256.cpp
        src/support/toLower.h
        src/support/toLower.cpp
        src/support/UtfStringToPath.h
        src/support/UtfStringToPath.cpp
        src/support/Version.h
        src/support/Version.cpp
        src/themes/ScanThemes.h
        src/themes/AssetWatcher.cpp
        src/themes/AssetWatcher.h
        src/themes/ScanThemes.cpp
        src/themes/ThemeFamily.h
        src/themes/ThemeFamily.cpp
        src/themes/ThemeSettings.cpp
        src/themes/ThemeSettings.h
        src/themes/Themes.h
        src/themes/Themes.cpp
        src/themes/lr2/Lr2FontCache.h
        src/themes/lr2/Lr2FontCache.cpp
        src/themes/lr2/Lr2SkinModel.h
        src/themes/lr2/Lr2SkinModel.cpp
        src/themes/lr2/Lr2SkinParser.h
        src/themes/lr2/Lr2SkinParser.cpp
        src/themes/lr2/Lr2ThemeScanner.h
        src/themes/lr2/Lr2ThemeScanner.cpp
        src/themes/lr2/PomyuCharacter.h
        src/themes/lr2/PomyuCharacter.cpp
)


if (WIN32)
    target_sources(RhythmGame_lib INTERFACE staticAssets/utf8.manifest)
endif ()
# define version macros
target_compile_definitions(RhythmGame_lib PUBLIC
        RHYTHMGAME_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
        RHYTHMGAME_VERSION_MINOR=${PROJECT_VERSION_MINOR}
        RHYTHMGAME_VERSION_PATCH=${PROJECT_VERSION_PATCH}
)

find_package(Threads REQUIRED)

if (TARGET spdlog::spdlog_header_only AND TARGET fmt::fmt-header-only)
    # OpenImageIO's static libraries are built with fmt in header-only mode.
    # Keep our logging path consistent so MSVC does not also link fmt.lib.
    set_property(TARGET spdlog::spdlog_header_only PROPERTY INTERFACE_LINK_LIBRARIES "Threads::Threads;fmt::fmt-header-only")
endif ()

if (RhythmGame_USE_MIMALLOC)
    target_compile_definitions(RhythmGame_lib PUBLIC RHYTHMGAME_USE_MIMALLOC)
    target_link_libraries(RhythmGame_lib PUBLIC $<IF:$<TARGET_EXISTS:mimalloc-static>,mimalloc-static,mimalloc>)
endif ()

if (RhythmGame_USE_BACKBEAT)
    find_package(Backbeat CONFIG REQUIRED)
    target_sources(RhythmGame_lib PRIVATE
            src/library/backbeat/BackbeatSource.cpp
            src/library/backbeat/BackbeatSource.h
            src/library/backbeat/BackbeatCatalog.cpp
            src/library/backbeat/BackbeatCatalog.h
    )
    target_compile_definitions(RhythmGame_lib PUBLIC RHYTHMGAME_USE_BACKBEAT)
    target_link_libraries(RhythmGame_lib PUBLIC Backbeat::Backbeat)
endif ()

# <------------ SndFile (audio file reading) --------------->

find_package(SndFile QUIET)
if (NOT SndFile_FOUND)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SndFile REQUIRED IMPORTED_TARGET sndfile)
    target_link_libraries(RhythmGame_lib PUBLIC PkgConfig::SndFile)
else ()
    target_link_libraries(RhythmGame_lib PUBLIC SndFile::sndfile)
endif ()

find_package(Stb QUIET)
if (NOT Stb_FOUND)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(stb REQUIRED IMPORTED_TARGET stb)
    message(STATUS "stb include dirs: ${stb_INCLUDE_DIRS}")
    target_link_libraries(RhythmGame_lib PUBLIC PkgConfig::stb)
else ()
    target_include_directories(RhythmGame_lib SYSTEM PUBLIC "${Stb_INCLUDE_DIR}")
endif ()

# GCC 13 loses miniaudio's node acquisition check during LTO. Compile the
# third-party implementation separately and retain -Wnull-dereference.
if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION MATCHES "^13\\.")
    set_property(SOURCE src/audio/MiniaudioBackend.cpp APPEND PROPERTY COMPILE_OPTIONS -fno-lto)
endif ()
target_link_libraries(RhythmGame_lib PUBLIC SDL2::SDL2 libremidi Qt6Keychain::Qt6Keychain Qt6::Quick Qt6::QuickControls2 Qt6::OpenGL Qt6::Concurrent Qt6::Multimedia Qt6::WebSockets Threads::Threads Boost::headers SQLiteCpp spdlog::spdlog_header_only foonathan::lexy magic_enum::magic_enum Iconv::Iconv libzip::zip ZLIB::ZLIB $<IF:$<TARGET_EXISTS:zstd::libzstd_static>,zstd::libzstd_static,zstd::libzstd> LibXml2::LibXml2 zlib-ng::zlib)
target_include_directories(RhythmGame_lib PUBLIC ${MINIAUDIO_INCLUDE_DIRS})

if (WIN32)
    # <------------ wil (Windows API helpers) --------------->

    find_package(wil CONFIG REQUIRED)
    target_link_libraries(RhythmGame_lib PUBLIC WIL::WIL)
else ()
    # <------------ llfio (directory scanning) --------------->

    find_package(llfio CONFIG REQUIRED)
    target_link_libraries(RhythmGame_lib PUBLIC llfio::hl)
endif ()

if (LINUX)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(xkbcommon REQUIRED IMPORTED_TARGET xkbcommon)
    target_link_libraries(RhythmGame_lib PUBLIC PkgConfig::xkbcommon)
endif ()

if (LINUX)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(xkbcommon REQUIRED IMPORTED_TARGET xkbcommon)
    target_link_libraries(RhythmGame_lib PUBLIC PkgConfig::xkbcommon)
endif ()

# We all love MSVC.
target_compile_definitions(RhythmGame_lib PUBLIC NOMINMAX)
target_compile_definitions(RhythmGame_lib PRIVATE RHYTHMGAME_DATA_DIR="${CMAKE_INSTALL_DATADIR}")
target_compile_features(RhythmGame_lib PRIVATE cxx_std_23)
target_compile_definitions(RhythmGame_lib PUBLIC "$<$<CONFIG:DEBUG>:DEBUG>")
target_include_directories(
        RhythmGame_lib ${warning_guard}
        PUBLIC
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/src>"
)

add_subdirectory(src/plugins/tga)
add_subdirectory(src/plugins/cim)
add_subdirectory(src/plugins/dds)

# ---- Declare QML modules and executable ----
add_subdirectory(RhythmGameQml)

if (NOT APPLE)
    if ("${CMAKE_CXX_COMPILER_ID}" MATCHES "GNU" OR "${CMAKE_CXX_COMPILER_ID}" MATCHES "Clang")
        find_package(TBB REQUIRED)
        target_link_libraries(RhythmGame_lib PUBLIC TBB::tbb)
    endif ()
endif ()

# ---- Install rules ----

if (NOT CMAKE_SKIP_INSTALL_RULES)
    include(cmake/install-rules.cmake)
endif ()

if (WIN32)
    # Some object files are too big for MSVC in Debug mode
    target_compile_options(RhythmGame_lib PRIVATE /bigobj)
    set_target_properties(RhythmGame_exe PROPERTIES LINK_FLAGS "/STACK:8388608")
endif ()

# ---- Developer mode ----

if (NOT RhythmGame_DEVELOPER_MODE)
    return()
elseif (NOT PROJECT_IS_TOP_LEVEL)
    message(
            AUTHOR_WARNING
            "Developer mode is intended for developers of RhythmGame"
    )
endif ()

include(cmake/dev-mode.cmake)
