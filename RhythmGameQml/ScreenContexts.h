#ifndef RHYTHMGAME_SCREENCONTEXTS_H
#define RHYTHMGAME_SCREENCONTEXTS_H

#include "gameplay/ChartRunner.h"
#include "gameplay/CourseRunner.h"
#include "arena/ArenaSession.h"
#include "gameplay/ChartLoader.h"

#include <QPointer>
#include <QQmlListProperty>
#include <QtQml/qqmlregistration.h>

namespace qml {
class ResultContext;
class CourseResultContext;

/** Screen input shared by single-chart and course gameplay, including decide.
 */
class GameplayContext final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("GameplayContext is supplied by the screen host")
    Q_PROPERTY(
      charts::ChartData* chartData READ chartData NOTIFY stageChanged)
    Q_PROPERTY(QQmlListProperty<gameplay::Player> players READ qmlPlayers
                 NOTIFY stageChanged)
    Q_PROPERTY(gameplay::BgaContainer* bga READ bga NOTIFY bgaChanged)
    Q_PROPERTY(gameplay::ChartRunner::Status status READ status NOTIFY
                 statusChanged)
    Q_PROPERTY(charts::ChartData::Keymode keymode READ keymode NOTIFY
                 stageChanged)
    Q_PROPERTY(bool isArena READ isArena CONSTANT)
    Q_PROPERTY(bool arenaActive READ arenaActive NOTIFY arenaActiveChanged)
    Q_PROPERTY(QVariant course READ course CONSTANT)
    Q_PROPERTY(QQmlListProperty<gameplay::CoursePlayer> coursePlayers READ
                 qmlCoursePlayers NOTIFY stageChanged)
    Q_PROPERTY(int stageIndex READ stageIndex NOTIFY stageChanged)
    Q_PROPERTY(int stageCount READ stageCount CONSTANT)
    Q_PROPERTY(QQmlListProperty<charts::ChartData> charts READ qmlCharts
                 CONSTANT)
    Q_PROPERTY(QList<int> inputMapping READ inputMapping WRITE setInputMapping
                 NOTIFY inputMappingChanged)

  public:
    GameplayContext(QObject* runner, arena::ArenaSession* arenaSession);
    auto chartData() const -> charts::ChartData*;
    auto players() const -> QList<gameplay::Player*>;
    auto bga() const -> gameplay::BgaContainer*;
    auto status() const -> gameplay::ChartRunner::Status;
    auto keymode() const -> charts::ChartData::Keymode;
    auto isArena() const -> bool;
    auto arenaActive() const -> bool;
    auto arenaSession() const -> arena::ArenaSession* { return session; }
    auto course() const -> QVariant;
    auto coursePlayers() const -> QList<gameplay::CoursePlayer*>;
    auto stageIndex() const -> int;
    auto stageCount() const -> int;
    auto charts() const -> QList<charts::ChartData*>;
    auto qmlPlayers() -> QQmlListProperty<gameplay::Player>;
    auto qmlCoursePlayers() -> QQmlListProperty<gameplay::CoursePlayer>;
    auto qmlCharts() -> QQmlListProperty<charts::ChartData>;
    auto inputMapping() const -> QList<int>;
    void setInputMapping(const QList<int>& mapping);
    auto runner() const -> QObject*;
    /** Requests the ready stage's start after presentation is prepared.
     * Arena holds accepted requests until the synchronized start.
     */
    Q_INVOKABLE bool start();
    /** Saves this stage once. Returns null while it is still loading. */
    Q_INVOKABLE qml::ResultContext* finishStage();
    /** Advances a completed course stage. False if final or unavailable. */
    Q_INVOKABLE bool nextStage();
    /** Saves the course summary after its final stage. Repeated calls reuse it.
     */
    Q_INVOKABLE qml::CourseResultContext* finishCourse();

  signals:
    void stageChanged();
    void bgaChanged();
    void statusChanged();
    void inputMappingChanged();
    void arenaActiveChanged();

  private:
    void refreshStage();
    QPointer<gameplay::ChartRunner> chartRunner;
    QPointer<gameplay::CourseRunner> courseRunner;
    QPointer<ResultContext> stageResult;
    QPointer<CourseResultContext> courseResult;
    QPointer<charts::ChartData> currentChartData;
    QList<gameplay::Player*> currentPlayers;
    QList<gameplay::CoursePlayer*> courseParticipants;
    QList<charts::ChartData*> chartMetadata;
    QVariant courseDefinition;
    int currentStageIndex{};
    charts::ChartData::Keymode effectiveKeymode{
        charts::ChartData::Keymode::K7
    };
    bool lifecycleBusy{};
    bool arenaManaged{};
    QPointer<arena::ArenaSession> session;
};

/** One participant in a normal chart result, including a course-stage result.
 */
class ResultPlayer final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("ResultPlayer is supplied by ResultContext")
    Q_PROPERTY(profiles::Profile* profile READ profile CONSTANT)
    Q_PROPERTY(scores::BmsScore* score READ score CONSTANT)
  public:
    ResultPlayer(profiles::Profile* profile,
                 scores::BmsScore* score,
                 QObject* parent);
    auto profile() const -> profiles::Profile*
    {
        return playerProfile;
    }
    auto score() const -> scores::BmsScore* { return playerScore; }

  private:
    QPointer<profiles::Profile> playerProfile;
    QPointer<scores::BmsScore> playerScore;
};

/** One participant in the overall course result. */
class CourseResultPlayer final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("CourseResultPlayer is supplied by CourseResultContext")
    Q_PROPERTY(profiles::Profile* profile READ profile CONSTANT)
    Q_PROPERTY(scores::BmsScoreCourse* score READ score CONSTANT)
  public:
    CourseResultPlayer(profiles::Profile* profile,
                       scores::BmsScoreCourse* score,
                       QObject* parent);
    auto profile() const -> profiles::Profile*
    {
        return playerProfile;
    }
    auto score() const -> scores::BmsScoreCourse*
    {
        return playerScore;
    }

  private:
    QPointer<profiles::Profile> playerProfile;
    QPointer<scores::BmsScoreCourse> playerScore;
};

/** Fixed metadata and scores for one completed chart. */
class ResultContext final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("ResultContext is supplied by the screen host")
    Q_PROPERTY(charts::ChartData* chartData READ chartData CONSTANT)
    Q_PROPERTY(QQmlListProperty<qml::ResultPlayer> players READ
                 qmlPlayers CONSTANT)
    Q_PROPERTY(
      qml::GameplayContext* gameplay READ gameplay CONSTANT)
    Q_PROPERTY(QString arenaRoundId READ arenaRoundId CONSTANT)
    Q_PROPERTY(bool arenaActive READ arenaActive NOTIFY arenaActiveChanged)
    Q_PROPERTY(QVariant course READ course CONSTANT)
    Q_PROPERTY(int stageIndex READ stageIndex CONSTANT)
    Q_PROPERTY(int stageCount READ stageCount CONSTANT)
  public:
    ResultContext(const QList<scores::BmsScore*>& scores,
                  const QList<profiles::Profile*>& profiles,
                  charts::ChartData* chartData,
                  GameplayContext* gameplay,
                  QString arenaRoundId = {});
    auto chartData() const -> charts::ChartData*
    {
        return completedChart;
    }
    auto players() const -> QList<ResultPlayer*> { return participants; }
    auto qmlPlayers() -> QQmlListProperty<ResultPlayer>;
    auto gameplay() const -> GameplayContext* { return originatingPlay; }
    auto arenaRoundId() const -> QString { return completedArenaRoundId; }
    auto arenaActive() const -> bool;
    auto course() const -> QVariant { return completedCourse; }
    auto stageIndex() const -> int { return completedStageIndex; }
    auto stageCount() const -> int { return completedStageCount; }

  signals:
    void arenaActiveChanged();

  private:
    QPointer<charts::ChartData> completedChart;
    QList<ResultPlayer*> participants;
    QPointer<GameplayContext> originatingPlay;
    QPointer<arena::ArenaSession> session;
    QString completedArenaRoundId;
    QVariant completedCourse;
    int completedStageIndex{};
    int completedStageCount{ 1 };
};

/** Fixed metadata and aggregate scores for a completed course. */
class CourseResultContext final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("CourseResultContext is supplied by the screen host")
    Q_PROPERTY(library::Course course READ course CONSTANT)
    Q_PROPERTY(QQmlListProperty<charts::ChartData> charts READ qmlCharts
                 CONSTANT)
    Q_PROPERTY(QQmlListProperty<qml::CourseResultPlayer> players
                 READ qmlPlayers CONSTANT)
  public:
    CourseResultContext(const QList<scores::BmsScoreCourse*>& scores,
                        const QList<profiles::Profile*>& profiles,
                        QList<charts::ChartData*> charts,
                        library::Course course);
    auto course() const -> library::Course { return completedCourse; }
    auto charts() const -> QList<charts::ChartData*>
    {
        return completedCharts;
    }
    auto players() const -> QList<CourseResultPlayer*> { return participants; }
    auto qmlPlayers() -> QQmlListProperty<CourseResultPlayer>;
    auto qmlCharts() -> QQmlListProperty<charts::ChartData>;

  private:
    library::Course completedCourse;
    QList<charts::ChartData*> completedCharts;
    QList<CourseResultPlayer*> participants;
};

/** \internal Creates the typed inputs supplied to screens. */
class ScreenContexts : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
  public:
    explicit ScreenContexts(QObject* parent = nullptr)
      : QObject(parent)
    {
    }
    Q_INVOKABLE qml::GameplayContext* createGameplay(
      QObject* runner,
      arena::ArenaSession* arenaSession = nullptr) const;
    Q_INVOKABLE bool canRetry(qml::GameplayContext* gameplay,
                              gameplay::ChartLoader* loader) const;
    Q_INVOKABLE qml::GameplayContext* retryGameplay(
      qml::GameplayContext* gameplay,
      gameplay::ChartLoader* loader,
      bool samePattern) const;
    // Only the legacy implementation consumes native runner types.
    Q_INVOKABLE QObject* legacyRunner(
      qml::GameplayContext* gameplay) const
    {
        return gameplay ? gameplay->runner() : nullptr;
    }
    Q_INVOKABLE qml::ResultContext* createResult(
      const QList<scores::BmsScore*>& scores,
      const QList<profiles::Profile*>& profiles,
      charts::ChartData* chartData,
      qml::GameplayContext* gameplay,
      const QString& arenaRoundId = {}) const;
    Q_INVOKABLE qml::CourseResultContext* createCourseResult(
      const QList<scores::BmsScoreCourse*>& scores,
      const QList<profiles::Profile*>& profiles,
      const QList<charts::ChartData*>& charts,
      const library::Course& course) const;
};
}
#endif
