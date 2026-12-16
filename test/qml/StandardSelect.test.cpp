#include "Rg.h"
#include "InputAttached.h"
#include "charts/ChartDataFactory.h"
#include "db/DefineDb.h"
#include "support/QStringToPath.h"
#include "arena/FakeArenaIdentityProvider.h"
#include "arena/FakeArenaScheduler.h"
#include "arena/FakeArenaTransport.h"

#include <catch2/catch_test_macros.hpp>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QWheelEvent>

#include <memory>

TEST_CASE("Standard selection keeps navigation and saved choices together",
          "[qml][StandardSelect]")
{
    QTemporaryDir directory;
    const auto path = support::qStringToPath(directory.path());
    db::SqliteCppDb database(path / "songs.sqlite");
    db::defineDb(database);
    database.execute("INSERT INTO parent_dir(id,parent_dir,dir) VALUES "
                     "(1,NULL,'A/'),(2,NULL,'B/'),(3,'B/','B/C/')");
    input::InputTranslator input(&database);
    QNetworkAccessManager network;
    audio::AudioEngine audio;
    library::SongAssetStore assets;
    library::SongFolderFactory folders(&database);
    library::Tables tables(
      &network, QDir(directory.filePath("tables")), &database);
    profiles::ProfileList profiles(path / "songs.sqlite",
                                   &database,
                                   {},
                                   path / "profiles",
                                   {},
                                   &network,
                                   &assets);
    auto* first = profiles.getMainProfile();
    auto* second = profiles.createProfile();
    REQUIRE(first);
    REQUIRE(second);
    profiles.setMainProfile(first);
    arena::test::FakeArenaTransport transport;
    arena::test::FakeArenaIdentityProvider identity;
    arena::test::FakeArenaScheduler scheduler;
    arena::ArenaSession arena(&transport,
                              &identity,
                              &scheduler,
                              QUrl("wss://arena.example.test"),
                              "test");
    qml::Rg rg{ nullptr, &input,  nullptr, nullptr,   &folders, nullptr,
                nullptr, nullptr, nullptr, &profiles, &arena,   nullptr,
                &tables, nullptr, &audio,  nullptr,   &assets };
    auto* previousRg = qml::Rg::instance;
    auto* previousInput = qml::InputAttached::inputSignalProvider;
    qml::Rg::instance = &rg;
    qml::InputAttached::inputSignalProvider = &input;
    const auto restore = qScopeGuard([&] {
        qml::Rg::instance = previousRg;
        qml::InputAttached::inputSignalProvider = previousInput;
    });
    QStringList warnings;
    QQmlEngine engine;
    QObject::connect(
      &engine, &QQmlEngine::warnings, [&](const QList<QQmlError>& errors) {
          for (const auto& error : errors) {
              warnings.append(error.toString());
          }
      });
    QQmlComponent component(&engine);
    component.setData(R"(
import QtQuick
import QtQuick.Controls.FluentWinUI3
import RhythmGameQml
Item {
    id: screen
    width: 640
    height: 480
    property alias selection: selection
    property alias list: list
    property bool wheelOverlayVisible: false
    property int overlayWheelEvents: 0
    readonly property int k7: SelectKeymodeFilter.K7
    readonly property int k5: SelectKeymodeFilter.K5
    readonly property int allKeys: SelectKeymodeFilter.All
    readonly property int titleSort: SelectSortMode.Title
    readonly property int levelSort: SelectSortMode.Level
    StandardSelectController {
        id: selection
        preview: null
        ranking: null
        backgroundMusic: null
        feedbackEnabled: false
        previewFilesEnabled: false
        folderClearStatsEnabled: false
    }
    StandardSelectListView {
        id: list
        anchors.fill: parent
        controller: selection
        focus: true
        delegate: ItemDelegate {
            required property int index
            required property var modelData
            width: ListView.view.width
            height: 40
            text: modelData instanceof ChartData ? modelData.title : modelData
            onClicked: list.activate(index)
        }
    }
    Item {
        anchors.fill: list
        visible: screen.wheelOverlayVisible
        WheelHandler {
            onWheel: ++screen.overlayWheelEvents
        }
    }
})",
                      QUrl("qrc:/StandardSelectTest.qml"));
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    std::unique_ptr<QObject> screen(component.create());
    INFO(component.errorString().toStdString());
    REQUIRE(screen);
    QQuickWindow window;
    auto* root = qobject_cast<QQuickItem*>(screen.get());
    root->setParentItem(window.contentItem());
    window.resize(640, 480);
    window.show();
    auto* list = screen->property("list").value<QQuickItem*>();
    REQUIRE(list);
    list->forceActiveFocus();
    engine.globalObject().setProperty("screen",
                                      engine.newQObject(screen.get()));
    const auto settle = [] {
        QCoreApplication::processEvents();
        QCoreApplication::processEvents();
    };
    const auto run = [&](const QString& script) {
        const auto result = engine.evaluate(script);
        INFO(script.toStdString());
        INFO(result.toString().toStdString());
        REQUIRE_FALSE(result.isError());
        settle();
    };
    const auto check = [&](const QString& expression) {
        const auto result = engine.evaluate(expression);
        INFO(expression.toStdString());
        INFO(result.toString().toStdString());
        INFO(engine
               .evaluate("JSON.stringify({count: screen.list.count, "
                         "index: screen.list.currentIndex, "
                         "focused: screen.selection.focusedItem, "
                         "history: screen.selection.historyStack})")
               .toString()
               .toStdString());
        REQUIRE_FALSE(result.isError());
        CHECK(result.toBool());
    };
    settle();

    SECTION("only the latest search can update the selection and history")
    {
        const charts::ChartDataFactory factory;
        auto components = factory.loadChartData(
          "#TITLE Async\n#BPM 120\n#00111:0100\n",
          "A/one.bms",
          [](auto) { return 1; },
          1);
        components.chartData->save(database);
        engine.globalObject().setProperty("hits", -1);
        engine.globalObject().setProperty("stale", false);
        run("screen.selection.searchAsync('Async', n => stale = true); "
            "screen.selection.searchAsync('Async', n => hits = n)");
        REQUIRE(QTest::qWaitFor(
          [&] { return engine.globalObject().property("hits").toInt() >= 0; },
          5000));
        check("hits === 1 && !stale && screen.list.count === 1 && "
              "screen.selection.historyStack.length === 2 && "
              "screen.selection.historyStack[1].searchQuery === 'Async'");
        run("screen.selection.searchAsync('Async', n => stale = true); "
            "screen.selection.goBack(); hits = -1; "
            "screen.selection.searchAsync('noSuchTitle', n => hits = n)");
        REQUIRE(QTest::qWaitFor(
          [&] { return engine.globalObject().property("hits").toInt() >= 0; },
          5000));
        check("hits === 0 && !stale && screen.list.count === 2 && "
              "screen.selection.historyStack.length === 1");
    }

    SECTION(
      "arrows, activation, empty folders and return restore the same selection")
    {
        check("screen.list.count === 2 && screen.list.currentIndex === 0");
        QTest::keyClick(&window, Qt::Key_Down);
        settle();
        check("screen.list.currentIndex === 1 && screen.selection.focusedItem "
              "=== 'B/'");
        QTest::keyClick(&window, Qt::Key_Return);
        settle();
        check(
          "screen.list.count === 1 && screen.selection.focusedItem === 'B/C/'");
        run("screen.list.activate(0)");
        check("screen.list.count === 0 && screen.list.currentIndex === -1 && "
              "screen.selection.focusedItem === null");
        QTest::keyClick(&window, Qt::Key_Down);
        settle();
        check("screen.list.currentIndex === -1");
        run("screen.selection.goBack(); screen.selection.goBack()");
        check("screen.list.currentIndex === 1 && screen.selection.focusedItem "
              "=== 'B/'");
        QTest::keyClick(&window, Qt::Key_Down);
        settle();
        check("screen.list.currentIndex === 0 && screen.selection.focusedItem "
              "=== 'A/'");
        run("screen.selection.inputEnabled = false");
        QTest::keyClick(&window, Qt::Key_Down);
        QTest::keyClick(&window, Qt::Key_Return);
        settle();
        check("screen.list.count === 2 && screen.list.currentIndex === 0");
        run(
          "screen.selection.inputEnabled = true; screen.list.currentIndex = 1");
        check("screen.selection.focusedItem === 'B/'");
        database.execute(
          "INSERT INTO parent_dir(parent_dir,dir) VALUES (NULL,'0/')");
        emit folders.contentsChanged();
        settle();
        check("screen.list.currentIndex === 2 && screen.selection.focusedItem "
              "=== 'B/'");
        for (const auto size : { QSize(400, 800), QSize(1280, 480) }) {
            root->setSize(size);
            window.resize(size);
            settle();
            CHECK(list->size() == QSizeF(size));
            check("screen.list.currentIndex === 2 && "
                  "screen.selection.focusedItem === 'B/'");
        }
    }

    SECTION("selection accepts repeated rows and recovers from stale indices")
    {
        run("screen.selection.minimumEntryCount = 6; "
            "screen.selection.setFocused("
            "screen.selection.presentationEntries[5], 5)");
        check("screen.selection.focusedIndex === 1 && "
              "screen.selection.focusedItem === 'B/'");
        run("screen.selection.setFocused('A/', 1)");
        check("screen.selection.focusedIndex === 0 && "
              "screen.selection.focusedItem === 'A/'");
        run("screen.selection.setFocused('B/')");
        check("screen.selection.focusedIndex === 1");
        run("screen.selection.setFocused('absent/', 0)");
        check("screen.selection.focusedIndex === -1 && "
              "screen.selection.focusedItem === null");
        run("screen.selection.setFocused('A/', 0); "
            "screen.selection.setFocused(null, 0)");
        check("screen.selection.focusedIndex === -1 && "
              "screen.selection.focusedItem === null");
    }

    SECTION("wheel input selects rows through the controller")
    {
        database.execute("INSERT INTO parent_dir(parent_dir,dir) VALUES "
                         "(NULL,'C/'),(NULL,'D/')");
        emit folders.contentsChanged();
        run("screen.list.anchors.margins = 180");
        check("screen.list.count === 4 && screen.list.currentIndex === 0");
        auto* selection = screen->property("selection").value<QObject*>();
        REQUIRE(selection);
        QSignalSpy moves(selection, SIGNAL(moveRequested(int, bool, bool)));
        REQUIRE(moves.isValid());
        const auto wheel =
          [&](QPoint angle, QPoint pixels = {}, bool inside = true) {
              const auto position =
                inside ? list->mapToScene(QPointF(20, 20)) : QPointF(10, 10);
              QWheelEvent event(position,
                                window.mapToGlobal(position.toPoint()),
                                pixels,
                                angle,
                                Qt::NoButton,
                                Qt::NoModifier,
                                Qt::NoScrollPhase,
                                false);
              QCoreApplication::sendEvent(&window, &event);
              settle();
          };

        wheel({ 0, -120 });
        check("screen.list.currentIndex === 1 && "
              "screen.selection.focusedItem === 'B/'");
        REQUIRE(moves.count() == 1);
        CHECK(moves.last().at(0).toInt() == 1);
        CHECK(moves.last().at(2).toBool());
        wheel({ 0, 120 });
        check("screen.list.currentIndex === 0");
        wheel({ 0, 120 });
        check("screen.list.currentIndex === 3 && "
              "screen.selection.focusedItem === 'D/'");
        wheel({ 0, -240 });
        check("screen.list.currentIndex === 1");

        // Fine wheel deltas accumulate without moving the viewport separately.
        const auto beforeContentY = list->property("contentY").toReal();
        moves.clear();
        wheel({ 0, -50 });
        check("screen.list.currentIndex === 1");
        CHECK(moves.isEmpty());
        CHECK(list->property("contentY").toReal() == beforeContentY);
        wheel({ 0, -70 });
        check("screen.list.currentIndex === 2");
        CHECK(moves.count() == 1);
        wheel({}, { 0, 120 });
        check("screen.list.currentIndex === 1");

        moves.clear();
        wheel({ 120, 0 });
        wheel({ 0, -120 }, {}, false);
        run("screen.wheelOverlayVisible = true");
        wheel({ 0, -120 });
        check("screen.overlayWheelEvents === 1 && "
              "screen.list.currentIndex === 1");
        CHECK(moves.isEmpty());
        run("screen.wheelOverlayVisible = false");

        // Disabling input clears a partial notch rather than saving it for
        // later.
        wheel({ 0, -60 });
        run("screen.selection.inputEnabled = false");
        wheel({ 0, -120 });
        run("screen.selection.inputEnabled = true");
        wheel({ 0, -60 });
        CHECK(moves.isEmpty());
        wheel({ 0, -60 });
        check("screen.list.currentIndex === 2");
        moves.clear();
        run("screen.enabled = false");
        wheel({ 0, -120 });
        run("screen.enabled = true; screen.selection.enabled = false");
        wheel({ 0, -120 });
        CHECK(moves.isEmpty());
        check("screen.list.currentIndex === 2");
        run("screen.selection.enabled = true; screen.list.enabled = false");
        wheel({ 0, -120 });
        CHECK(moves.isEmpty());
        run("screen.list.enabled = true; screen.list.activate(2)");
        check("screen.list.count === 0 && screen.list.currentIndex === -1");
        wheel({ 0, -120 });
        check("screen.list.currentIndex === -1 && "
              "screen.selection.focusedItem === null");
    }

    SECTION("saved choices follow the active profile in both directions")
    {
        run("screen.selection.setKeymodeFilter(screen.k7); "
            "screen.selection.setSortMode(screen.levelSort); "
            "screen.selection.setReplayType(2)");
        CHECK(first->getVars()->getGeneralVars()->getSelectKeymodeFilter() ==
              profiles::SelectKeymodeFilter::K7);
        CHECK(first->getVars()->getGeneralVars()->getReplayType() == 2);
        CHECK(first->getVars()->getGeneralVars()->getSelectSortMode() ==
              profiles::SelectSortMode::Level);
        profiles.setMainProfile(second);
        settle();
        check("screen.selection.keymodeFilter === 0 && "
              "screen.selection.replayType === 0 && "
              "screen.selection.sortMode === screen.titleSort");
        check("screen.selection.setKeymodeFilter(screen.k5) && "
              "screen.selection.setReplayType(3)");
        CHECK(second->getVars()->getGeneralVars()->getSelectKeymodeFilter() ==
              profiles::SelectKeymodeFilter::K5);
        CHECK(second->getVars()->getGeneralVars()->getReplayType() == 3);
        profiles.setMainProfile(first);
        settle();
        check("screen.selection.keymodeFilter === screen.k7 && "
              "screen.selection.replayType === 2 && "
              "screen.selection.sortMode === screen.levelSort");
        first->getVars()->getGeneralVars()->setSelectKeymodeFilter(
          profiles::SelectKeymodeFilter::K5);
        first->getVars()->getGeneralVars()->setSelectSortMode(
          profiles::SelectSortMode::Title);
        first->getVars()->getGeneralVars()->setReplayType(1);
        settle();
        check("screen.selection.keymodeFilter === screen.k5 && "
              "screen.selection.sortMode === screen.titleSort && "
              "screen.selection.replayType === 1");
    }

    SECTION("assignments cannot detach a selector from saved choices")
    {
        for (const auto* property :
             { "keymodeFilter", "sortMode", "replayType" }) {
            const auto script =
              QString("'use strict'; screen.selection.%1 = 999").arg(property);
            const auto result = engine.evaluate(script);
            INFO(script.toStdString());
            CHECK(result.isError());
        }
        check("screen.selection.keymodeFilter === screen.allKeys && "
              "screen.selection.sortMode === screen.titleSort && "
              "screen.selection.replayType === 0");
        check("screen.selection.setKeymodeFilter(screen.k7) && "
              "screen.selection.setSortMode(screen.levelSort) && "
              "screen.selection.setReplayType(2)");
        check("screen.selection.keymodeFilter === screen.k7 && "
              "screen.selection.sortMode === screen.levelSort && "
              "screen.selection.replayType === 2");
    }

    SECTION("setters reject unknown values and inactive requests")
    {
        run("screen.selection.setKeymodeFilter(screen.k7); "
            "screen.selection.setSortMode(screen.levelSort); "
            "screen.selection.setReplayType(2)");
        for (const auto* value : { "999",
                                   "-1",
                                   "1.5",
                                   "'1'",
                                   "NaN",
                                   "Infinity",
                                   "null",
                                   "undefined" }) {
            for (const auto* method :
                 { "setKeymodeFilter", "setSortMode", "setReplayType" }) {
                check(QString("screen.selection.%1(%2) === false")
                        .arg(method, value));
            }
        }
        // A custom cycle list cannot make an unknown sort value valid.
        run("screen.selection.sortModes = [999]");
        check("screen.selection.setSortMode(999) === false");
        check("screen.selection.cycleSortMode() === false");
        check("screen.selection.setReplayType(4) === false");
        check("screen.selection.keymodeFilter === screen.k7 && "
              "screen.selection.sortMode === screen.levelSort && "
              "screen.selection.replayType === 2");
        CHECK(first->getVars()->getGeneralVars()->getSelectKeymodeFilter() ==
              profiles::SelectKeymodeFilter::K7);
        run("screen.selection.enabled = false");
        check("screen.selection.setKeymodeFilter(screen.allKeys) === false");
        check("screen.selection.setSortMode(screen.titleSort) === false");
        check("screen.selection.setReplayType(0) === false");
        check("screen.selection.cycleSortMode() === false");
        check("screen.selection.cycleReplayType() === false");
        CHECK(first->getVars()->getGeneralVars()->getReplayType() == 2);
        CHECK(first->getVars()->getGeneralVars()->getSelectSortMode() ==
              profiles::SelectSortMode::Level);
    }

    SECTION("cycling wraps choices and its order does not restrict setters")
    {
        run("screen.selection.sortModes = [screen.levelSort]");
        check("screen.selection.setSortMode(screen.titleSort)");
        check("screen.selection.cycleSortMode() && "
              "screen.selection.sortMode === screen.levelSort");
        run(
          "screen.selection.sortModes = [screen.levelSort, screen.titleSort]");
        check("screen.selection.cycleSortMode(-1) && "
              "screen.selection.sortMode === screen.titleSort");
        check("screen.selection.cycleSortMode() && "
              "screen.selection.sortMode === screen.levelSort");
        check("screen.selection.cycleSortMode(0.5) === false");
        check("screen.selection.cycleSortMode('1') === false");
        run("screen.selection.sortModes = []");
        check("screen.selection.cycleSortMode() === false");
        check("screen.selection.setSortMode(screen.titleSort)");
        check("screen.selection.setReplayType(3)");
        check("screen.selection.cycleReplayType() && "
              "screen.selection.replayType === 0");
        check("screen.selection.cycleReplayType() && "
              "screen.selection.replayType === 1");
    }
    INFO(warnings.join('\n').toStdString());
    CHECK(warnings.isEmpty());
}
