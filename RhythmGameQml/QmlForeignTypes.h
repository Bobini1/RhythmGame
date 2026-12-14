#ifndef QMLFOREIGNTYPES_H
#define QMLFOREIGNTYPES_H

#include "input/GamepadManager.h"
#include "input/InputTranslator.h"
#include "gameplay/ChartLoader.h"
#include "platform/FileQuery.h"
#include "app/Logger.h"
#include "online/OnlineScores.h"
#include "online/OnlineProfileInfo.h"
#include "profiles/ProfileList.h"
#include "app/ProgramSettings.h"
#include "scores/importers/ReplayImportOperation.h"
#include "library/RootSongFoldersConfig.h"
#include "scores/ScoreDb.h"
#include "online/ScoreSyncOperation.h"
#include "library/SongDirectoryFilePathFetcher.h"
#include "library/SongFolderFactory.h"
#include "themes/Themes.h"
#include "support/PendingReply.h"
#include "app/Languages.h"
#include "library/SongAssetStore.h"
#include "profiles/Profile.h"
#include "library/ChartFolderModel.h"
#include "library/Tables.h"
#include "audio/AudioEngine.h"
#include "arena/ArenaChatModel.h"
#include "arena/ArenaAvailabilityIndex.h"
#include "arena/ArenaMemberListModel.h"
#include "arena/ArenaOpponentTarget.h"
#include "arena/ArenaResultModel.h"
#include "arena/ArenaRoomListModel.h"
#include "arena/ArenaSession.h"
#include "arena/ArenaStandingsModel.h"

#include "charts/BmsNotes.h"
#include "gameplay/ChartRunner.h"
#include "gameplay/CourseRunner.h"
#include "scores/BmsReplayData.h"
#include "scores/BmsGaugeHistory.h"
#include "gameplay/BmsPoints.h"
#include "gameplay/HitEvent.h"
#include "InputAttached.h"
#include "QmlUtils.h"
#include "scores/ScoreReplayer.h"
#include "gameplay/Bga.h"
#include "audio/AudioPlayer.h"
#include "audio/ChartAudioPlayer.h"

#include <QQmlEngine>
#include <QStringListModel>
#include <QtCore/qassert.h>
#include <QtQml/qqmlregistration.h>

namespace qml {

struct LoggerForeign
{
    Q_GADGET
    QML_FOREIGN(app::Logger)
    QML_NAMED_ELEMENT(Logger)
    QML_SINGLETON

  public:
    inline static app::Logger* instance = nullptr;

    static auto create(QQmlEngine*, QJSEngine*) -> app::Logger*
    {
        Q_ASSERT(instance != nullptr);
        QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
        return instance;
    }
};

struct InputTranslatorForeign
{
    Q_GADGET
    QML_FOREIGN(input::InputTranslator)
    QML_NAMED_ELEMENT(InputTranslator)
    QML_UNCREATABLE("InputTranslator is provided by Rg.inputTranslator")
};

struct AnalogAxisConfigForeign
{
    Q_GADGET
    QML_FOREIGN(input::AnalogAxisConfig)
    QML_NAMED_ELEMENT(AnalogAxisConfig)
};

struct ProfileForeign
{
    Q_GADGET
    QML_FOREIGN(profiles::Profile)
    QML_NAMED_ELEMENT(Profile)
    QML_UNCREATABLE("Profile is managed by ProfileList")
};

struct ArenaSessionForeign
{
    Q_GADGET
    QML_FOREIGN(arena::ArenaSession)
    QML_NAMED_ELEMENT(ArenaSession)
    QML_UNCREATABLE("ArenaSession is provided by Rg.arenaSession")
};

struct ArenaAvailabilityIndexForeign
{
    Q_GADGET
    QML_FOREIGN(arena::ArenaAvailabilityIndex)
    QML_NAMED_ELEMENT(ArenaAvailabilityIndex)
    QML_UNCREATABLE("Arena availability is provided by ArenaSession")
};

struct ArenaStandingsModelForeign
{
    Q_GADGET
    QML_FOREIGN(arena::ArenaStandingsModel)
    QML_NAMED_ELEMENT(ArenaStandingsModel)
    QML_UNCREATABLE("ArenaStandingsModel is provided by ArenaSession")
};

struct ArenaResultModelForeign
{
    Q_GADGET
    QML_FOREIGN(arena::ArenaResultModel)
    QML_NAMED_ELEMENT(ArenaResultModel)
    QML_UNCREATABLE("ArenaResultModel is provided by ArenaSession")
};

struct ArenaOpponentTargetForeign
{
    Q_GADGET
    QML_FOREIGN(arena::ArenaOpponentTarget)
    QML_NAMED_ELEMENT(ArenaOpponentTarget)
    QML_UNCREATABLE("ArenaOpponentTarget is provided by ArenaSession")
};

struct ChartFolderModelForeign
{
    Q_GADGET
    QML_FOREIGN(library::ChartFolderModel)
    QML_NAMED_ELEMENT(ChartFolderModel)
};

#define RHYTHMGAME_QML_ANONYMOUS_FOREIGN(WrapperName, ForeignType)             \
    struct WrapperName                                                         \
    {                                                                          \
        Q_GADGET                                                               \
        QML_FOREIGN(ForeignType)                                               \
        QML_ANONYMOUS                                                          \
        QML_UNCREATABLE("Provided by the game")                                \
    }

RHYTHMGAME_QML_ANONYMOUS_FOREIGN(ProgramSettingsForeign,
                                 app::ProgramSettings);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(ChartLoaderForeign,
                                 gameplay::ChartLoader);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(RootSongFoldersConfigForeign,
                                 library::RootSongFoldersConfig);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(SongFolderFactoryForeign,
                                 library::SongFolderFactory);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(SongDirectoryFilePathFetcherForeign,
                                 library::SongDirectoryFilePathFetcher);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(FileQueryForeign, platform::FileQuery);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(ThemesForeign, themes::Themes);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(GamepadManagerForeign, input::GamepadManager);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(ProfileListForeign,
                                 profiles::ProfileList);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(BattleProfilesForeign,
                                 profiles::BattleProfiles);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(VarsForeign, profiles::Vars);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(GeneralVarsForeign,
                                 profiles::GeneralVars);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(ScoreDbForeign, scores::ScoreDb);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(ScoreSyncOperationForeign,
                                 online::ScoreSyncOperation);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(ReplayImportOperationForeign,
                                 scores::importers::ReplayImportOperation);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(TablesForeign, library::Tables);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(LanguagesForeign,
                                 app::Languages);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(AudioEngineForeign, audio::AudioEngine);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(OnlineScoresForeign,
                                 online::OnlineScores);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(PendingReplyForeign, support::PendingReply);
struct ArenaRoomListModelForeign
{
    Q_GADGET
    QML_FOREIGN(arena::ArenaRoomListModel)
    QML_ANONYMOUS
    QML_UNCREATABLE("Arena room models are provided by ArenaSession")
};

struct ArenaMemberListModelForeign
{
    Q_GADGET
    QML_FOREIGN(arena::ArenaMemberListModel)
    QML_ANONYMOUS
    QML_UNCREATABLE("Arena member models are provided by ArenaSession")
};

struct ArenaChatModelForeign
{
    Q_GADGET
    QML_FOREIGN(arena::ArenaChatModel)
    QML_ANONYMOUS
    QML_UNCREATABLE("Arena chat models are provided by ArenaSession")
};
struct SongAssetStoreForeign
{
    Q_GADGET
    QML_FOREIGN(library::SongAssetStore)
    QML_ANONYMOUS
    QML_UNCREATABLE("Song assets are provided by Rg.songAssets")
};

struct LevelForeign
{
    Q_GADGET
    QML_FOREIGN(library::Level)
    QML_VALUE_TYPE(level)
};

struct CourseForeign
{
    Q_GADGET
    QML_FOREIGN(library::Course)
    QML_VALUE_TYPE(course)
};

struct TrophyForeign
{
    Q_GADGET
    QML_FOREIGN(library::Trophy)
    QML_VALUE_TYPE(trophy)
};

struct TableForeign
{
    Q_GADGET
    QML_FOREIGN(library::Table)
    QML_VALUE_TYPE(table)
};

struct EntryForeign
{
    Q_GADGET
    QML_FOREIGN(library::Entry)
    QML_VALUE_TYPE(entry)
};

struct TableInfoForeign
{
    Q_GADGET
    QML_FOREIGN(library::TableInfo)
    QML_VALUE_TYPE(tableInfo)
};

struct ChartRunnerForeign
{
    Q_GADGET
    QML_FOREIGN(gameplay::ChartRunner)
    QML_NAMED_ELEMENT(ChartRunner)
    QML_UNCREATABLE("Supplied by the game")
};

struct CourseRunnerForeign
{
    Q_GADGET
    QML_FOREIGN(gameplay::CourseRunner)
    QML_NAMED_ELEMENT(CourseRunner)
    QML_UNCREATABLE("Supplied by the game")
};

struct ChartDataForeign
{
    Q_GADGET
    QML_FOREIGN(charts::ChartData)
    QML_NAMED_ELEMENT(ChartData)
    QML_UNCREATABLE("Supplied by the game")
};

struct PlayerForeign
{
    Q_GADGET
    QML_FOREIGN(gameplay::Player)
    QML_NAMED_ELEMENT(Player)
    QML_UNCREATABLE("Supplied by the game")
};

struct AutoPlayerForeign
{
    Q_GADGET
    QML_FOREIGN(gameplay::AutoPlayer)
    QML_NAMED_ELEMENT(AutoPlayer)
    QML_UNCREATABLE("Supplied by the game")
};

struct BmsGaugeForeign
{
    Q_GADGET
    QML_FOREIGN(gameplay::rules::BmsGauge)
    QML_NAMED_ELEMENT(BmsGauge)
    QML_UNCREATABLE("Supplied by the game")
};

struct BmsLiveScoreForeign
{
    Q_GADGET
    QML_FOREIGN(gameplay::BmsLiveScore)
    QML_NAMED_ELEMENT(BmsLiveScore)
    QML_UNCREATABLE("Supplied by the game")
};

struct BmsNotesForeign
{
    Q_GADGET
    QML_FOREIGN(charts::BmsNotes)
    QML_NAMED_ELEMENT(BmsNotes)
    QML_UNCREATABLE("Supplied by the game")
};

struct BmsScoreForeign
{
    Q_GADGET
    QML_FOREIGN(scores::BmsScore)
    QML_NAMED_ELEMENT(BmsScore)
    QML_UNCREATABLE("Supplied by the game")
};

struct BmsScoreCourseForeign
{
    Q_GADGET
    QML_FOREIGN(scores::BmsScoreCourse)
    QML_NAMED_ELEMENT(BmsScoreCourse)
    QML_UNCREATABLE("Supplied by the game")
};

struct BmsResultCourseForeign
{
    Q_GADGET
    QML_FOREIGN(scores::BmsResultCourse)
    QML_NAMED_ELEMENT(BmsResultCourse)
    QML_UNCREATABLE("Supplied by the game")
};

struct BmsPointsForeign
{
    Q_GADGET
    QML_FOREIGN(gameplay::BmsPoints)
    QML_VALUE_TYPE(bmsPoints)
};

struct BmsResultForeign
{
    Q_GADGET
    QML_FOREIGN(scores::BmsResult)
    QML_NAMED_ELEMENT(BmsResult)
    QML_UNCREATABLE("Supplied by the game")
};

struct BmsReplayDataForeign
{
    Q_GADGET
    QML_FOREIGN(scores::BmsReplayData)
    QML_NAMED_ELEMENT(BmsReplayData)
    QML_UNCREATABLE("Supplied by the game")
};

struct BmsGaugeHistoryForeign
{
    Q_GADGET
    QML_FOREIGN(scores::BmsGaugeHistory)
    QML_NAMED_ELEMENT(BmsGaugeHistory)
    QML_UNCREATABLE("Supplied by the game")
};

struct HitEventForeign
{
    Q_GADGET
    QML_FOREIGN(gameplay::HitEvent)
    QML_VALUE_TYPE(hitEvent)
};

struct BgaForeign
{
    Q_GADGET
    QML_FOREIGN(gameplay::Bga)
    QML_NAMED_ELEMENT(Bga)
    QML_UNCREATABLE("Supplied by the game")
};

struct BgaContainerForeign
{
    Q_GADGET
    QML_FOREIGN(gameplay::BgaContainer)
    QML_NAMED_ELEMENT(BgaContainer)
    QML_UNCREATABLE("Supplied by the game")
};

struct KeyForeign
{
    Q_GADGET
    QML_FOREIGN(input::Key)
    QML_VALUE_TYPE(key)
};

struct GamepadForeign
{
    Q_GADGET
    QML_FOREIGN(input::Gamepad)
    QML_VALUE_TYPE(gamepad)
};

struct MidiDeviceForeign
{
    Q_GADGET
    QML_FOREIGN(input::MidiDevice)
    QML_VALUE_TYPE(midiDevice)
};

struct OnlineProfileInfoForeign
{
    Q_GADGET
    QML_FOREIGN(online::OnlineProfileInfo)
    QML_VALUE_TYPE(onlineProfileInfo)
};

struct NoteForeign
{
    Q_GADGET
    QML_FOREIGN(charts::Note)
    QML_VALUE_TYPE(note)
};

struct InputForeign
{
    Q_GADGET
    QML_FOREIGN(qml::InputAttached)
    QML_ATTACHED(qml::InputAttached)
    QML_NAMED_ELEMENT(Input)
    QML_UNCREATABLE("Supplied by the game")
};

struct AudioPlayerForeign
{
    Q_GADGET
    QML_FOREIGN(audio::AudioPlayer)
    QML_NAMED_ELEMENT(AudioPlayer)
};

struct ChartAudioPlayerForeign
{
    Q_GADGET
    QML_FOREIGN(audio::ChartAudioPlayer)
    QML_NAMED_ELEMENT(ChartAudioPlayer)
};

struct ScoreReplayerForeign
{
    Q_GADGET
    QML_FOREIGN(scores::ScoreReplayer)
    QML_NAMED_ELEMENT(ScoreReplayer)
};

struct OnlineRankingModelForeign
{
    Q_GADGET
    QML_FOREIGN(online::OnlineRankingModel)
    QML_NAMED_ELEMENT(OnlineRankingModel)
};

struct RankingEntryForeign
{
    Q_GADGET
    QML_FOREIGN(online::RankingEntry)
    QML_VALUE_TYPE(rankingEntry)
};

struct OnlineUserDataForeign
{
    Q_GADGET
    QML_FOREIGN(profiles::OnlineUserData)
    QML_VALUE_TYPE(onlineUserData)
};

struct TachiDataForeign
{
    Q_GADGET
    QML_FOREIGN(profiles::TachiData)
    QML_VALUE_TYPE(tachiData)
};

struct QmlUtilsForeign
{
    Q_GADGET
    QML_FOREIGN(qml::QmlUtilsAttached)
    QML_ATTACHED(qml::QmlUtilsAttached)
    QML_NAMED_ELEMENT(QmlUtils)
    QML_UNCREATABLE("Supplied by the game")
};

namespace JudgementForeign {
Q_NAMESPACE
QML_FOREIGN_NAMESPACE(gameplay::judgement)
QML_NAMED_ELEMENT(Judgement)
}

namespace BmsKeyForeign {
Q_NAMESPACE
QML_FOREIGN_NAMESPACE(input)
QML_NAMED_ELEMENT(BmsKey)
}

namespace DpOptionsForeign {
Q_NAMESPACE
QML_FOREIGN_NAMESPACE(profiles::dp_options)
QML_NAMED_ELEMENT(DpOptions)
}

namespace HiSpeedFixForeign {
Q_NAMESPACE
QML_FOREIGN_NAMESPACE(profiles::hi_speed_fix)
QML_NAMED_ELEMENT(HiSpeedFix)
}

namespace GaugeModeForeign {
Q_NAMESPACE
QML_FOREIGN_NAMESPACE(profiles::gauge_mode)
QML_NAMED_ELEMENT(GaugeMode)
}

namespace ScoreTargetForeign {
Q_NAMESPACE
QML_FOREIGN_NAMESPACE(profiles::score_target)
QML_NAMED_ELEMENT(ScoreTarget)
}

namespace SelectSortModeForeign {
Q_NAMESPACE
QML_FOREIGN_NAMESPACE(profiles::select_sort_mode)
QML_NAMED_ELEMENT(SelectSortMode)
}

namespace SelectKeymodeFilterForeign {
Q_NAMESPACE
QML_FOREIGN_NAMESPACE(profiles::select_keymode_filter)
QML_NAMED_ELEMENT(SelectKeymodeFilter)
}

namespace NoteOrderAlgorithmForeign {
Q_NAMESPACE
QML_FOREIGN_NAMESPACE(profiles::note_order_algorithm)
QML_NAMED_ELEMENT(NoteOrderAlgorithm)
}

RHYTHMGAME_QML_ANONYMOUS_FOREIGN(TimeForeign, charts::Time);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(StringListModelForeign, QStringListModel);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(BpmChangeForeign, charts::BpmChange);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(SnapForeign, charts::Snap);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(CoursePlayerForeign,
                                 gameplay::CoursePlayer);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(JudgementCountsForeign,
                                 gameplay::JudgementCounts);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(BmsGaugeInfoForeign,
                                 scores::BmsGaugeInfo);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(MappingForeign, input::Mapping);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(RootSongFolderForeign,
                                 library::RootSongFolder);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(RootSongFoldersForeign,
                                 library::RootSongFolders);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(ScanningQueueForeign,
                                 library::ScanningQueue);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(ThemeFamilyForeign,
                                 themes::ThemeFamily);
RHYTHMGAME_QML_ANONYMOUS_FOREIGN(ScreenForeign, themes::Screen);

#undef RHYTHMGAME_QML_ANONYMOUS_FOREIGN

} // namespace qml

#endif // QMLFOREIGNTYPES_H
