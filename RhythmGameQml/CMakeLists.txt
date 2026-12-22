set(LR2_SKIN_SOURCES
        Lr2/Lr2NativeCursor.h
        Lr2/Lr2NativeCursor.cpp
        Lr2/Lr2TimelineState.h
        Lr2/Lr2TimelineStateValue.h
        Lr2/Lr2TimelineState.cpp
        Lr2/Lr2TimelineFrameState.h
        Lr2/Lr2TimelineFrameState.cpp
        Lr2/Lr2AnimationFrameState.h
        Lr2/Lr2AnimationFrameState.cpp
        Lr2/Lr2BlendSprite.h
        Lr2/Lr2BlendSprite.cpp
        Lr2/Lr2GameplayFrameState.h
        Lr2/Lr2GameplayFrameState.cpp
        Lr2/Lr2GameplayJudgeState.h
        Lr2/Lr2GameplayJudgeState.cpp
        Lr2/Lr2GameplayPositionTransform.h
        Lr2/Lr2GameplayPositionTransform.cpp
        Lr2/Lr2BarPositionMap.h
        Lr2/Lr2BarPositionMap.cpp
        Lr2/Lr2BarBaseStateResolver.h
        Lr2/Lr2BarBaseStateResolver.cpp
        Lr2/Lr2BarPositionedItem.h
        Lr2/Lr2BarPositionedItem.cpp
        Lr2/Lr2BarTextItem.h
        Lr2/Lr2BarTextItem.cpp
        Lr2/Lr2BarInterpolatedState.h
        Lr2/Lr2BarInterpolatedState.cpp
        Lr2/Lr2SelectVisualState.h
        Lr2/Lr2SelectVisualState.cpp
        Lr2/Lr2SelectNavigationController.h
        Lr2/Lr2SelectNavigationController.cpp
        Lr2/Lr2SelectItemModel.h
        Lr2/Lr2SelectItemModel.cpp
        Lr2/Lr2SelectBarModel.h
        Lr2/Lr2SelectBarModel.cpp
        Lr2/Lr2SelectDetailState.h
        Lr2/Lr2SelectDetailState.cpp
        Lr2/Lr2ChartDataSnapshot.h
        Lr2/Lr2ChartDataSnapshot.cpp
        Lr2/Lr2SelectKeyNavigationFilter.h
        Lr2/Lr2SelectKeyNavigationFilter.cpp
        Lr2/Lr2SkinOptionRules.h
        Lr2/Lr2SkinOptionRules.cpp
        Lr2/Lr2SelectUpdateController.h
        Lr2/Lr2SelectUpdateController.cpp
        Lr2/Lr2SelectBarCell.h
        Lr2/Lr2SelectBarCell.cpp
        Lr2/Lr2SkinClock.h
        Lr2/Lr2SkinClock.cpp
        Lr2/Lr2SkinFrameDriver.h
        Lr2/Lr2SkinFrameDriver.cpp
        Lr2/Lr2SelectInfoTimerBridge.h
        Lr2/Lr2SelectInfoTimerBridge.cpp
        Lr2/Lr2SkinTimerState.h
        Lr2/Lr2SkinTimerState.cpp
        Lr2/Lr2SkinElementTimerState.h
        Lr2/Lr2SkinElementTimerState.cpp
        Lr2/Lr2SkinElementNumberState.h
        Lr2/Lr2SkinElementNumberState.cpp
        Lr2/Lr2SkinElementActiveOptionsState.h
        Lr2/Lr2SkinElementActiveOptionsState.cpp
        Lr2/Lr2SkinElementDescriptorValue.h
        Lr2/Lr2SkinRuntimeTypes.h
        Lr2/Lr2SkinRuntimeTypes.cpp
        Lr2/Lr2SkinRuntime.h
        Lr2/Lr2SkinRuntime.cpp
        Lr2/Lr2SkinSliderGeometry.h
        Lr2/Lr2SkinSliderGeometry.cpp
        Lr2/Lr2BitmapFontTexture.h
        Lr2/Lr2BitmapFontTexture.cpp
        Lr2/Lr2ResolvedTextRegistry.h
        Lr2/Lr2ResolvedTextRegistry.cpp
        Lr2/Lr2ResolvedText.h
        Lr2/Lr2ResolvedText.cpp
)

set(LR2_SKIN_QML_FILES
        Lr2/Lr2SkinUtils.js
        Lr2/Lr2TimelineFrame.qml
        Lr2/Lr2SkinScreenWrapper.qml
        Lr2/Lr2SelectScreen.qml
        Lr2/Lr2DecideScreen.qml
        Lr2/Lr2GameplayScreen.qml
        Lr2/Lr2ResultScreen.qml
        Lr2/Lr2CourseResultScreen.qml
        Lr2/Lr2SkinScene.qml
        Lr2/Lr2SkinElementDelegate.qml
        Lr2/Lr2SelectPointerSurface.qml
        Lr2/Lr2SkinValueResolver.qml
        Lr2/Lr2SkinTiming.qml
        Lr2/Lr2WallClockState.qml
        Lr2/Lr2ScreenState.qml
        Lr2/Lr2ResultState.qml
        Lr2/Lr2RankingState.qml
        Lr2/Lr2SkinSettingsState.qml
        Lr2/Lr2OptionState.qml
        Lr2/Lr2SelectPanelController.qml
        Lr2/Lr2SkinSliderState.qml
        Lr2/Lr2SelectSearchState.qml
        Lr2/Lr2SelectBarGeometry.qml
        Lr2/Lr2SelectPointerController.qml
        Lr2/Lr2ReadmeState.qml
        Lr2/Lr2ReadmeTextElement.qml
        Lr2/Lr2ReadmePointerArea.qml
        Lr2/Lr2SelectHoverState.qml
        Lr2/Lr2SelectSideEffects.qml
        Lr2/Lr2RuntimeOptionBuilder.qml
        Lr2/Lr2SpriteRenderer.qml
        Lr2/Lr2FastSprite.qml
        Lr2/Lr2SkinCursor.qml
        Lr2/Lr2BgaRenderer.qml
        Lr2/Lr2TextElement.qml
        Lr2/Lr2TextRenderer.qml
        Lr2/Lr2BitmapFontText.qml
        Lr2/Lr2SystemFontText.qml
        Lr2/Lr2SelectContext.qml
        Lr2/Lr2PlayContext.qml
        Lr2/Lr2PlayNoteField.qml
        Lr2/Lr2PomyuLayer.qml
        Lr2/Lr2PomyuTimers.qml
        Lr2/Lr2GrooveGaugeRenderer.qml
        Lr2/Lr2NumberRenderer.qml
        Lr2/Lr2BarSpriteRenderer.qml
        Lr2/Lr2BarTextRenderer.qml
        Lr2/Lr2BarNumberRenderer.qml
        Lr2/Lr2BarGraphRenderer.qml
        Lr2/Lr2BarDistributionGraphRenderer.qml
        Lr2/Lr2ResultChartRenderer.qml
        Lr2/Lr2NoteChartRenderer.qml
        Lr2/Lr2BpmChartRenderer.qml
        Lr2/Lr2TimingChartRenderer.qml
        Lr2/Lr2TimingVisualizerRenderer.qml
)

set(LR2_SKIN_SHADERS
        Lr2/Lr2AddBlend.frag
        Lr2/Lr2BlendSprite.vert
        Lr2/Lr2BlendSprite.frag
        Lr2/Lr2FastSprite.frag
        Lr2/Lr2SpriteAtlas.frag
        Lr2/Lr2InvertBlend.frag
)

set(RHYTHM_GAME_QML_SOURCES
        DiscordIpcClient.h
        DiscordIpcClient.cpp
        FileWatch.h
        FontResolver.h
        FontResolver.cpp
        InputAttached.h
        InputAttached.cpp
        QmlForeignTypes.h
        QmlUtils.h
        QmlUtils.cpp
        Rg.h
        Rg.cpp
        ScreenContexts.h
        ScreenContexts.cpp
        items/BgaBitmapOutput.h
        items/BgaBitmapOutput.cpp
        providers/AvatarImageProvider.h
        providers/AvatarImageProvider.cpp
        providers/DxaImageProvider.h
        providers/DxaImageProvider.cpp
        providers/LiveImages.cpp
        providers/LiveImages.h
        providers/IniImageProvider.h
        providers/IniImageProvider.cpp
        providers/Lr2FontImageProvider.h
        providers/Lr2FontImageProvider.cpp
        providers/SongAssetImageProvider.h
        providers/SongAssetImageProvider.cpp
)

set(RHYTHM_GAME_QML_FILES
        ScoreDetails.qml
        ContentFrame.qml
        DiscordActivity.qml
        DiscordArenaJoin.qml
        Log.qml
        ColorChanger.qml
        LegacySkinCustomizeOverlay.qml
        LegacySkinCustomizePlacementFrame.qml
        OverlayResizeHandle.qml
        Arena/ArenaRoom.qml
        Arena/ArenaAvatar.qml
        Arena/ArenaSelectStrip.qml
        Arena/ArenaRosterView.qml
        TransientInputFocus.qml
        TransientInputFocusDismissLayer.qml
        PendingReplyGroup.qml
        StandardRanking.qml
        StandardSelectOptions.qml
        StandardSelectState.qml
        StandardSelectReload.qml
        StandardSelectSession.qml
        StandardSelectActions.qml
        StandardSelectModelAdapter.qml
        StandardSelectNavigation.qml
        StandardSelectInput.qml
        StandardSelectShortcuts.qml
        StandardSelectController.qml
        StandardSelectListView.qml
        StandardSelectPreview.qml
        StandardInputKeys.qml
        StandardMainActions.qml
        StandardMainController.qml
        StandardMultiplayerFlow.qml
        StandardArenaOverlay.qml
        StandardArenaSelectOverlay.qml
        StandardArenaGameplayOverlay.qml
        StandardArenaResultOverlay.qml
        StandardDecideFlow.qml
        StandardResultInput.qml
        StandardChartRetry.qml
        StandardGameplayFlow.qml
        BgaLayerOutput.qml
        StandardGameplayBga.qml
        StandardGameplaySpeedControls.qml
        StandardGameplayTarget.qml
        StandardGameplayViewport.qml
        GameplaySession.qml
        StandardGameplayInput.qml
        StandardGameplayAttemptState.qml
        Arena/ArenaChatView.qml
        Arena/ArenaChatActivityRail.qml
        Arena/ArenaPanelTabs.qml
        Arena/ArenaTypography.qml
        Arena/ArenaSelectionSummary.qml
        Arena/ArenaSelectPanel.qml
        Arena/ArenaGameplayOverlay.qml
        Arena/ArenaJudgementBreakdown.qml
        Arena/ArenaCompetitionText.qml
        Arena/ArenaResultOverlay.qml
        Arena/ArenaOverlayPlacementFrame.qml
        Arena/ArenaOverlayResizeHandle.qml
)

set_source_files_properties(TransientInputFocus.qml StandardInputKeys.qml
        StandardSelectOptions.qml PROPERTIES
        QT_QML_SINGLETON_TYPE TRUE
)
set_source_files_properties(GameplaySession.qml PROPERTIES QT_QML_INTERNAL_TYPE TRUE)

set(RHYTHM_GAME_QML_SHADERS
        ColorChanger.frag
)

qt_add_library(RhythmGame_qml STATIC)
target_link_libraries(RhythmGame_qml PUBLIC RhythmGame_lib Qt6::Network)
target_include_directories(RhythmGame_qml PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/providers
        ${CMAKE_CURRENT_SOURCE_DIR}/items
        ${CMAKE_CURRENT_SOURCE_DIR}
)

qt_policy(SET QTP0001 NEW)
qt_policy(SET QTP0004 NEW)
qt_policy(SET QTP0005 NEW)
qt_add_qml_module(RhythmGame_qml
        URI RhythmGameQml
        VERSION 1.0
        DEPENDENCIES QtQuick QtMultimedia
        SOURCES
        ${RHYTHM_GAME_QML_SOURCES}
        QML_FILES
        ${RHYTHM_GAME_QML_FILES}
)

qt6_add_shaders(RhythmGame_qml "shaders"
        BATCHABLE
        PREFIX
        "/"
        FILES
        ${RHYTHM_GAME_QML_SHADERS}
)

foreach(lr2_qml_file IN LISTS LR2_SKIN_QML_FILES)
    get_filename_component(lr2_qml_alias "${lr2_qml_file}" NAME)
    set_source_files_properties("${lr2_qml_file}" PROPERTIES
            QT_RESOURCE_ALIAS "${lr2_qml_alias}"
    )
endforeach()

qt_add_library(RhythmGame_lr2_qml STATIC)
target_link_libraries(RhythmGame_lr2_qml PUBLIC RhythmGame_lib PRIVATE RhythmGame_qml)
target_include_directories(RhythmGame_lr2_qml PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/Lr2
)

qt_add_qml_module(RhythmGame_lr2_qml
        URI RhythmGameQml.Lr2
        VERSION 1.0
        OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Lr2"
        DEPENDENCIES
        TARGET RhythmGame_qml
        SOURCES
        ${LR2_SKIN_SOURCES}
        QML_FILES
        ${LR2_SKIN_QML_FILES}
)

if(MSVC)
    # Qt 6.11 qmlcachegen omits the template disambiguator on dependent calls
    # and instantiates QJSEngine::fromPrimitiveValue with unreachable fallbacks.
    foreach(qml_target IN ITEMS RhythmGame_qml RhythmGame_lr2_qml)
        get_target_property(cache_sources ${qml_target} SOURCES)
        list(FILTER cache_sources INCLUDE REGEX "/qmlcache/.*_qml[.]cpp$")
        if(cache_sources)
            set_property(SOURCE ${cache_sources} APPEND PROPERTY COMPILE_OPTIONS /wd4864 /wd4702)
        endif()
    endforeach()
endif()

qt6_add_shaders(RhythmGame_lr2_qml "lr2_shaders"
        BATCHABLE
        PREFIX
        "/"
        FILES
        ${LR2_SKIN_SHADERS}
)

# qmlimportscanner always scans an executable target's CMake SOURCE_DIR.
# Define the executable in this directory scope so only real QML roots are scanned.
include(${PROJECT_SOURCE_DIR}/src/CMakeLists.txt)
