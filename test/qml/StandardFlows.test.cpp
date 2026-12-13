#include "Rg.h"
#include "ScreenContexts.h"
#include "qml_components/InputAttached.h"
#include "resource_managers/ChartFactory.h"
#include "resource_managers/DefineDb.h"
#include "gameplay_logic/rules/Lr2TimingWindows.h"
#include "sounds/AudioPlayer.h"
#include "support/QStringToPath.h"
#include "../arena/FakeArenaIdentityProvider.h"
#include "../arena/FakeArenaScheduler.h"
#include "../arena/FakeArenaTransport.h"

#include <catch2/catch_session.hpp>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>
#include <string_view>
#include <cmath>

Q_IMPORT_QML_PLUGIN(RhythmGameQmlPlugin)

int
main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "minimal:enable_fonts");
    qputenv("RHYTHMGAME_AUDIO_BACKEND", "Null");
    QGuiApplication application(argc, argv);
    return Catch::Session().run(argc, argv);
}

namespace {
void
checkGameplayFlow(bool arenaManaged, const char* playMode = "solo")
{
    CAPTURE(arenaManaged, playMode);
    const auto doublePlay = std::string_view(playMode) == "double";
    const auto battle = std::string_view(playMode) == "battle";
    QTemporaryDir directory;
    const auto root = support::qStringToPath(directory.path());
    db::SqliteCppDb database(root / "songs.sqlite");
    resource_managers::defineDb(database);
    input::InputTranslator input(&database);
    QNetworkAccessManager network;
    sounds::AudioEngine audio;
    resource_managers::SongAssetStore assets;
    qml_components::ProfileList profiles(root / "songs.sqlite",
                                         &database,
                                         {},
                                         root / "profiles",
                                         {},
                                         &network,
                                         &assets);
    auto* profile = profiles.getMainProfile();
    REQUIRE(profile);
    arena::test::FakeArenaTransport transport;
    arena::test::FakeArenaIdentityProvider identity;
    arena::test::FakeArenaScheduler scheduler;
    arena::ArenaSession arena(&transport,
                              &identity,
                              &scheduler,
                              QUrl("wss://arena.example.test"),
                              "test");
    resource_managers::ChartFactory factory(&audio, &input, &assets);
    auto components = resource_managers::ChartDataFactory{}.loadChartData(
      doublePlay ? "#TITLE Startup\n#BPM 120\n#01011:01\n#01021:01\n"
                 : "#TITLE Startup\n#BPM 120\n#01011:01\n",
      root / "chart.bms",
      [](auto) { return 1; });
    resource_managers::ChartFactory::PlayerSpecificData player{
        .profile = profile,
        .gauges = {},
        .hitRules =
          gameplay_logic::rules::HitRules{
            gameplay_logic::rules::lr2_timing_windows::judgeNormal(),
            [](std::chrono::nanoseconds, gameplay_logic::Judgement) {
                return 2.0;
            } },
        .replayedScore = nullptr,
        .noteOrderAlgorithm = resource_managers::NoteOrderAlgorithm::Normal,
        .noteOrderAlgorithmP2 = resource_managers::NoteOrderAlgorithm::Normal,
        .randomSeed = 0
    };
    std::optional<resource_managers::ChartFactory::PlayerSpecificData> player2;
    if (battle) {
        REQUIRE(profiles.createProfile());
        player2 = player;
        player2->profile = profiles.at(1);
    }
    auto runner =
      factory.createChart(std::move(components), player, player2, 2.0);
    auto* chartRunner = runner.get();
    if (arenaManaged) {
        chartRunner->holdStart();
    }
    rhythm_game_qml::ScreenContexts contexts;
    std::unique_ptr<rhythm_game_qml::GameplayContext> gameplay(
      contexts.createGameplay(arenaManaged ? runner.get() : runner.release(),
                              arenaManaged ? &arena : nullptr));
    REQUIRE(gameplay);
    REQUIRE(gameplay->status() == gameplay_logic::ChartRunner::Loading);
    Rg rg{ nullptr, &input,  nullptr, nullptr,   nullptr, nullptr,
           nullptr, nullptr, nullptr, &profiles, &arena,  nullptr,
           nullptr, nullptr, &audio,  nullptr,   &assets };
    auto* previousRg = Rg::instance;
    auto* previousInput = qml_components::InputAttached::inputSignalProvider;
    auto* previousAudio = sounds::AudioPlayer::engine;
    auto* previousAssets = sounds::AudioPlayer::assetStore;
    Rg::instance = &rg;
    qml_components::InputAttached::inputSignalProvider = &input;
    sounds::AudioPlayer::engine = &audio;
    sounds::AudioPlayer::assetStore = &assets;
    const auto restore = qScopeGuard([&] {
        Rg::instance = previousRg;
        qml_components::InputAttached::inputSignalProvider = previousInput;
        sounds::AudioPlayer::engine = previousAudio;
        sounds::AudioPlayer::assetStore = previousAssets;
    });
    QQmlEngine engine;
    QStringList warnings;
    QObject::connect(
      &engine, &QQmlEngine::warnings, [&](const QList<QQmlError>& errors) {
          for (const auto& error : errors)
              warnings.append(error.toString());
      });
    {
        // Exercise the real profile, chart metadata and native filtered models.
        auto speedChart = resource_managers::ChartDataFactory{}.loadChartData(
          "#TITLE Speed\n#BPM 180\n#BPM01 60\n#BPM02 300\n"
          "#00108:01\n#00208:02\n#01011:01\n",
          root / "speed.bms",
          [](auto) { return 1; });
        using namespace std::chrono_literals;
        speedChart.notesData.speedChanges = { { 0ns, 1 },
                                              { 2s, 0 },
                                              { 4s, -1 } };
        auto* chart = speedChart.chartData.get();
        auto* currentPlayer = gameplay->players().front();
        auto* column = currentPlayer->getState()->getColumnFilters().front();
        auto* bars = currentPlayer->getState()->getBarLineFilter();
        auto* vars = profile->getVars()->getGeneralVars();
        vars->setNoteScreenTimeMillis(1000);
        QQmlComponent viewportComponent(&engine);
        viewportComponent.loadFromModule("RhythmGameQml",
                                         "StandardGameplayViewport");
        INFO(viewportComponent.errorString().toStdString());
        REQUIRE(viewportComponent.isReady());
        std::unique_ptr<QObject> viewport(
          viewportComponent.createWithInitialProperties(
            { { "player", QVariant::fromValue(currentPlayer) },
              { "chartData", QVariant::fromValue(chart) },
              { "noteHeight", 600 } }));
        REQUIRE(viewport);
        using resource_managers::HiSpeedFix;
        for (const auto& [mode, bpm] :
             { std::pair{ HiSpeedFix::Off, 120.0 },
               std::pair{ HiSpeedFix::Main, chart->getMainBpm() },
               std::pair{ HiSpeedFix::Start, chart->getInitialBpm() },
               std::pair{ HiSpeedFix::Min, chart->getMinBpm() },
               std::pair{ HiSpeedFix::Max, chart->getMaxBpm() },
               std::pair{ HiSpeedFix::Avg, chart->getAvgBpm() } }) {
            CAPTURE(mode, bpm);
            vars->setHiSpeedFix(mode);
            CHECK(viewport->property("pixelsPerBeat").toDouble() ==
                  Catch::Approx(36000 / bpm));
            CHECK(column->getTopPosition() - column->getBottomPosition() ==
                  Catch::Approx(bpm / 60));
            CHECK(bars->getTopPosition() - bars->getBottomPosition() ==
                  Catch::Approx(bpm / 60));
        }
        vars->setHiSpeedFix(HiSpeedFix::Off);
        vars->setNoteScreenTimeMillis(500);
        CHECK(viewport->property("pixelsPerBeat").toDouble() == 600);
        CHECK(column->getTopPosition() - column->getBottomPosition() == 1);
        viewport->setProperty("noteHeight", 300);
        CHECK(viewport->property("pixelsPerBeat").toDouble() == 300);
        CHECK(column->getTopPosition() - column->getBottomPosition() == 1);
        viewport->setProperty("visibleHeight", 150);
        viewport->setProperty("barLineHeight", 75);
        CHECK(viewport->property("pixelsPerBeat").toDouble() == 150);
        CHECK(column->getTopPosition() - column->getBottomPosition() == 2);
        CHECK(bars->getTopPosition() - bars->getBottomPosition() == 0.5);
        currentPlayer->getState()->setPosition(20);
        CHECK(column->getBottomPosition() == 20);
        CHECK(column->getTopPosition() == 22);
        currentPlayer->getState()->setPosition(0);
        viewport->setProperty("visibleHeight", 0);
        CHECK(viewport->property("pixelsPerBeat").toDouble() == 0);
        CHECK(column->getTopPosition() == column->getBottomPosition());
        viewport->setProperty("visibleHeight", 150);

        // A new course stage can have the same BPM and still needs its models
        // set.
        auto nextStage =
          factory.createChart(std::move(speedChart), player, std::nullopt, 2.0);
        auto* nextPlayer = nextStage->getPlayer1();
        viewport->setProperty("player", QVariant::fromValue(nextPlayer));
        auto* nextColumn = nextPlayer->getState()->getColumnFilters().front();
        CHECK(nextColumn->getTopPosition() - nextColumn->getBottomPosition() ==
              2);
        vars->setHiSpeedFix(HiSpeedFix::Max);
        CHECK(viewport->property("pixelsPerBeat").toDouble() == 60);
        viewport->setProperty("chartData",
                              QVariant::fromValue(gameplay->chartData()));
        CHECK(viewport->property("pixelsPerBeat").toDouble() == 150);
        CHECK(nextColumn->getTopPosition() - nextColumn->getBottomPosition() ==
              2);
        REQUIRE(QTest::qWaitFor([&] {
            return nextPlayer->getStatus() ==
                   gameplay_logic::ChartRunner::Ready;
        }));
        nextPlayer->update(1s, false);
        CHECK(nextPlayer->getSpeedMultiplier() == 0.5);
        CHECK(viewport->property("pixelsPerBeat").toDouble() == 75);
        CHECK(nextColumn->getTopPosition() - nextColumn->getBottomPosition() ==
              4);
        nextPlayer->update(2s, false);
        CHECK(nextPlayer->getSpeedMultiplier() == 0);
        CHECK(viewport->property("pixelsPerBeat").toDouble() == 0);
        CHECK(std::isinf(nextColumn->getBottomPosition()));
        CHECK(std::isinf(nextColumn->getTopPosition()));
        nextPlayer->update(4s, false);
        CHECK(nextPlayer->getSpeedMultiplier() == -1);
        CHECK(viewport->property("pixelsPerBeat").toDouble() == -150);
        CHECK(nextColumn->getBottomPosition() ==
              Catch::Approx(nextPlayer->getPosition() - 2));
        CHECK(nextColumn->getTopPosition() ==
              Catch::Approx(nextPlayer->getPosition()));
        vars->setOffset(1000);
        CHECK(nextPlayer->speedMultiplierAt(0s) == 0.5);
        vars->setOffset(0);
        viewport.reset();
        vars->resetHiSpeedFix();
        vars->resetNoteScreenTimeMillis();
    }
    QQmlComponent navigation(&engine);
    navigation.setData(R"(
import QtQuick
QtObject {
    property Item currentScreen: null
    property int returns: 0
    function returnToPreviousScreen() {
        ++returns;
        currentScreen.enabled = false;
        currentScreen = null;
        return true;
    }
})",
                       QUrl());
    std::unique_ptr<QObject> host(navigation.create());
    REQUIRE(host);
    engine.rootContext()->setContextProperty("globalRoot", host.get());
    QQmlComponent component(&engine);
    component.setData(R"(
import QtQuick
import RhythmGameQml
Item {
    id: screen
    required property GameplayContext gameplay
    property int activations: 0
    Item {
        StandardGameplayFlow {
            id: flow
            gameplay: screen.gameplay
            readySoundSource: ""
            exitFeedbackSource: ""
            startDelayMillis: 0
            retryEnabled: false
            onStageActivated: ++screen.activations
        }
    }
})",
                      QUrl());
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    std::unique_ptr<QObject> screen(component.createWithInitialProperties(
      { { "gameplay", QVariant::fromValue(gameplay.get()) },
        { "enabled", false } }));
    INFO(component.errorString().toStdString());
    REQUIRE(screen);
    auto* flow = qmlContext(screen.get())->objectForName("flow");
    REQUIRE(flow);
    flow->setProperty("readySoundSource", QUrl());
    flow->setProperty("exitFeedbackSource", QUrl());
    flow->setProperty("startDelayMillis", arenaManaged ? 50 : 0);
    if (arenaManaged) {
        flow->setProperty("startReady", false);
    }
    flow->setProperty("retryEnabled", false);
    QSignalSpy activated(flow, SIGNAL(stageActivated()));
    REQUIRE(activated.isValid());
    auto* screenItem = qobject_cast<QQuickItem*>(screen.get());
    REQUIRE(screenItem);
    QQuickWindow window;
    window.resize(960, 540);
    screenItem->setSize(window.size());
    screenItem->setParentItem(window.contentItem());
    window.show();
    host->setProperty("currentScreen", QVariant::fromValue(screen.get()));
    auto* flowItem = qobject_cast<QQuickItem*>(flow);
    REQUIRE(flowItem);
    REQUIRE(flowItem->parentItem() != screenItem);
    CHECK_FALSE(flowItem->isEnabled());
    QElapsedTimer timeout;
    timeout.start();
    while (gameplay->status() == gameplay_logic::ChartRunner::Loading &&
           timeout.elapsed() < 5000) {
        QCoreApplication::processEvents();
        QThread::msleep(1);
    }
    REQUIRE(gameplay->status() == gameplay_logic::ChartRunner::Ready);
    QTest::qWait(100);
    CHECK(gameplay->status() == gameplay_logic::ChartRunner::Ready);
    CHECK_FALSE(chartRunner->startPending());
    CHECK(activated.count() == 0);
    QVariant exited;
    REQUIRE(
      QMetaObject::invokeMethod(flow, "exit", Q_RETURN_ARG(QVariant, exited)));
    CHECK_FALSE(exited.toBool());
    CHECK(host->property("returns").toInt() == 0);
    screenItem->setEnabled(true);
    CHECK(flowItem->isEnabled());
    timeout.restart();
    if (arenaManaged) {
        QTest::qWait(100);
        CHECK_FALSE(chartRunner->startPending());
        QSignalSpy pending(chartRunner,
                           &gameplay_logic::ChartRunner::startPendingChanged);
        flow->setProperty("startReady", true);
        // Run the queued startup callback without racing its 50 ms delay.
        QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
        CHECK_FALSE(chartRunner->startPending());
        flowItem->parentItem()->setEnabled(false);
        CHECK_FALSE(flowItem->isEnabled());
        QTest::qWait(100);
        CHECK_FALSE(chartRunner->startPending());
        CHECK(pending.count() == 0);
        flowItem->parentItem()->setEnabled(true);
        timeout.restart();
        while (!chartRunner->startPending() && timeout.elapsed() < 5000) {
            QCoreApplication::processEvents();
            QThread::msleep(1);
        }
        REQUIRE(chartRunner->startPending());
        CHECK(gameplay->status() == gameplay_logic::ChartRunner::Ready);
        CHECK(pending.count() == 1);
        CHECK(activated.count() == 1);
        screenItem->setEnabled(false);
        screenItem->setEnabled(true);
        QTest::qWait(100);
        CHECK(pending.count() == 1);
        CHECK(activated.count() == 1);
        chartRunner->releaseStart();
        CHECK(gameplay->status() == gameplay_logic::ChartRunner::Running);
        CHECK_FALSE(chartRunner->startPending());
        INFO(warnings.join('\n').toStdString());
        CHECK(warnings.isEmpty());
        return;
    }
    while (gameplay->status() != gameplay_logic::ChartRunner::Running &&
           timeout.elapsed() < 5000) {
        QCoreApplication::processEvents();
        QThread::msleep(1);
    }
    CHECK(gameplay->status() == gameplay_logic::ChartRunner::Running);
    CHECK(activated.count() == 1);
    // The complete flow supplies speed controls without theme-specific wiring.
    {
        using input::BmsKey;
        auto* vars = profile->getVars()->getGeneralVars();
        input.buttonPressed(BmsKey::Select1, 1000);
        input.buttonPressed(BmsKey::Col1sUp, 1001);
        input.col1sUpTicked(1, input::InputTranslator::ButtonTick);
        CHECK(vars->getNoteScreenTimeMillis() == Catch::Approx(999));
        input.buttonReleased(BmsKey::Col1sUp, 1002);
        input.buttonReleased(BmsKey::Select1, 1003);
        flow->setProperty("speedControlsEnabled", false);
        input.buttonPressed(BmsKey::Select1, 2000);
        input.buttonPressed(BmsKey::Col1sUp, 2001);
        input.col1sUpTicked(1, input::InputTranslator::ButtonTick);
        CHECK(vars->getNoteScreenTimeMillis() == Catch::Approx(999));
        input.buttonReleased(BmsKey::Col1sUp, 2002);
        input.buttonReleased(BmsKey::Select1, 2003);
        flow->setProperty("speedControlsEnabled", true);
        vars->resetNoteScreenTimeMillis();
    }
    INFO(warnings.join('\n').toStdString());
    CHECK(warnings.isEmpty());
}
} // namespace

TEST_CASE("StandardGameplayFlow inherits screen activation through containers",
          "[qml][StandardGameplayFlow]")
{
    checkGameplayFlow(false);
}

TEST_CASE("StandardGameplayFlow supports double play and battle",
          "[qml][StandardGameplayFlow]")
{
    checkGameplayFlow(false, GENERATE("double", "battle"));
}

TEST_CASE("Arena gameplay waits for presentation before requesting its start",
          "[qml][StandardGameplayFlow][ArenaGameplayStartup]")
{
    checkGameplayFlow(true);
}

TEST_CASE("Discord arena joins wait for the browser and its room directory",
          "[DiscordJoinFlow][StandardGameplayFlow]")
{
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(R"(
import QtQuick
import QtQuick.Controls
import RhythmGameQml

Item {
    id: screen
    property alias ready: fakeSession.directoryReady
    property alias pending: flow.pendingRoom
    property int browserOpens: 0
    property string joined: ""
    property string promptedRoom: ""
    property alias roomId: fakeSession.roomId
    property alias arenaState: fakeSession.state
    property alias loginRequired: fakeSession.loginRequired
    property alias admissionPending: fakeSession.admissionPending
    property int leaveRequests: 0
    property Item trackedBrowser: null
    readonly property int depth: stack.depth
    readonly property string current: stack.currentItem?.objectName ?? ""
    property int oldDisconnects: 0
    function back() { stack.popCurrentItem(StackView.Immediate); }
    function enterGameplay() { stack.pushItem(page, {objectName: "gameplay"}, StackView.Immediate); }
    function enterResults(fromArena) {
        if (fromArena)
            trackedBrowser = stack.pushItem(oldBrowser, {}, StackView.Immediate);
        stack.pushItem(page, {objectName: "select"}, StackView.Immediate);
        stack.pushItem(page, {objectName: "result"}, StackView.Immediate);
    }
    function receive(room) { flow.receive(room); }
    QtObject {
        id: fakeSession
        property int state: ArenaSession.Browsing
        property bool directoryReady: false
        property bool active: true
        property bool admissionPending: false
        property bool loginRequired: false
        property string roomId: ""
        onRoomIdChanged: roomChanged()
        property string errorCode: ""
        signal roomChanged()
        signal invitePasswordRequired(string id, string name)
        signal errorChanged()
        function joinInvitedRoom(room) {
            if (room === "locked")
                invitePasswordRequired(room, "Locked room");
            else
                screen.joined = room;
        }
        function leaveRoom() { screen.leaveRequests++; }
        function cancelAdmissionAwaitingLogin() {
            if (loginRequired) {
                loginRequired = false;
                admissionPending = false;
            }
        }
    }
    Component { id: page; Item {} }
    Component {
        id: lobby
        Item {
            objectName: "lobby"
            function openJoinDialog(id, name, origin) {
                if (this.objectName === "lobby" && origin === null)
                    screen.promptedRoom = id + "/" + name;
            }
        }
    }
    Component {
        id: oldBrowser
        Item {
            Component.onDestruction: {
                screen.oldDisconnects++;
                fakeSession.active = false;
                fakeSession.directoryReady = false;
            }
        }
    }
    StackView {
        id: stack
        initialItem: Item { objectName: "main" }
    }
    DiscordArenaJoin {
        id: flow
        session: fakeSession
        stackBusy: false
        currentScreen: stack.currentItem
        arenaBrowser: screen.trackedBrowser
        returnToMain: function() {
            if (stack.depth > 1)
                stack.popToIndex(0, StackView.Immediate);
        }
        showBrowser: function() {
            screen.browserOpens++;
            fakeSession.active = true;
            screen.trackedBrowser = stack.pushItem(lobby, {}, StackView.Immediate);
            return screen.trackedBrowser;
        }
    }
}
)",
                      QUrl());
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    std::unique_ptr<QObject> object(component.create());
    REQUIRE(object);
    const auto invite = [&](QString room) {
        REQUIRE(QMetaObject::invokeMethod(
          object.get(), "receive", Q_ARG(QVariant, room)));
        QCoreApplication::processEvents();
    };
    SECTION("cold browser and delayed directory")
    {
        invite("room-1");
        CHECK(object->property("browserOpens").toInt() == 1);
        CHECK(object->property("joined").toString().isEmpty());
        object->setProperty("ready", true);
        REQUIRE(QTest::qWaitFor(
          [&] { return object->property("joined").toString() == "room-1"; }));
        CHECK(object->property("pending").toString().isEmpty());
    }
    SECTION("leaving the browser cancels a pending join")
    {
        invite("room-1");
        REQUIRE(QMetaObject::invokeMethod(object.get(), "back"));
        QCoreApplication::processEvents();
        object->setProperty("ready", true);
        QCoreApplication::processEvents();
        CHECK(object->property("pending").toString().isEmpty());
        CHECK(object->property("joined").toString().isEmpty());
    }
    SECTION("solo and Arena results both lead to a fresh lobby above main")
    {
        const bool fromArena = GENERATE(false, true);
        REQUIRE(QMetaObject::invokeMethod(
          object.get(), "enterResults", Q_ARG(QVariant, fromArena)));
        REQUIRE(object->property("current").toString() == "result");
        invite("room-2");
        REQUIRE(QTest::qWaitFor(
          [&] { return object->property("current").toString() == "lobby"; }));
        CHECK(object->property("depth").toInt() == 2);
        CHECK(object->property("browserOpens").toInt() == 1);
        CHECK(object->property("oldDisconnects").toInt() == int(fromArena));
        object->setProperty("ready", true);
        REQUIRE(QTest::qWaitFor(
          [&] { return object->property("joined").toString() == "room-2"; }));
        REQUIRE(QMetaObject::invokeMethod(object.get(), "back"));
        CHECK(object->property("current").toString() == "main");
    }
    SECTION(
      "a room switch waits for departure and joins without another prompt")
    {
        using State = arena::ArenaSession::State;
        object->setProperty("arenaState", int(State::InRoom));
        object->setProperty("roomId", "old");
        object->setProperty("ready", true);
        invite("room-2");
        CHECK(object->property("leaveRequests").toInt() == 1);
        CHECK(object->property("browserOpens").toInt() == 0);
        const auto reconnect = GENERATE(false, true);
        if (reconnect) {
            object->setProperty("arenaState", int(State::Reconnecting));
            QCoreApplication::processEvents();
            invite("room-3");
            REQUIRE(object->property("leaveRequests").toInt() == 1);
            object->setProperty("arenaState", int(State::InRoom));
            REQUIRE(QTest::qWaitFor(
              [&] { return object->property("leaveRequests").toInt() == 2; }));
        }
        object->setProperty("roomId", "");
        object->setProperty("arenaState", int(State::Browsing));
        REQUIRE(QTest::qWaitFor([&] {
            return object->property("joined").toString() ==
                   (reconnect ? "room-3" : "room-2");
        }));
        CHECK(object->property("leaveRequests").toInt() == (reconnect ? 2 : 1));
    }
    SECTION("an invite supersedes a room action waiting for login")
    {
        object->setProperty("admissionPending", true);
        object->setProperty("loginRequired", true);
        object->setProperty("ready", true);
        invite("room-2");
        CHECK_FALSE(object->property("loginRequired").toBool());
        REQUIRE(QTest::qWaitFor(
          [&] { return object->property("joined").toString() == "room-2"; }));
    }
    SECTION("the active multiplayer skin supplies its password dialog")
    {
        object->setProperty("ready", true);
        invite("locked");
        CHECK(object->property("promptedRoom").toString() ==
              "locked/Locked room");
    }
    SECTION("an invite leaves gameplay immediately")
    {
        REQUIRE(QMetaObject::invokeMethod(object.get(), "enterGameplay"));
        REQUIRE(object->property("current").toString() == "gameplay");
        object->setProperty("ready", true);
        invite("room-1");
        REQUIRE(QTest::qWaitFor(
          [&] { return object->property("joined").toString() == "room-1"; }));
        CHECK(object->property("depth").toInt() == 2);
    }
}
