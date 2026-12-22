# Parent project does not export its library target, so this CML implicitly
# depends on being added from it, i.e. the testing is done only from the build
# tree and is not feasible from an install location

project(RhythmGameTests LANGUAGES CXX)

# ---- Dependencies ----

find_package(Catch2 3 REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Test)
# ---- Tests ----

qt_add_executable(RhythmGame_test
        findTestAssetsFolder.h
        app/Languages.test.cpp
        arena/ArenaAvailabilityIndex.test.cpp
        arena/ArenaBinaryProtocol.test.cpp
        arena/ArenaCompetitionModels.test.cpp
        arena/ArenaGameplaySource.test.cpp
        arena/ArenaInventorySource.test.cpp
        arena/ArenaModels.test.cpp
        arena/ArenaProtocol.test.cpp
        arena/ArenaRoundLoader.test.cpp
        arena/ArenaSession.test.cpp
        arena/ArenaSessionCompetition.test.cpp
        arena/ArenaSessionMatrix.test.cpp
        arena/FakeArenaGameplaySource.h
        arena/FakeArenaIdentityProvider.h
        arena/FakeArenaInventorySource.h
        arena/FakeArenaScheduler.h
        arena/FakeArenaTransport.h
        arena/ProfileListArenaPolicy.test.cpp
        audio/ChartAudioPlayer.test.cpp
        audio/OpenAlSound.test.cpp
        charts/BmsChart.test.cpp
        charts/BmsChartReader.test.cpp
        charts/loadBmsSounds.test.cpp
        db/Database.test.cpp
        db/SqliteCppDb.test.cpp
        gameplay/ChartLoading.test.cpp
        gameplay/ChartPlayConfig.test.cpp
        gameplay/ChartStartGate.test.cpp
        gameplay/GeneratePermutation.test.cpp
        gameplay/NoteState.test.cpp
        image_handlers/ImageHandlerClip.test.cpp
        input/InputTranslator.test.cpp
        library/SongAssetStore.test.cpp
        library/Tables.test.cpp
        library/backbeat/Backbeat.test.cpp
        online/OnlineOperations.test.cpp
        platform/FrameRateLimiter.test.cpp
        qml/DiscordPresence.test.cpp
        qml/GameplaySession.test.cpp
        qml/ScreenContexts.test.cpp
        qml/SelectOptions.test.cpp
        qml/lr2/Lr2BarBaseStateResolver.test.cpp
        qml/lr2/Lr2ResolvedTextRegistry.test.cpp
        qml/lr2/Lr2SelectBarModel.test.cpp
        qml/lr2/Lr2SelectDetailState.test.cpp
        qml/lr2/Lr2SkinRuntimeTypes.test.cpp
        scores/BmsScore.test.cpp
        scores/ScoreDb.test.cpp
        scores/importers/ImportedScoreImporter.test.cpp
        support/Dxa.test.cpp
        support/PendingReply.test.cpp
        themes/ScanThemes.test.cpp
        themes/lr2/Lr2FontCache.test.cpp
        themes/lr2/Lr2SkinParser.test.cpp
)
target_link_libraries(
        RhythmGame_test PRIVATE
        RhythmGame_lib
        RhythmGame_qml
        RhythmGame_qmlplugin
        RhythmGame_lr2_qml
        dds
        tga
        cim
        Catch2::Catch2WithMain
        Qt6::Test
)
target_include_directories(RhythmGame_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(RhythmGame_test PRIVATE cxx_std_20)
target_compile_definitions(
        RhythmGame_test PRIVATE
        RHYTHMGAME_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
        ARENA_PROTOCOL_FIXTURE_PATH="${CMAKE_CURRENT_SOURCE_DIR}/arena/fixtures/protocol-v1.json"
        ARENA_PHASE2_PROTOCOL_FIXTURE_PATH="${CMAKE_CURRENT_SOURCE_DIR}/arena/fixtures/phase2-text-goldens.json"
        ARENA_PHASE3_PROTOCOL_FIXTURE_PATH="${CMAKE_CURRENT_SOURCE_DIR}/arena/fixtures/phase3-text-goldens.json"
        ARENA_BINARY_FIXTURE_PATH="${CMAKE_CURRENT_SOURCE_DIR}/arena/fixtures/phase2-binary-goldens.json"
)
set_target_properties(
        RhythmGame_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin/$<0:>"
)
include(Catch)

# Complete Standard flows need a GUI application for Qt Quick shortcuts. Keep
# them in an offscreen process, separate from the native tests' QCoreApplication.
qt_add_executable(RhythmGame_flow_test
        qml/StandardFlows.test.cpp
        qml/LegacyGameplay.test.cpp
        qml/GameplayPresentation.test.cpp
        qml/ArenaOverlay.test.cpp
        qml/StandardSelect.test.cpp
        qml/AssetReload.test.cpp
        qml/DefaultThemeLayout.test.cpp)
target_link_libraries(RhythmGame_flow_test PRIVATE
        RhythmGame_lib RhythmGame_qml RhythmGame_qmlplugin
        RhythmGame_lr2_qml RhythmGame_lr2_qmlplugin
        dds tga cim Catch2::Catch2 Qt6::Test)
target_include_directories(RhythmGame_flow_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(RhythmGame_flow_test PRIVATE
        RHYTHMGAME_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
set_target_properties(RhythmGame_flow_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin/$<0:>")
add_dependencies(RhythmGame_test RhythmGame_flow_test)
add_test(NAME StandardGameplayFlowStartup COMMAND RhythmGame_flow_test "[StandardGameplayFlow]")
add_test(NAME LegacyGameplay COMMAND RhythmGame_flow_test "[LegacyGameplay]")
add_test(NAME AssetReload COMMAND RhythmGame_flow_test "[AssetReload]")
set_tests_properties(AssetReload PROPERTIES LABELS "integration;qml")
add_test(NAME DefaultThemeLayout COMMAND RhythmGame_flow_test "[DefaultTheme]")
add_test(NAME ArenaOverlay COMMAND RhythmGame_flow_test "[ArenaOverlay]")
add_test(NAME StandardSelect COMMAND RhythmGame_flow_test "[StandardSelect]")

if (TARGET RhythmGame_theme_reload)
    target_sources(RhythmGame_flow_test PRIVATE qml/ThemeHotReload.test.cpp)
    target_link_libraries(RhythmGame_flow_test PRIVATE RhythmGame_theme_reload)
    add_test(NAME ThemeHotReload COMMAND RhythmGame_flow_test "[ThemeHotReload]")
    set_tests_properties(ThemeHotReload PROPERTIES LABELS "integration;qml")
endif ()

add_test(NAME GameplayLayoutEditor COMMAND Qt6::qmltestrunner
        -input "${CMAKE_CURRENT_SOURCE_DIR}/qml/tst_GameplayLayoutEditor.qml")
set_tests_properties(GameplayLayoutEditor PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=minimal;QT_QUICK_BACKEND=software"
        TIMEOUT 60)
set_tests_properties(StandardGameplayFlowStartup LegacyGameplay DefaultThemeLayout
        GameplayLayoutEditor PROPERTIES LABELS "integration;qml;gameplay")
set_tests_properties(ArenaOverlay PROPERTIES LABELS "integration;qml;network")
set_tests_properties(StandardSelect PROPERTIES LABELS "integration;qml")
if (WIN32)
    add_custom_command(TARGET RhythmGame_flow_test POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:RhythmGame_flow_test>/platforms"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:Qt6::QMinimalIntegrationPlugin>
                "$<TARGET_FILE_DIR:RhythmGame_flow_test>/platforms"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_SOURCE_DIR}/staticAssets/qt.conf"
                "$<TARGET_FILE_DIR:RhythmGame_flow_test>/qt.conf"
            VERBATIM)
    add_custom_command(TARGET RhythmGame_flow_test POST_BUILD
            COMMAND $<IF:$<CONFIG:Debug>,${TOOL_WINDEPLOYQT_DEBUG},${TOOL_WINDEPLOYQT}> --no-translations --no-compiler-runtime
                --qmldir "${CMAKE_SOURCE_DIR}/share/RhythmGame/themes/Default"
                --qmldir "${CMAKE_SOURCE_DIR}/RhythmGameQml"
                $<TARGET_FILE:RhythmGame_flow_test>
            VERBATIM)
endif ()

# boolean cache variable "sanitize"
option(DISABLE_WINDOW_TESTS "Disable tests that launch windows and fail at the sanitizer")
if (DISABLE_WINDOW_TESTS)
    message("Disabling window tests")
    target_compile_definitions(RhythmGame_test PRIVATE DISABLE_WINDOW_TESTS)
endif ()

add_custom_command(TARGET RhythmGame_test POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E create_symlink
        ${CMAKE_SOURCE_DIR}/testOnlyAssets testOnlyAssets)

if (WIN32)
    add_custom_command(TARGET RhythmGame_test POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:RhythmGame_test> $<TARGET_FILE_DIR:RhythmGame_test>
            COMMAND_EXPAND_LISTS
    )
    add_custom_command(TARGET RhythmGame_test POST_BUILD
            COMMAND $<IF:$<CONFIG:Debug>,${TOOL_WINDEPLOYQT_DEBUG},${TOOL_WINDEPLOYQT}> $<$<CONFIG:Debug,RelWithDebInfo>:--pdb> --no-translations --no-compiler-runtime
            $<TARGET_FILE:RhythmGame_test>
            COMMENT "Running windeployqt for tests..."
            COMMAND_EXPAND_LISTS
            VERBATIM
    )
endif ()

catch_discover_tests(RhythmGame_test)

# Catch's verbose listing includes each test's source file, even for untagged
# cases. Keep domain labels independent of test names and Catch filter syntax.
set(native_labels "${CMAKE_CURRENT_BINARY_DIR}/native-labels.cmake")
if(NOT EXISTS "${native_labels}")
    # CTest can list the other tests before the first native build.
    file(WRITE "${native_labels}" "")
endif()
add_custom_command(TARGET RhythmGame_test POST_BUILD
        COMMAND "${CMAKE_COMMAND}" "-DEXECUTABLE=$<TARGET_FILE:RhythmGame_test>"
                "-DOUTPUT=${native_labels}" -P "${CMAKE_CURRENT_SOURCE_DIR}/labels.cmake"
        VERBATIM)
set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${native_labels}")
# ---- End-of-file commands ----

add_folders(Test)
