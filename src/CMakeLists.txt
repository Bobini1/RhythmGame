if (WIN32)
    enable_language("RC")
    qt_add_executable(RhythmGame_exe
            ${PROJECT_SOURCE_DIR}/src/main.cpp
            ${PROJECT_SOURCE_DIR}/staticAssets/RhythmGame.rc
    )
    set_target_properties(RhythmGame_exe PROPERTIES
            WIN32_EXECUTABLE $<IF:$<CONFIG:Debug,RelWithDebInfo>,FALSE,TRUE>
            OUTPUT_NAME RhythmGame
            # use main() as entry point
            LINK_FLAGS "/ENTRY:mainCRTStartup"
    )
else ()
    qt_add_executable(RhythmGame_exe
            ${PROJECT_SOURCE_DIR}/src/main.cpp
    )
endif ()
add_executable(RhythmGame::exe ALIAS RhythmGame_exe)

set_source_files_properties("${RhythmGame_LICENSE_FILE}" PROPERTIES
        QT_RESOURCE_ALIAS LICENSE.md
)

qt_add_resources(
        RhythmGame_exe
        "text_files"
        BASE
        "${PROJECT_SOURCE_DIR}"
        FILES
        ${PROJECT_SOURCE_DIR}/ATTRIBUTIONS.md
        "${RhythmGame_LICENSE_FILE}"
)

set_target_properties(
        RhythmGame_exe PROPERTIES
        OUTPUT_NAME RhythmGame
        EXPORT_NAME exe
        RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin/$<0:>"
        QT_QML_IMPORT_SCANNER_EXTRA_ROOT_PATHS
        "${PROJECT_SOURCE_DIR}/share/RhythmGame/themes/Default"
)

target_include_directories(RhythmGame_exe PRIVATE ${PROJECT_SOURCE_DIR}/RhythmGameQml)
target_compile_features(RhythmGame_exe PRIVATE cxx_std_20)
target_link_libraries(
        RhythmGame_exe
        PRIVATE
        RhythmGame_lib
        RhythmGame_qmlplugin
        RhythmGame_lr2_qmlplugin
        tga
        cim
        dds
)

include(${PROJECT_SOURCE_DIR}/cmake/translations.cmake)

if (RhythmGame_DEVELOPER_MODE)
    if (WIN32)
        find_program(TOOL_WINDEPLOYQT NAMES windeployqt)
        find_program(TOOL_WINDEPLOYQT_DEBUG NAMES windeployqt.debug.bat)
    endif ()
    include(${PROJECT_SOURCE_DIR}/cmake/build-dir-setup.cmake)
endif ()

qt_import_qml_plugins(RhythmGame_exe)

# Isolate the private Qt dependency from the game and its other QML modules.
if (Qt6_VERSION VERSION_GREATER_EQUAL 6.12)
    find_package(Qt6QmlPreviewPrivate QUIET)
    if (TARGET Qt6::QmlPreviewPrivate AND QT_FEATURE_qml_debug)
        qt_add_library(RhythmGame_theme_reload STATIC
                ${PROJECT_SOURCE_DIR}/src/themes/ThemeHotReload.h
                ${PROJECT_SOURCE_DIR}/src/themes/ThemeHotReload.cpp
        )
        target_compile_features(RhythmGame_theme_reload PRIVATE cxx_std_20)
        target_link_libraries(RhythmGame_theme_reload PRIVATE Qt6::QmlPreviewPrivate)
        target_compile_definitions(RhythmGame_exe PRIVATE RHYTHMGAME_THEME_HOT_RELOAD)
        target_link_libraries(RhythmGame_exe PRIVATE RhythmGame_theme_reload)
    else ()
        message(STATUS "Qt preview support unavailable, building without theme hot reload")
    endif ()
endif ()
