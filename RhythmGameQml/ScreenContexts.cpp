#include "ScreenContexts.h"

#include <algorithm>
#include <utility>
#include <QScopedValueRollback>

namespace qml {
namespace {
template<typename T>
auto
readOnlyList(QObject* owner, QList<T*>* values) -> QQmlListProperty<T>
{
    return { owner,
             values,
             [](QQmlListProperty<T>* list) {
                 return static_cast<QList<T*>*>(list->data)->size();
             },
             [](QQmlListProperty<T>* list, qsizetype index) {
                 return static_cast<QList<T*>*>(list->data)->value(index);
             } };
}
}

GameplayContext::GameplayContext(QObject* runner,
                                 arena::ArenaSession* arenaSession)
  : QObject(nullptr)
  , chartRunner(qobject_cast<gameplay::ChartRunner*>(runner))
  , courseRunner(qobject_cast<gameplay::CourseRunner*>(runner))
  , arenaManaged(arenaSession != nullptr)
  , session(arenaSession)
{
    if (!arenaManaged) {
        runner->setParent(this);
    }
    if (session) {
        connect(session,
                &arena::ArenaSession::competitionChanged,
                this,
                &GameplayContext::arenaActiveChanged);
        connect(session,
                &QObject::destroyed,
                this,
                &GameplayContext::arenaActiveChanged);
    }
    if (chartRunner) {
        chartMetadata = { chartRunner->getChartData()->clone(this).release() };
        connect(chartRunner,
                &gameplay::ChartRunner::bgaLoaded,
                this,
                &GameplayContext::bgaChanged);
        connect(chartRunner,
                &gameplay::ChartRunner::statusChanged,
                this,
                &GameplayContext::statusChanged);
        connect(chartRunner,
                &gameplay::ChartRunner::inputMappingChanged,
                this,
                &GameplayContext::inputMappingChanged);
    } else if (auto* activeCourse = courseRunner.data()) {
        for (const auto* chart : activeCourse->getChartDatas()) {
            chartMetadata.append(chart->clone(this).release());
        }
        courseDefinition = QVariant::fromValue(activeCourse->getCourse());
        courseParticipants = { activeCourse->getCoursePlayer1() };
        if (auto* second = activeCourse->getCoursePlayer2()) {
            courseParticipants.append(second);
        }
        // currentChartIndexChanged precedes the runner/player replacement.
        // Publish a coherent stage only after CourseRunner has installed it.
        connect(courseRunner,
                &gameplay::CourseRunner::player1Changed,
                this,
                &GameplayContext::refreshStage);
        connect(
          courseRunner, &gameplay::CourseRunner::bgaChanged, this, [this] {
              refreshStage();
              emit bgaChanged();
          });
        connect(courseRunner,
                &gameplay::CourseRunner::statusChanged,
                this,
                &GameplayContext::statusChanged);
        connect(courseRunner,
                &gameplay::CourseRunner::inputMappingChanged,
                this,
                &GameplayContext::inputMappingChanged);
    }
    connect(runner, &QObject::destroyed, this, [this] {
        currentPlayers.clear();
        courseParticipants.clear();
        emit stageChanged();
        emit statusChanged();
        emit bgaChanged();
        emit inputMappingChanged();
        emit arenaActiveChanged();
    });
    refreshStage();
}

void
GameplayContext::refreshStage()
{
    auto* activeChart = chartRunner.data();
    auto* activeCourse = courseRunner.data();
    effectiveKeymode = activeChart != nullptr    ? activeChart->getKeymode()
                       : activeCourse != nullptr ? activeCourse->getKeymode()
                                                 : effectiveKeymode;
    auto nextPlayers = QList<gameplay::Player*>{};
    auto* first = activeChart != nullptr    ? activeChart->getPlayer1()
                  : activeCourse != nullptr ? activeCourse->getPlayer1()
                                            : nullptr;
    auto* second = activeChart != nullptr    ? activeChart->getPlayer2()
                   : activeCourse != nullptr ? activeCourse->getPlayer2()
                                             : nullptr;
    if (first != nullptr) {
        nextPlayers.append(first);
    }
    if (second != nullptr) {
        nextPlayers.append(second);
    }
    const auto index =
      activeCourse != nullptr ? activeCourse->getCurrentChartIndex() : 0;
    const auto allCharts = charts();
    auto* data =
      index >= 0 && index < allCharts.size() ? allCharts[index] : nullptr;
    if (currentPlayers == nextPlayers && currentStageIndex == index &&
        currentChartData == data) {
        return;
    }
    currentPlayers = std::move(nextPlayers);
    currentStageIndex = index;
    currentChartData = data;
    emit stageChanged();
}
auto
GameplayContext::chartData() const -> charts::ChartData*
{
    return currentChartData;
}
auto
GameplayContext::players() const -> QList<gameplay::Player*>
{
    return currentPlayers;
}
auto
GameplayContext::bga() const -> gameplay::BgaContainer*
{
    auto* activeChart = chartRunner.data();
    auto* activeCourse = courseRunner.data();
    return activeChart != nullptr    ? activeChart->getBga()
           : activeCourse != nullptr ? activeCourse->getBga()
                                     : nullptr;
}
auto
GameplayContext::status() const -> gameplay::ChartRunner::Status
{
    auto* activeChart = chartRunner.data();
    auto* activeCourse = courseRunner.data();
    return activeChart != nullptr    ? activeChart->getStatus()
           : activeCourse != nullptr ? activeCourse->getStatus()
                                     : gameplay::ChartRunner::Finished;
}
auto
GameplayContext::keymode() const -> charts::ChartData::Keymode
{
    return effectiveKeymode;
}
auto
GameplayContext::isArena() const -> bool
{
    return arenaManaged;
}
auto
GameplayContext::arenaActive() const -> bool
{
    const auto* arenaSession = session.data();
    return arenaSession != nullptr && arenaSession->arenaGameplayActive() &&
           chartRunner && chartRunner == arenaSession->arenaRunner();
}
auto
GameplayContext::course() const -> QVariant
{
    return courseDefinition;
}
auto
GameplayContext::coursePlayers() const -> QList<gameplay::CoursePlayer*>
{
    return courseParticipants;
}
auto
GameplayContext::stageIndex() const -> int
{
    return currentStageIndex;
}
auto
GameplayContext::stageCount() const -> int
{
    return static_cast<int>(charts().size());
}
auto
GameplayContext::charts() const -> QList<charts::ChartData*>
{
    return chartMetadata;
}
auto
GameplayContext::qmlPlayers() -> QQmlListProperty<gameplay::Player>
{
    return readOnlyList(this, &currentPlayers);
}
auto
GameplayContext::qmlCoursePlayers() -> QQmlListProperty<gameplay::CoursePlayer>
{
    return readOnlyList(this, &courseParticipants);
}
auto
GameplayContext::qmlCharts() -> QQmlListProperty<charts::ChartData>
{
    return readOnlyList(this, &chartMetadata);
}
auto
GameplayContext::inputMapping() const -> QList<int>
{
    auto* activeChart = chartRunner.data();
    auto* activeCourse = courseRunner.data();
    return activeChart != nullptr    ? activeChart->getInputMapping()
           : activeCourse != nullptr ? activeCourse->getInputMapping()
                                     : QList<int>{};
}
void
GameplayContext::setInputMapping(const QList<int>& mapping)
{
    if (chartRunner) {
        chartRunner->setInputMapping(mapping);
    } else if (courseRunner) {
        courseRunner->setInputMapping(mapping);
    }
}

auto
GameplayContext::runner() const -> QObject*
{
    return chartRunner ? static_cast<QObject*>(chartRunner)
                       : static_cast<QObject*>(courseRunner);
}

bool
GameplayContext::start()
{
    if (lifecycleBusy || stageResult ||
        status() != gameplay::ChartRunner::Ready) {
        return false;
    }
    QScopedValueRollback busy(lifecycleBusy, true);
    if (auto* activeCourse = courseRunner.data()) {
        activeCourse->start();
    } else if (auto* activeChart = chartRunner.data()) {
        activeChart->start();
    }
    return true;
}

auto
GameplayContext::finishStage() -> ResultContext*
{
    if (lifecycleBusy) {
        return nullptr;
    }
    if (stageResult) {
        return stageResult;
    }
    if ((runner() == nullptr) || (chartData() == nullptr) ||
        status() == gameplay::ChartRunner::Loading) {
        return nullptr;
    }
    QScopedValueRollback busy(lifecycleBusy, true);
    QList<profiles::Profile*> profiles;
    for (auto* player : players()) {
        profiles.append(player->getProfile());
    }
    const auto scores =
      courseRunner ? courseRunner->finishStage() : chartRunner->finish();
    // Single-chart completion returns newly allocated scores. Courses retain
    // their stage scores themselves for the later aggregate result.
    if (!courseRunner) {
        for (auto* score : scores) {
            if (score != nullptr) {
                score->setParent(this);
            }
        }
    }
    if (scores.isEmpty() || scores.contains(nullptr)) {
        return nullptr;
    }
    QString roundId;
    if (session && session->submitLocalResult(scores.first())) {
        roundId = session->presentedResult()->roundId();
    }
    stageResult =
      new ResultContext(scores, profiles, chartData(), this, roundId);
    stageResult->setParent(this);
    return stageResult;
}

bool
GameplayContext::nextStage()
{
    if (lifecycleBusy || !courseRunner || !stageResult) {
        return false;
    }
    QScopedValueRollback busy(lifecycleBusy, true);
    if (!courseRunner->nextStage()) {
        return false;
    }
    stageResult = nullptr;
    return true;
}

auto
GameplayContext::finishCourse() -> CourseResultContext*
{
    if (lifecycleBusy) {
        return nullptr;
    }
    if (courseResult) {
        return courseResult;
    }
    if (!courseRunner || !stageResult || stageIndex() + 1 != stageCount()) {
        return nullptr;
    }
    QScopedValueRollback busy(lifecycleBusy, true);
    QList<profiles::Profile*> profiles;
    for (auto* player : players()) {
        profiles.append(player->getProfile());
    }
    const auto scores = courseRunner->finish();
    if (scores.isEmpty() || scores.contains(nullptr)) {
        return nullptr;
    }
    courseResult = new CourseResultContext(
      scores, profiles, charts(), courseRunner->getCourse());
    courseResult->setParent(this);
    return courseResult;
}

ResultPlayer::ResultPlayer(profiles::Profile* profile,
                           scores::BmsScore* score,
                           QObject* parent)
  : QObject(parent)
  , playerProfile(profile)
  , playerScore(score)
{
}
CourseResultPlayer::CourseResultPlayer(profiles::Profile* profile,
                                       scores::BmsScoreCourse* score,
                                       QObject* parent)
  : QObject(parent)
  , playerProfile(profile)
  , playerScore(score)
{
}
ResultContext::ResultContext(const QList<scores::BmsScore*>& scores,
                             const QList<profiles::Profile*>& profiles,
                             charts::ChartData* chartData,
                             GameplayContext* gameplay,
                             QString arenaRoundId)
  : completedChart((chartData != nullptr) ? chartData->clone(this).release()
                                          : nullptr)
  , originatingPlay(gameplay)
  , session((gameplay != nullptr) ? gameplay->arenaSession() : nullptr)
  , completedArenaRoundId(std::move(arenaRoundId))
{
    if (session) {
        connect(session,
                &arena::ArenaSession::competitionChanged,
                this,
                &ResultContext::arenaActiveChanged);
        connect(session->presentedResult(),
                &arena::ArenaResultModel::changed,
                this,
                &ResultContext::arenaActiveChanged);
        connect(session,
                &QObject::destroyed,
                this,
                &ResultContext::arenaActiveChanged);
    }
    if ((gameplay != nullptr) && gameplay->course().isValid()) {
        completedCourse = gameplay->course();
        completedStageIndex =
          static_cast<int>(gameplay->charts().indexOf(chartData));
        completedStageCount = gameplay->stageCount();
    }
    for (qsizetype i = 0; i < scores.size(); ++i) {
        participants.append(new ResultPlayer(
          profiles.value(i),
          (gameplay != nullptr) ? scores[i] : scores[i]->clone(this).release(),
          this));
    }
}
auto
ResultContext::arenaActive() const -> bool
{
    auto* arenaSession = session.data();
    return arenaSession != nullptr && !completedArenaRoundId.isEmpty() &&
           arenaSession->resultPresentationActive() &&
           arenaSession->presentedResult()->roundId() == completedArenaRoundId;
}
auto
ResultContext::qmlPlayers() -> QQmlListProperty<ResultPlayer>
{
    return readOnlyList(this, &participants);
}
CourseResultContext::CourseResultContext(
  const QList<scores::BmsScoreCourse*>& scores,
  const QList<profiles::Profile*>& profiles,
  const QList<charts::ChartData*>& charts,
  library::Course course)
  : completedCourse(std::move(course))
{
    for (const auto* chart : charts) {
        completedCharts.append((chart != nullptr) ? chart->clone(this).release()
                                                  : nullptr);
    }
    for (qsizetype i = 0; i < scores.size(); ++i) {
        participants.append(new CourseResultPlayer(
          profiles.value(i), scores[i]->clone(this).release(), this));
    }
}

auto
CourseResultContext::qmlPlayers() -> QQmlListProperty<CourseResultPlayer>
{
    return readOnlyList(this, &participants);
}
auto
CourseResultContext::qmlCharts() -> QQmlListProperty<charts::ChartData>
{
    return readOnlyList(this, &completedCharts);
}

auto
ScreenContexts::createGameplay(QObject* runner,
                               arena::ArenaSession* arenaSession) const
  -> GameplayContext*
{
    if ((qobject_cast<gameplay::ChartRunner*>(runner) == nullptr) &&
        (qobject_cast<gameplay::CourseRunner*>(runner) == nullptr)) {
        return nullptr;
    }
    return new GameplayContext(runner, arenaSession);
}

bool
ScreenContexts::canRetry(GameplayContext* gameplay,
                         gameplay::ChartLoader* loader) const
{
    return (gameplay != nullptr) && (loader != nullptr) &&
           !gameplay->isArena() && !gameplay->course().isValid() &&
           loader->canRetry(
             qobject_cast<gameplay::ChartRunner*>(gameplay->runner()));
}

auto
ScreenContexts::retryGameplay(GameplayContext* gameplay,
                              gameplay::ChartLoader* loader,
                              bool samePattern) const -> GameplayContext*
{
    if (!canRetry(gameplay, loader)) {
        return nullptr;
    }
    return createGameplay(loader->retryChart(
      qobject_cast<gameplay::ChartRunner*>(gameplay->runner()), samePattern));
}
namespace {
template<typename Score>
bool
validParticipants(const QList<Score*>& scores,
                  const QList<profiles::Profile*>& profiles)
{
    if (scores.isEmpty() || scores.size() > 2 ||
        profiles.size() < scores.size()) {
        return false;
    }
    for (qsizetype i = 0; i < scores.size(); ++i) {
        if (!scores[i] || !profiles[i]) {
            return false;
        }
    }
    return true;
}
}
auto
ScreenContexts::createResult(const QList<scores::BmsScore*>& scores,
                             const QList<profiles::Profile*>& profiles,
                             charts::ChartData* chartData,
                             GameplayContext* gameplay,
                             const QString& arenaRoundId) const
  -> ResultContext*
{
    if ((chartData == nullptr) || !validParticipants(scores, profiles)) {
        return nullptr;
    }
    return new ResultContext(
      scores, profiles, chartData, gameplay, arenaRoundId);
}
auto
ScreenContexts::createCourseResult(const QList<scores::BmsScoreCourse*>& scores,
                                   const QList<profiles::Profile*>& profiles,
                                   const QList<charts::ChartData*>& charts,
                                   const library::Course& course) const
  -> CourseResultContext*
{
    if (charts.isEmpty() || !validParticipants(scores, profiles)) {
        return nullptr;
    }
    return new CourseResultContext(scores, profiles, charts, course);
}
}
