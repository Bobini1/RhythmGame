#include "ScreenContexts.h"
#include "gameplay/rules/GaugeFactory.h"
#include "gameplay/rules/Lr2Gauge.h"
#include "scores/ScoreReplayer.h"
#include <catch2/generators/catch_generators.hpp>
#include <limits>
#include "arena/FakeArenaIdentityProvider.h"
#include "arena/FakeArenaScheduler.h"
#include "arena/FakeArenaTransport.h"
#include "db/DefineDb.h"
#include "library/SongAssetStore.h"
#include "support/QStringToPath.h"

#include <catch2/catch_test_macros.hpp>
#include <QCoreApplication>
#include <QEvent>
#include <QNetworkAccessManager>
#include <QPromise>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QTemporaryDir>
#include <memory>
#include <vector>

namespace {
using namespace gameplay;
using namespace charts;
using namespace scores;
using namespace qml;

void
ensureContextApplication()
{
    if (QCoreApplication::instance() == nullptr) {
        static int argc = 1;
        static char name[] = "ScreenContexts.test";
        static char* argv[] = { name, nullptr };
        static auto* application = new QCoreApplication(argc, argv);
        (void)application;
    }
}

void
registerContextTestTypes()
{
    static const auto registration = [] {
        qmlRegisterUncreatableType<Player>(
          "ScreenContractsTest", 1, 0, "Player", "runner supplied");
        qmlRegisterUncreatableType<CoursePlayer>(
          "ScreenContractsTest", 1, 0, "CoursePlayer", "runner supplied");
        qmlRegisterUncreatableType<ChartData>(
          "ScreenContractsTest", 1, 0, "ChartData", "runner supplied");
        qmlRegisterUncreatableType<GameplayContext>(
          "ScreenContractsTest", 1, 0, "GameplayContext", "host supplied");
        qmlRegisterUncreatableType<ResultContext>(
          "ScreenContractsTest", 1, 0, "ResultContext", "host supplied");
        qmlRegisterUncreatableType<ResultPlayer>(
          "ScreenContractsTest", 1, 0, "ResultPlayer", "host supplied");
        qmlRegisterUncreatableType<CourseResultContext>(
          "ScreenContractsTest", 1, 0, "CourseResultContext", "host supplied");
        qmlRegisterUncreatableType<CourseResultPlayer>(
          "ScreenContractsTest", 1, 0, "CourseResultPlayer", "host supplied");
        qmlRegisterSingletonType<ScreenContexts>(
          "ScreenContractsTest",
          1,
          0,
          "ScreenContexts",
          [](QQmlEngine*, QJSEngine*) -> QObject* {
              return new ScreenContexts;
          });
        return true;
    }();
    (void)registration;
}

auto
metadata(QString title, ChartData::Keymode keymode) -> ChartData*
{
    return new ChartData(std::move(title),
                         {},
                         {},
                         {},
                         {},
                         {},
                         {},
                         {},
                         100,
                         100,
                         1,
                         1,
                         false,
                         {},
                         1,
                         0,
                         0,
                         0,
                         0,
                         1000,
                         120,
                         120,
                         120,
                         120,
                         120,
                         0,
                         0,
                         0,
                         {},
                         0,
                         {},
                         {},
                         keymode,
                         {},
                         {},
                         1);
}

struct ContextFixture
{
    QTemporaryDir directory;
    std::filesystem::path songPath =
      support::qStringToPath(directory.filePath("songs.sqlite"));
    db::SqliteCppDb songs{ songPath };
    library::SongAssetStore assets;
    QNetworkAccessManager network;
    std::unique_ptr<profiles::Profile> first;
    std::unique_ptr<profiles::Profile> second;
    std::vector<std::unique_ptr<QPromise<BmsGameReferee>>> referees;
    std::vector<
      std::unique_ptr<QPromise<std::unique_ptr<gameplay::BgaContainer>>>>
      bgas;
    ScreenContexts contexts;
    arena::test::FakeArenaTransport transport;
    arena::test::FakeArenaIdentityProvider identity;
    arena::test::FakeArenaScheduler scheduler;
    arena::ArenaSession arenaSession{ &transport,
                                      &identity,
                                      &scheduler,
                                      QUrl("wss://arena.example.test"),
                                      "test" };

    ContextFixture()
    {
        db::defineDb(songs);
        first = profile("first.sqlite");
        second = profile("second.sqlite");
    }
    ~ContextFixture()
    {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    auto gameplay(QObject* runner, arena::ArenaSession* arena = nullptr)
      -> GameplayContext*
    {
        auto* context = contexts.createGameplay(runner, arena);
        context->setParent(&contexts);
        return context;
    }
    auto profile(const QString& name) -> std::unique_ptr<profiles::Profile>
    {
        return std::make_unique<profiles::Profile>(
          songPath,
          support::qStringToPath(directory.filePath(name)),
          QMap<QString, themes::ThemeFamily>{},
          QList<QString>{},
          &network,
          &assets);
    }
    auto player(ChartData::Keymode keys,
                profiles::Profile* profile,
                QList<gameplay::rules::BmsGauge*> gauges = {}) -> Player*
    {
        auto promise = std::make_unique<QPromise<BmsGameReferee>>();
        promise->start();
        auto future = promise->future();
        referees.push_back(std::move(promise));
        auto* score = new BmsLiveScore(1,
                                       0,
                                       0,
                                       0,
                                       0,
                                       1,
                                       2,
                                       std::move(gauges),
                                       {},
                                       profiles::NoteOrderAlgorithm::Normal,
                                       profiles::NoteOrderAlgorithm::Normal,
                                       profiles::DpOptions::Off,
                                       {},
                                       0,
                                       1000,
                                       {},
                                       {},
                                       keys,
                                       0);
        return new Player(new BmsNotes,
                          score,
                          new GameplayState({}, new BarLinesState({})),
                          profile,
                          future,
                          std::chrono::seconds(1),
                          120);
    }
    auto chart(ChartData::Keymode keys,
               bool battle,
               QString title = "Chart",
               std::optional<ChartData::Keymode> sourceKeys = std::nullopt)
      -> std::unique_ptr<ChartRunner>
    {
        auto promise =
          std::make_unique<QPromise<std::unique_ptr<gameplay::BgaContainer>>>();
        promise->start();
        auto future = promise->future();
        bgas.push_back(std::move(promise));
        return std::make_unique<ChartRunner>(
          metadata(std::move(title), sourceKeys.value_or(keys)),
          future,
          keys,
          player(keys, first.get()),
          battle ? player(keys, second.get()) : nullptr);
    }
    auto course(ChartData::Keymode keys, bool battle)
      -> std::unique_ptr<CourseRunner>
    {
        library::Course definition{};
        definition.name = "Two stages";
        definition.md5s = { "first", "second" };
        return std::make_unique<CourseRunner>(
          new CoursePlayer("p1"),
          battle ? new CoursePlayer("p2") : nullptr,
          definition,
          QList<ChartData*>{ metadata("First", keys),
                             metadata("Second", keys) },
          [this, keys, battle] { return chart(keys, battle); });
    }
    auto score(Player* player) -> std::unique_ptr<BmsScore>
    {
        auto* live = player->getScore();
        return std::make_unique<BmsScore>(
          live->getResult(), live->getReplayData(), live->getGaugeHistory());
    }
    template<typename Runner>
    void ready(Runner* runner)
    {
        bgas.back()->addResult(std::unique_ptr<gameplay::BgaContainer>(
          new gameplay::BgaContainer({}, {}, {})));
        bgas.back()->finish();
        auto* primaryPlayer = runner->getPlayer1();
        REQUIRE(primaryPlayer != nullptr);
        primaryPlayer->setStatus(ChartRunner::Ready);
        if (auto* secondaryPlayer = runner->getPlayer2()) {
            secondaryPlayer->setStatus(ChartRunner::Ready);
        }
        QCoreApplication::processEvents();
        REQUIRE(runner->getStatus() == ChartRunner::Ready);
    }
};
}

TEST_CASE("Gameplay contexts cover single charts and courses for every "
          "supported layout",
          "[ScreenContexts]")
{
    ensureContextApplication();
    registerContextTestTypes();
    ContextFixture fixture;
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQml
        import ScreenContractsTest
        QtObject {
            required property GameplayContext gameplay
            readonly property bool courseVisible: !!gameplay.course
            readonly property string title: gameplay.course
                ? gameplay.course.name : gameplay.chartData.title
        }
    )",
                      QUrl());
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    for (const auto keys : { ChartData::Keymode::K5,
                             ChartData::Keymode::K7,
                             ChartData::Keymode::K10,
                             ChartData::Keymode::K14 }) {
        for (const bool battle : { false, true }) {
            if (battle && (keys == ChartData::Keymode::K10 ||
                           keys == ChartData::Keymode::K14)) {
                continue;
            }
            auto single = fixture.chart(keys, battle);
            auto course = fixture.course(keys, battle);
            for (auto* runner : { static_cast<QObject*>(single.get()),
                                  static_cast<QObject*>(course.get()) }) {
                auto* context = fixture.gameplay(runner);
                REQUIRE(context);
                CHECK(context->players().size() == (battle ? 2 : 1));
                CHECK(context->players()[0]->getProfile() ==
                      fixture.first.get());
                CHECK(context->keymode() == keys);
                for (auto* player : context->players()) {
                    const auto columns = player->getColumns();
                    const int keyCount = static_cast<int>(keys);
                    CHECK(columns.size() == keyCount + (keyCount > 7 ? 2 : 1));
                    CHECK(columns.first() == 7);
                    CHECK(columns.last() == (keyCount > 7 ? 15 : keyCount - 1));
                    CHECK(player->isScratchColumn(columns.first()));
                    CHECK_FALSE(player->isScratchColumn(0));
                    if (keys == ChartData::Keymode::K5 ||
                        keys == ChartData::Keymode::K10) {
                        CHECK_FALSE(columns.contains(5));
                        CHECK_FALSE(columns.contains(6));
                        CHECK_FALSE(columns.contains(13));
                        CHECK_FALSE(columns.contains(14));
                    }
                }
                CHECK(context->chartData());
                CHECK(context->stageIndex() == 0);
                CHECK(context->stageCount() ==
                      (runner == course.get() ? 2 : 1));
                CHECK(context->course().isValid() == (runner == course.get()));
                CHECK(context->coursePlayers().size() ==
                      (context->course().isValid() ? context->players().size()
                                                   : 0));
                std::unique_ptr<QObject> view(
                  component.createWithInitialProperties(
                    { { "gameplay", QVariant::fromValue(context) } }));
                REQUIRE(view);
                CHECK(view->property("courseVisible").toBool() ==
                      (runner == course.get()));
                auto* chart = context->chartData();
                REQUIRE(chart != nullptr);
                CHECK(view->property("title").toString() ==
                      (runner == course.get() ? QStringLiteral("Two stages")
                                              : chart->getTitle()));
                CHECK(context->runner() == runner);
            }
        }
    }
}

TEST_CASE("Course contexts publish coherent stages and results retain "
          "completed metadata",
          "[ScreenContexts]")
{
    ensureContextApplication();
    ContextFixture fixture;
    auto runner = fixture.course(ChartData::Keymode::K7, true);
    auto* context = fixture.gameplay(runner.get());
    const auto firstPlayer = context->players()[0];
    auto firstScore = fixture.score(firstPlayer);
    auto secondScore = fixture.score(context->players()[1]);
    auto* completedChart = context->chartData();
    int stageChanges = 0;
    const auto connection =
      QObject::connect(context, &GameplayContext::stageChanged, context, [&] {
          ++stageChanges;
          CHECK(context->stageIndex() == 1);
          CHECK(context->chartData()->getTitle() == "Second");
          CHECK(context->players()[0] == runner->getPlayer1());
          CHECK(context->players()[0] != firstPlayer);
      });
    runner->proceed();
    CHECK(stageChanges == 1);
    // The host opens the result after proceed() has installed the next stage.
    std::unique_ptr<ResultContext> result(fixture.contexts.createResult(
      { firstScore.get(), secondScore.get() },
      { fixture.first.get(), fixture.second.get() },
      completedChart,
      context));
    REQUIRE(result);
    CHECK(result->players()[0]->score() == firstScore.get());
    CHECK(result->players()[1]->profile() == fixture.second.get());
    CHECK(result->chartData()->getTitle() == "First");
    CHECK(result->stageIndex() == 0);
    CHECK(result->stageCount() == 2);
    CHECK(result->course().value<library::Course>().name == "Two stages");
    runner->proceed();
    CHECK(context->stageIndex() == 1);
    CHECK(context->chartData()->getTitle() == "Second");
    CHECK(stageChanges == 1);
    QObject::disconnect(connection);
}

TEST_CASE("Gameplay owns local runners and safely outlives Arena runners",
          "[ScreenContexts]")
{
    ensureContextApplication();
    ContextFixture fixture;
    SECTION("Local ownership follows the screen")
    {
        auto runner = fixture.chart(ChartData::Keymode::K7, false);
        QPointer<ChartRunner> trackedRunner = runner.get();
        QPointer<GameplayContext> context =
          fixture.contexts.createGameplay(runner.release());
        auto decide = std::make_unique<QObject>();
        auto screen = std::make_unique<QObject>();
        context->setParent(decide.get());
        context->setParent(screen.get());
        decide.reset();
        CHECK(context);
        CHECK(trackedRunner);
        screen.reset();
        CHECK(context.isNull());
        CHECK(trackedRunner.isNull());
    }
    SECTION("Arena owns its runner independently")
    {
        auto runner = fixture.chart(
          ChartData::Keymode::K14, false, "Chart", ChartData::Keymode::K7);
        runner->holdStart();
        auto* context = fixture.gameplay(runner.get(), &fixture.arenaSession);
        // Columns follow the effective play mode, not the source chart's mode.
        CHECK(context->chartData()->getKeymode() == ChartData::Keymode::K7);
        CHECK(context->players()[0]->getColumns().size() == 16);
        auto mapping = context->inputMapping();
        std::swap(mapping[0], mapping[1]);
        context->setInputMapping(mapping);
        CHECK(runner->getInputMapping() == mapping);
        fixture.ready(runner.get());
        int pendingChanges = 0;
        QObject::connect(runner.get(),
                         &ChartRunner::startPendingChanged,
                         context,
                         [&] { ++pendingChanges; });
        CHECK_FALSE(runner->startPending());
        CHECK(context->start());
        CHECK(context->start());
        CHECK(runner->startPending());
        CHECK(runner->getStatus() == ChartRunner::Ready);
        CHECK(pendingChanges == 1);
        runner->releaseStart();
        CHECK_FALSE(runner->startPending());
        CHECK(runner->getStatus() == ChartRunner::Running);
        CHECK(pendingChanges == 2);
        runner->releaseStart();
        CHECK_FALSE(context->start());
        CHECK(pendingChanges == 2);
        int changes = 0;
        QObject::connect(
          context, &GameplayContext::stageChanged, [&] { ++changes; });
        runner.reset();
        CHECK(context->players().isEmpty());
        CHECK(context->charts()[0]->getTitle() == "Chart");
        CHECK(context->keymode() == ChartData::Keymode::K14);
        CHECK(context->status() == ChartRunner::Finished);
        CHECK(changes == 1);
        CHECK_FALSE(context->finishStage());
    }
}

TEST_CASE(
  "Normal and course result screen contracts reject the other result type",
  "[ScreenContexts]")
{
    ensureContextApplication();
    registerContextTestTypes();
    QQmlEngine engine;
    ResultContext chartResult({}, {}, nullptr, nullptr);
    CourseResultContext courseResult({}, {}, {}, {});
    for (const auto& type :
         { QByteArray("ResultContext"), QByteArray("CourseResultContext") }) {
        QQmlComponent component(&engine);
        component.setData("import QtQml\nimport ScreenContractsTest\nQtObject "
                          "{ required property " +
                            type + " result }",
                          QUrl());
        INFO(component.errorString().toStdString());
        REQUIRE(component.isReady());
        auto correct = type == "ResultContext"
                         ? QVariant::fromValue(&chartResult)
                         : QVariant::fromValue(&courseResult);
        auto wrong = type == "ResultContext"
                       ? QVariant::fromValue(&courseResult)
                       : QVariant::fromValue(&chartResult);
        std::unique_ptr<QObject> item(
          component.createWithInitialProperties({ { "result", correct } }));
        REQUIRE(item);
        CHECK(item->property("result").value<QObject*>() ==
              correct.value<QObject*>());
        std::unique_ptr<QObject> rejected(
          component.createWithInitialProperties({ { "result", wrong } }));
        // Qt may still create the root with a null property after rejecting
        // an incompatible QObject. It must never expose the other contract.
        CHECK((!rejected ||
               rejected->property("result").value<QObject*>() == nullptr));
    }
}

TEST_CASE("QML can release a failed result without destroying its play",
          "[ScreenContexts]")
{
    ensureContextApplication();
    registerContextTestTypes();
    ContextFixture fixture;
    auto runner = fixture.chart(ChartData::Keymode::K7, false);
    auto score = fixture.score(runner->getPlayer1());
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQml
        import ScreenContractsTest
        QtObject {
            id: screen
            required property QtObject runner
            required property QtObject profile
            required property QtObject score
            property GameplayContext gameplay: ScreenContexts.createGameplay(runner)
            property ResultContext result: ScreenContexts.createResult(
                [score], [profile], gameplay.chartData, gameplay)
            function discardResult() { result.destroy(); }
        }
    )",
                      QUrl());
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    std::unique_ptr<QObject> screen(component.createWithInitialProperties(
      { { "runner", QVariant::fromValue(static_cast<QObject*>(runner.get())) },
        { "profile",
          QVariant::fromValue(static_cast<QObject*>(fixture.first.get())) },
        { "score",
          QVariant::fromValue(static_cast<QObject*>(score.get())) } }));
    REQUIRE(screen);
    QPointer<GameplayContext> gameplay =
      screen->property("gameplay").value<GameplayContext*>();
    QPointer<ResultContext> result =
      screen->property("result").value<ResultContext*>();
    REQUIRE(gameplay);
    gameplay->setParent(screen.get());
    // GameplayContext now owns the runner.
    // NOLINTNEXTLINE(bugprone-unused-return-value)
    runner.release();
    if (auto* context = result.data()) {
        CHECK(context->gameplay() == gameplay);
        CHECK(QQmlEngine::objectOwnership(context) ==
              QQmlEngine::JavaScriptOwnership);
    } else {
        FAIL("The screen did not create its result context");
    }
    REQUIRE(QMetaObject::invokeMethod(screen.get(), "discardResult"));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    CHECK(result.isNull());
    CHECK(gameplay);
    screen.reset();
    CHECK(gameplay.isNull());
}

TEST_CASE(
  "QML bindings follow course participants without changing completed results",
  "[ScreenContexts]")
{
    ensureContextApplication();
    registerContextTestTypes();
    ContextFixture fixture;
    auto runner = fixture.course(ChartData::Keymode::K7, false);
    auto* gameplay = fixture.gameplay(runner.get());
    auto score = fixture.score(runner->getPlayer1());
    std::unique_ptr<ResultContext> result(
      fixture.contexts.createResult({ score.get() },
                                    { fixture.first.get() },
                                    gameplay->chartData(),
                                    gameplay));
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQml
        import ScreenContractsTest
        QtObject {
            required property GameplayContext gameplay
            required property ResultContext result
            readonly property string liveTitle: gameplay.chartData.title
            readonly property int stage: gameplay.stageIndex
            readonly property int playerCount: gameplay.players.length
            readonly property int chartCount: gameplay.charts.length
            readonly property QtObject player: gameplay.players[0]
            readonly property QtObject profile: gameplay.players[0].profile
            readonly property string courseName: gameplay.course.name
            readonly property int combo: gameplay.coursePlayers[0].combo
            readonly property string completedTitle: result.chartData.title
            readonly property string arenaRoundId: result.arenaRoundId
            readonly property var scores: result.players.map(player => player.score)
            readonly property QtObject completedScore: scores[0]
            readonly property QtObject completedProfile: result.players[0].profile
        }
    )",
                      QUrl());
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    std::unique_ptr<QObject> item(component.createWithInitialProperties(
      { { "gameplay", QVariant::fromValue(gameplay) },
        { "result", QVariant::fromValue(result.get()) } }));
    REQUIRE(item);
    CHECK(item->property("liveTitle").toString() == "First");
    CHECK(item->property("stage").toInt() == 0);
    CHECK(item->property("playerCount").toInt() == 1);
    CHECK(item->property("chartCount").toInt() == 2);
    CHECK(item->property("player").value<QObject*>() == runner->getPlayer1());
    CHECK(item->property("profile").value<QObject*>() == fixture.first.get());
    CHECK(item->property("courseName").toString() == "Two stages");
    runner->getCoursePlayer1()->setCombo(7);
    CHECK(item->property("combo").toInt() == 7);
    runner->proceed();
    CHECK(item->property("liveTitle").toString() == "Second");
    CHECK(item->property("stage").toInt() == 1);
    CHECK(item->property("player").value<QObject*>() == runner->getPlayer1());
    CHECK(item->property("completedTitle").toString() == "First");
    CHECK(item->property("arenaRoundId").toString().isEmpty());
    CHECK(item->property("completedScore").value<QObject*>() ==
          result->players()[0]->score());
    CHECK(item->property("completedProfile").value<QObject*>() ==
          fixture.first.get());
}

TEST_CASE("Arena round identity is available in the result context",
          "[ScreenContexts]")
{
    ensureContextApplication();
    ContextFixture fixture;
    auto runner = fixture.chart(ChartData::Keymode::K7, false);
    auto* gameplay = fixture.gameplay(runner.get(), &fixture.arenaSession);
    auto score = fixture.score(runner->getPlayer1());
    std::unique_ptr<ResultContext> result(
      fixture.contexts.createResult({ score.get() },
                                    { fixture.first.get() },
                                    gameplay->chartData(),
                                    gameplay,
                                    QStringLiteral("arena-round")));
    REQUIRE(result);
    CHECK(result->gameplay()->isArena());
    CHECK(result->property("arenaRoundId").toString() == "arena-round");
}

TEST_CASE("Result construction rejects incomplete participants instead of "
          "exposing mismatched arrays",
          "[ScreenContexts]")
{
    ensureContextApplication();
    ContextFixture fixture;
    auto runner = fixture.chart(ChartData::Keymode::K7, false);
    auto score = fixture.score(runner->getPlayer1());
    auto* context = fixture.gameplay(runner.get());
    CHECK_FALSE(fixture.contexts.createResult(
      { score.get() }, {}, context->chartData(), context));
    CHECK_FALSE(fixture.contexts.createResult(
      { nullptr }, { fixture.first.get() }, context->chartData(), context));
    std::unique_ptr<ResultContext> result(
      fixture.contexts.createResult({ score.get() },
                                    { fixture.first.get(), nullptr },
                                    context->chartData(),
                                    context));
    REQUIRE(result);
    CHECK(result->players().size() == 1);
    CHECK(result->stageIndex() == 0);
    CHECK(result->stageCount() == 1);
    CHECK(result->arenaRoundId().isEmpty());
    CHECK_FALSE(result->course().isValid());
}

TEST_CASE("Course summary contexts pair aggregate scores with participants",
          "[ScreenContexts]")
{
    ensureContextApplication();
    ContextFixture fixture;
    for (const bool battle : { false, true }) {
        auto runner = fixture.course(ChartData::Keymode::K7, battle);
        QList<BmsScoreCourse*> scores;
        std::vector<std::unique_ptr<BmsScoreCourse>> ownedScores;
        for (auto* player : { runner->getPlayer1(), runner->getPlayer2() }) {
            if (player == nullptr) {
                continue;
            }
            QList<BmsScore*> stages{ fixture.score(player).release(),
                                     fixture.score(player).release() };
            auto statistics = std::make_unique<BmsResultCourse>(
              "summary",
              runner->getCourse().getIdentifier(),
              stages,
              "FAILED",
              0,
              runner->getCourse().constraints);
            ownedScores.push_back(
              BmsScoreCourse::fromScores(std::move(statistics), stages));
            scores.append(ownedScores.back().get());
        }
        const QList<profiles::Profile*> profiles{ fixture.first.get(),
                                                  battle ? fixture.second.get()
                                                         : nullptr };
        std::unique_ptr<CourseResultContext> result(
          fixture.contexts.createCourseResult(
            scores, profiles, runner->getChartDatas(), runner->getCourse()));
        REQUIRE(result);
        CHECK(result->course().name == "Two stages");
        CHECK(result->charts().size() == 2);
        const auto players = result->players();
        REQUIRE(players.size() == scores.size());
        REQUIRE_FALSE(players.isEmpty());
        for (qsizetype i = 0; i < scores.size(); ++i) {
            auto* player = players[i];
            REQUIRE(player != nullptr);
            CHECK(player->profile() == profiles[i]);
            auto* copy = player->score();
            REQUIRE(copy != nullptr);
            CHECK(copy != scores[i]);
            CHECK(copy->getResult()->getGuid() ==
                  scores[i]->getResult()->getGuid());
            CHECK(copy->getScores().size() == 2);
        }
        CHECK_FALSE(fixture.contexts.createCourseResult(
          scores, {}, result->charts(), result->course()));
        CHECK_FALSE(fixture.contexts.createCourseResult(
          scores, profiles, {}, result->course()));
        ownedScores.clear();
        auto* retained = result->players().value(0);
        REQUIRE(retained != nullptr);
        auto* summary = retained->score();
        REQUIRE(summary != nullptr);
        CHECK(summary->getResult()->getGuid() == "summary");
        CHECK(summary->getScores().size() == 2);
    }
}

TEST_CASE(
  "Course flow presents each typed stage result before the course summary",
  "[ScreenContexts][GameplaySession]")
{
    ensureContextApplication();
    registerContextTestTypes();
    for (const bool battle : { false, true }) {
        ContextFixture fixture;
        auto runner = fixture.course(ChartData::Keymode::K7, battle);
        auto* gameplay = fixture.gameplay(runner.get());
        QQmlEngine engine;
        QQmlComponent component(
          &engine,
          QUrl::fromLocalFile(QString::fromUtf8(RHYTHMGAME_SOURCE_DIR) +
                              "/test/qml/CourseFlowHarness.qml"));
        INFO(component.errorString().toStdString());
        REQUIRE(component.isReady());
        std::unique_ptr<QObject> object(component.createWithInitialProperties(
          { { "gameplay", QVariant::fromValue(gameplay) } }));
        INFO(component.errorString().toStdString());
        REQUIRE(object);
        engine.globalObject().setProperty("h", engine.newQObject(object.get()));
        auto run = [&](const QString& script) {
            const auto result = engine.evaluate(script);
            INFO(result.toString().toStdString());
            REQUIRE_FALSE(result.isError());
            for (int i = 0; i < 8; ++i) {
                QCoreApplication::processEvents();
                QCoreApplication::sendPostedEvents(nullptr,
                                                   QEvent::DeferredDelete);
            }
        };
        auto check = [&](const QString& expression) {
            const auto result = engine.evaluate(expression);
            INFO(expression.toStdString());
            INFO(result.toString().toStdString());
            REQUIRE_FALSE(result.isError());
            CHECK(result.toBool());
        };
        fixture.ready(runner.get());
        run("h.session.complete()");
        check("h.visits.join(',') === 'result 0' && h.failures === 0");
        check("h.results[0].gameplay === h.gameplay && h.gameplay.stageIndex "
              "=== 0");
        check("h.results[0].chartData.title === 'First' && "
              "h.results[0].stageCount === 2");
        run("h.active = true");
        check("h.visits.length === 1 && h.departures === 0 && "
              "h.gameplay.stageIndex === 1");
        fixture.ready(runner.get());
        run("h.session.complete()");
        check("h.visits.join(',') === 'result 0,result 1' && h.failures === 0");
        check("h.results[0].chartData.title === 'First' && "
              "h.results[1].chartData.title === 'Second'");
        check(
          QString("h.results[1].players.length === %1").arg(battle ? 2 : 1));
        run("h.active = true");
        check("h.visits.join(',') === 'result 0,result 1,courseResult' && "
              "h.failures === 0");
        check("h.courseResult.charts.length === 2 && h.departures === 0");
        check(
          QString("h.courseResult.players.length === %1").arg(battle ? 2 : 1));
        run("h.active = true");
        check("h.departures === 1 && h.visits.length === 3");
    }
}

TEST_CASE(
  "Course completion is idempotent and preserves each stage until advance",
  "[ScreenContexts][Course]")
{
    ensureContextApplication();
    ContextFixture fixture;
    auto runner = fixture.course(ChartData::Keymode::K7, false);
    auto* context = fixture.gameplay(runner.get());
    const auto [judgement, points, clear] =
      GENERATE(std::tuple{ Judgement::Perfect, 2.0, "MAX" },
               std::tuple{ Judgement::Great, 1.0, "PERFECT" },
               std::tuple{ Judgement::Good, 0.0, "FC" });
    int nestedCalls = 0;
    const auto connection =
      QObject::connect(context, &GameplayContext::statusChanged, [&] {
          if (context->status() == ChartRunner::Finished) {
              ++nestedCalls;
              CHECK_FALSE(context->finishStage());
              CHECK_FALSE(context->nextStage());
          }
      });
    CHECK_FALSE(context->nextStage());
    CHECK_FALSE(context->finishCourse());
    CHECK_FALSE(context->finishStage());
    CHECK(context->status() == ChartRunner::Loading);
    for (int stage = 0; stage < 2; ++stage) {
        fixture.ready(runner.get());
        runner->getPlayer1()->getScore()->addHit(
          HitEvent(0,
                   0,
                   1,
                   BmsPoints(points, judgement, 0),
                   HitEvent::Action::Press,
                   true));
        auto* result = context->finishStage();
        REQUIRE(result);
        CHECK(context->finishStage() == result);
        CHECK(context->stageIndex() == stage);
        CHECK(result->stageIndex() == stage);
        if (stage == 0) {
            CHECK_FALSE(context->finishCourse());
            CHECK(context->nextStage());
            CHECK(result->chartData()->getTitle() == "First");
        }
    }
    CHECK(nestedCalls == 2);
    CHECK_FALSE(context->nextStage());
    auto* summary = context->finishCourse();
    REQUIRE(summary);
    CHECK(context->finishCourse() == summary);
    CHECK(summary->players()[0]->score()->getScores().size() == 2);
    CHECK(summary->players()[0]->score()->getResult()->getClearType() == clear);
    CHECK(summary->charts()[0] != context->charts()[0]);
    QList<ChartData*> missing{ nullptr, context->charts()[1] };
    std::unique_ptr<CourseResultContext> saved(
      fixture.contexts.createCourseResult({ summary->players()[0]->score() },
                                          { fixture.first.get() },
                                          missing,
                                          summary->course()));
    REQUIRE(saved);
    QObject::disconnect(connection);
    runner.reset();
    CHECK(saved->charts()[0] == nullptr);
    CHECK(saved->charts()[1]->getTitle() == "Second");
    CHECK(saved->course().getChartIds()[0] == "first");
}

TEST_CASE(
  "Mine hits affect mine count and gauge without changing target points",
  "[BmsScore][ScoreReplayer]")
{
    ensureContextApplication();
    ContextFixture fixture;
    auto* gauge = new rules::Lr2Gauge(
      "TEST", 100, 100, 0, false, false, [](double, Judgement) { return 0.0; });
    auto player = std::unique_ptr<Player>(
      fixture.player(ChartData::Keymode::K7, fixture.first.get(), { gauge }));
    const QList<HitEvent> events{ HitEvent(0,
                                           0,
                                           1,
                                           BmsPoints(2, Judgement::Perfect, 0),
                                           HitEvent::Action::Press,
                                           true),
                                  HitEvent(
                                    0,
                                    1,
                                    2,
                                    BmsPoints(-0.25, Judgement::MineHit, 0),
                                    HitEvent::Action::Press,
                                    true),
                                  HitEvent(0,
                                           2,
                                           3,
                                           BmsPoints(-1, Judgement::Poor, 0),
                                           HitEvent::Action::None,
                                           true) };
    scores::ScoreReplayer target;
    target.setHitEvents(events);
    for (const auto& event : events) {
        player->getScore()->addHit(event);
        target.notifyHit(event);
    }
    CHECK(player->getScore()->getMineHits() == 1);
    CHECK(gauge->getGauge() == 75);
    CHECK(player->getScore()->getPoints() == 1);
    CHECK(target.getPoints() == 1);
}

TEST_CASE("Course gauge ranges use the configured lower bound",
          "[Course][Gauge]")
{
    ensureContextApplication();
    ContextFixture fixture;
    auto* vars = fixture.first->getVars()->getGeneralVars();
    vars->setGaugeMode(profiles::GaugeMode::SelectToUnder);
    vars->setGaugeType("EXHARD");
    vars->setBottomShiftableGauge("NORMAL");
    const auto gauges =
      gameplay::rules::GaugeFactory{}.getCourseGauges(fixture.first.get(), {});
    QStringList names;
    for (auto* gauge : gauges) {
        names.append(gauge->getName());
        delete gauge;
    }
    CHECK(names == QStringList{ "EXHARDDAN", "EXDAN", "DAN" });
}

TEST_CASE("Note travel time rejects zero and non-finite values", "[Vars]")
{
    profiles::GeneralVars vars({});
    vars.setNoteScreenTimeMillis(450);
    for (const auto value : { 0.0,
                              -1.0,
                              std::numeric_limits<double>::infinity(),
                              std::numeric_limits<double>::quiet_NaN() }) {
        vars.setNoteScreenTimeMillis(value);
        CHECK(vars.getNoteScreenTimeMillis() == 450);
    }
    vars.setNoteScreenTimeMillis(1);
    CHECK(vars.getNoteScreenTimeMillis() == 1);
}

TEST_CASE("Deleting a course participant cannot advance into an invalid stage",
          "[ScreenContexts][Course]")
{
    ensureContextApplication();
    ContextFixture fixture;
    auto runner = fixture.course(ChartData::Keymode::K7, true);
    auto* context = fixture.gameplay(runner.get());
    fixture.ready(runner.get());
    REQUIRE(context->finishStage());
    const auto lastStage = GENERATE(false, true);
    if (lastStage) {
        REQUIRE(context->nextStage());
        fixture.ready(runner.get());
        REQUIRE(context->finishStage());
    }
    const auto deleteSecond = GENERATE(false, true);
    (deleteSecond ? fixture.second : fixture.first).reset();
    CHECK_FALSE(context->nextStage());
    CHECK(context->stageIndex() == (lastStage ? 1 : 0));
    if (lastStage) {
        REQUIRE(context->finishCourse());
    } else {
        CHECK_FALSE(context->finishCourse());
        CHECK(runner->finish().isEmpty());
    }
}
