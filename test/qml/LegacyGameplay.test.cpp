#include "Rg.h"
#include "ScreenContexts.h"
#include "InputAttached.h"
#include "Lr2/Lr2NativeCursor.h"
#include "themes/lr2/Lr2SkinModel.h"
#include "gameplay/ChartFactory.h"
#include "db/DefineDb.h"
#include "app/Languages.h"
#include "gameplay/rules/Lr2TimingWindows.h"
#include "gameplay/rules/Lr2HitValues.h"
#include "gameplay/rules/GaugeFactory.h"
#include "gameplay/rules/Lr2Gauge.h"
#include <QQmlExpression>
#include <QVideoSink>
#include <QQmlPropertyMap>
#include "themes/lr2/Lr2ThemeScanner.h"
#include "gameplay/rules/TimingWindowsFromHash.h"
#include "audio/AudioPlayer.h"
#include "profiles/SerializeConfig.h"
#include "support/QStringToPath.h"
#include "arena/FakeArenaIdentityProvider.h"
#include "arena/FakeArenaScheduler.h"
#include "arena/FakeArenaTransport.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <QCoreApplication>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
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
#include <cmath>

Q_IMPORT_QML_PLUGIN(RhythmGameQml_Lr2Plugin)

namespace {
void
registerLegacySkinTypes()
{
    qmlRegisterType<themes::lr2::Lr2SkinModel>(
      "RhythmGameQml", 1, 0, "Lr2SkinModel");
    qmlRegisterType<qml::lr2::Lr2NativeCursor>(
      "RhythmGameQml", 1, 0, "Lr2NativeCursor");
}
// Export the same types as main.cpp before any test imports RhythmGameQml.
Q_COREAPP_STARTUP_FUNCTION(registerLegacySkinTypes)
}

TEST_CASE("Imported PMS gauges animate the tip and respect the skin clock",
          "[qml][LegacyGameplay][pms][GaugeAnimation]")
{
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(R"(
import QtQuick
import RhythmGameQml.Lr2
Lr2GrooveGaugeRenderer {
    id: bar
    property int mode: 3
    property int period: 1500
    property int nodes: 12
    property real life: 85
    property string name: "NORMAL"
    property bool csv: false
    property QtObject host: QtObject {
        property string activeGaugeName1: bar.name
        property bool activeGaugeSurvival1: bar.name === "HARD"
        property bool activeGaugeUsesExSprites1: false
        function gameplayPlayer(side) { return { score: { keymode: 9 } }; }
        function gameplayGaugeValue(score) { return bar.life; }
    }
    screenRoot: host
    srcData: ({op1: 0, op2: 0, op3: 24, gaugeAnimationType: mode,
               gaugeAnimationRange: 3, gaugeAnimationCycle: period,
               div_x: nodes, div_y: 1, grooveGaugeEx: nodes === 12,
               imageSetSources: csv ? [] : Array.from({length: nodes}, (_, i) => ({x: i}))})
    dsts: [{time: 0, x: 0, y: 0, w: 240, h: 20, a: 128, timer: 0, loop: 0}]
    readonly property int tip: gaugeNodeIndex(hpSegments - 1, false)
    readonly property int preceding: gaugeNodeIndex(hpSegments - 2, false)
    readonly property int bright: gaugeNodeIndex(hpSegments - 1, true)
})",
                      QUrl());
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    std::unique_ptr<QObject> bar(component.create());
    REQUIRE(bar);
    const auto number = [&](const char* key) {
        return bar->property(key).toInt();
    };
    CHECK(number("hpSegments") == 17);
    CHECK(number("preceding") == 1);
    CHECK(number("tip") == 0);
    CHECK(number("bright") == 8);
    for (int time : { 0, 375, 749, 750, 1124, 1499, 1500 }) {
        bar->setProperty("skinTime", time);
        const auto alpha = bar->property("tipAlpha").toDouble();
        const auto phase = time % 1500;
        CHECK(std::abs(alpha - std::min(phase, 1499 - phase) / 749.0) < 0.0001);
        CHECK(number("tip") == 0);
    }
    bar->setProperty("period", 33);
    bar->setProperty("skinTime", 8);
    CHECK(std::abs(bar->property("tipAlpha").toDouble() - 8.0 / 15.5) < 0.0001);
    bar->setProperty("period", 1500);
    bar->setProperty("name", "EASY");
    bar->setProperty("life", 2);
    CHECK(number("hpSegments") == 1);
    CHECK(number("bright") == 11);
    bar->setProperty("nodes", 36);
    CHECK(number("bright") == 11);
    bar->setProperty("nodes", 4);
    CHECK_FALSE(bar->property("hasBrightSprite").toBool());
    CHECK(number("tip") == 1);
    bar->setProperty("csv", true);
    bar->setProperty("nodes", 6);
    CHECK(number("bright") == 5);
    bar->setProperty("nodes", 12);
    CHECK(number("bright") == 9);
    bar->setProperty("name", "HARD");
    bar->setProperty("life", 100);
    CHECK(number("hpSegments") == 24);
    bar->setProperty("life", 0);
    CHECK(number("hpSegments") == 0);
    bar->setProperty("life", 100);
    bar->setProperty("mode", 1);
    bar->setProperty("skinTime", 1501);
    CHECK(number("animationStep") == 3);
    CHECK(number("preceding") == 2);
    bar->setProperty("skinTime", 3001);
    CHECK(number("animationStep") == 3);
    bar->setProperty("skinTime", 3002);
    CHECK(number("animationStep") == 2);
    bar->setProperty("mode", 2);
    bar->setProperty("skinTime", 4503);
    CHECK(number("animationStep") == 3);
    bar->setProperty("skinTime", 6004);
    CHECK(number("animationStep") == 0);
    CHECK(number("preceding") == 0);
    bar->setProperty("mode", 0);
    bar->setProperty("skinTime", 7505);
    CHECK(number("animationStep") >= 0);
    CHECK(number("animationStep") <= 3);
}

TEST_CASE("Beatoraja signed timing fits the declared digit count",
          "[qml][LegacyGameplay][pms]")
{
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(R"(
import QtQuick
import RhythmGameQml.Lr2
Lr2NumberRenderer {
    property bool json: true
    srcData: ({div_x: 12, div_y: 2, keta: 4, align: 0, zeropadding: 0,
               signWithinDigits: json})
})",
                      QUrl());
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    std::unique_ptr<QObject> number(component.create());
    REQUIRE(number);
    const auto frames = [&](int value) {
        number->setProperty("value", value);
        QMap<int, int> digits;
        auto children = qobject_cast<QQuickItem*>(number.get())->childItems();
        for (int i = 0; i < children.size(); ++i) {
            auto* child = children.at(i);
            children.append(child->childItems());
            if (child->property("signSlot").isValid()) {
                digits.insert(child->property("digitSlot").toInt(),
                              child->property("frameIndex").toInt());
            }
        }
        return digits.values();
    };
    CHECK(frames(7) == QList<int>{ -1, -1, 11, 7 });
    CHECK(frames(-20) == QList<int>{ -1, 23, 2, 0 });
    CHECK(frames(123) == QList<int>{ 11, 1, 2, 3 });
    CHECK(frames(1234) == QList<int>{ 1, 2, 3, 4 });
    number->setProperty("json", false);
    CHECK(frames(-20) == QList<int>{ 23, 22, 22, 2, 0 });
}

TEST_CASE("Legacy sprites keep image crops stable during hits",
          "[qml][LegacyGameplay]")
{
    QTemporaryDir directory;
    QImage atlas(64, 16, QImage::Format_RGBA8888);
    atlas.fill(Qt::white);
    const auto imagePath = directory.filePath("atlas.png");
    REQUIRE(atlas.save(imagePath));
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(R"(
import QtQuick
import RhythmGameQml.Lr2
Lr2SpriteRenderer {
    width: 64
    height: 64
    dsts: [{time: 0, x: 0, y: 0, w: 16, h: 16,
            a: 255, r: 255, g: 255, b: 255, blend: 1, loop: -1, timer: 50},
           {time: 250, x: 0, y: 0, w: 16, h: 16,
            a: 255, r: 255, g: 255, b: 255, blend: 1}]
    skinTime: 1000
    timerFire: 1000
    sourceTimerFire: 1000
    // Runtime descriptors arrive after the sprite is created.
    sourceHasFrameAnimation: false
})",
                      QUrl());
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    QVariantMap source{ { "source", imagePath },
                        { "x", 0 },
                        { "y", 0 },
                        { "w", 64 },
                        { "h", 16 },
                        { "div_x", 4 },
                        { "div_y", 1 },
                        { "cycle", 250 } };
    std::unique_ptr<QObject> sprite(
      component.createWithInitialProperties({ { "srcData", source } }));
    REQUIRE(sprite);
    REQUIRE(sprite->property("useFastImagePath").toBool());
    auto children = qobject_cast<QQuickItem*>(sprite.get())->childItems();
    QQuickItem* croppedImage = nullptr;
    for (qsizetype i = 0; i < children.size(); ++i) {
        auto* child = children.at(i);
        children.append(child->childItems());
        if (child->property("sourceClipRect").toRectF() ==
            QRectF(0, 0, 16, 16)) {
            croppedImage = child;
        }
    }
    REQUIRE(croppedImage);
    QSignalSpy cropChanges(croppedImage, SIGNAL(sourceClipRectChanged()));
    REQUIRE(cropChanges.isValid());
    auto* frames = sprite->property("animationFrameState").value<QObject*>();
    REQUIRE(frames);

    SECTION("An ordinary sprite keeps its crop when its hit timer stops")
    {
        REQUIRE(sprite->setProperty("timerFire", -1));
        CHECK_FALSE(sprite->property("hasRenderableState").toBool());
        CHECK(croppedImage->property("sourceClipRect").toRectF() ==
              QRectF(0, 0, 16, 16));
        REQUIRE(sprite->setProperty("timerFire", 1000));
        CHECK(sprite->property("hasRenderableState").toBool());
        CHECK(cropChanges.count() == 0);
    }
    SECTION("Animation discovered after creation uses the loaded atlas")
    {
        REQUIRE(sprite->setProperty("sourceHasFrameAnimation", true));
        REQUIRE_FALSE(sprite->property("useFastImagePath").toBool());
        CHECK(croppedImage->property("source").toUrl().isEmpty());
        cropChanges.clear();
        REQUIRE(sprite->setProperty("skinTime", 1100));
        CHECK(frames->property("frameIndex").toInt() == 1);
        REQUIRE(sprite->setProperty("timerFire", -1));
        REQUIRE(sprite->setProperty("timerFire", 1000));
        CHECK(cropChanges.count() == 0);
    }
    SECTION("Manually selected frames use the loaded atlas")
    {
        REQUIRE(sprite->setProperty("frameOverride", 1));
        CHECK(frames->property("frameIndex").toInt() == 1);
        REQUIRE_FALSE(sprite->property("useFastImagePath").toBool());
        cropChanges.clear();
        REQUIRE(sprite->setProperty("frameOverride", 2));
        CHECK(frames->property("frameIndex").toInt() == 2);
        CHECK(cropChanges.count() == 0);
    }
    SECTION("HIDDEN crops the sampled region without changing the image crop")
    {
        source.insert("hiddenCover", true);
        source.insert("hiddenDisappearLine", 8);
        REQUIRE(sprite->setProperty("srcData", source));
        REQUIRE_FALSE(sprite->property("useFastImagePath").toBool());
        CHECK(frames->property("effectiveSourceClipRect").toRectF().height() ==
              8);
        cropChanges.clear();
        source.insert("hiddenDisappearLine", 4);
        REQUIRE(sprite->setProperty("srcData", source));
        CHECK(frames->property("effectiveSourceClipRect").toRectF().height() ==
              4);
        CHECK(cropChanges.count() == 0);
    }
}

static void
checkLegacyGameplay(bool autoplay, bool popn)
{
    CAPTURE(autoplay);
    QTemporaryDir directory;
    const auto root = support::qStringToPath(directory.path());
    db::SqliteCppDb database(root / "songs.sqlite");
    db::defineDb(database);
    input::InputTranslator input(&database);
    QNetworkAccessManager network;
    audio::AudioEngine audio;
    library::SongAssetStore assets;
    library::SongFolderFactory folders(&database);
    library::Tables tables(
      &network, QDir(directory.filePath("tables")), &database);
    app::ProgramSettings settings(directory.path(), directory.path());
    const auto external =
      popn ? qEnvironmentVariable("RHYTHMGAME_TEST_POPN_SKIN") : QString{};
    const auto character = popn && !external.isEmpty()
                             ? qEnvironmentVariable("RHYTHMGAME_TEST_POMYU")
                             : QString{};
    const auto skinPath =
      external.isEmpty() ? directory.filePath("play.lr2skin") : external;
    themes::Screen legacyScreen(
      QUrl("qrc:/qt/qml/RhythmGameQml/Lr2/Lr2GameplayScreen.qml"),
      {},
      themes::ThemeSettings::parse(
        support::qStringToPath(directory.path()),
        QJsonDocument::fromJson(
          R"({"items":[{"id":"testOption","type":"checkbox","name":{"en":"Option"},"default":true}]})")
          .object()),
      {},
      false,
      skinPath);
    if (!external.isEmpty()) {
        const auto found = themes::lr2::scanThemeDirectory(
          support::qStringToPath(external).parent_path());
        bool matched = false;
        for (const auto& family : found) {
            auto it = family.getScreens().constFind("k9");
            if (it != family.getScreens().cend() &&
                QFileInfo(it->getCsvPath()) == QFileInfo(external)) {
                legacyScreen = it.value();
                matched = true;
                break;
            }
        }
        REQUIRE(matched);
        if (!autoplay && external.endsWith("/P-Play/play_9.lr2skin")) {
            using themes::lr2::Lr2SkinParser;
            const auto items =
              QJsonDocument::fromJson(legacyScreen.getSettingsData().toUtf8())
                .object()["items"]
                .toArray();
            REQUIRE(items.size() == 28);
            const auto definition = Lr2SkinParser::compile(external);
            const auto skinDir = QFileInfo(external).dir();
            QFile header(external);
            REQUIRE(header.open(QIODevice::ReadOnly));
            int index = 0;
            while (!header.atEnd()) {
                const auto row = header.readLine().trimmed().split(',');
                if (row.first() != "#CUSTOMOPTION" &&
                    row.first() != "#CUSTOMFILE") {
                    continue;
                }
                REQUIRE(index < items.size());
                const auto item = items.at(index++).toObject();
                const auto id = item["id"].toString();
                CAPTURE(id);
                if (row.first() == "#CUSTOMFILE") {
                    const auto folder =
                      skinDir.filePath(item["path"].toString());
                    const auto selected = item["default"].toString();
                    REQUIRE_FALSE(selected.isEmpty());
                    CHECK(QFileInfo::exists(QDir(folder).filePath(selected)));
                    continue;
                }
                const auto choices = item["choices"].toArray();
                for (int i = 0; i < choices.size(); ++i) {
                    const auto value =
                      choices.at(i).toObject()["value"].toString();
                    CAPTURE(value);
                    const auto skin =
                      Lr2SkinParser::materialize(definition, { { id, value } });
                    CHECK(skin.activeOptions.contains(row.at(2).toInt() + i));
                    CHECK(skin.playOptions.judgeRegions == 3);
                    CHECK(skin.finishMargin == 0);
                    CHECK(skin.playOptions.noteExpansionWidth ==
                          (id == "sequence" && value == "BM" ? 100 : 115));
                    CHECK(skin.playOptions.judgeTimer ==
                          (id == "lost" && value == "ON" ? -1 : 2));
                }
            }
            CHECK(index == items.size());
            const auto selected =
              Lr2SkinParser::materialize(definition,
                                         { { "character_1p", "Aoi-S-1P.png" },
                                           { "character_2p", "Aoi-S-2P.png" },
                                           { "use_stage_file", "OFF" },
                                           { "back_ground", "Rain-S.png" } });
            const auto usesImage = [&](int group, const QString& file) {
                for (const auto& element : selected.elements) {
                    const auto src =
                      element.src.value<themes::lr2::Lr2SrcImage>();
                    if (src.gr == group && src.source.endsWith(file)) {
                        return true;
                    }
                }
                return false;
            };
            CHECK((usesImage(1, "main.png") || usesImage(1, "main2.png")));
            CHECK(usesImage(11, "Rain-S.png"));
            CHECK(usesImage(13, "Aoi-S-1P.png"));
            CHECK(usesImage(14, "Aoi-S-2P.png"));
        }
    }
    const QMap<QString, themes::ThemeFamily> families{
        { "Default",
          themes::ThemeFamily(directory.path(),
                              { { "k5", legacyScreen },
                                { "k7", legacyScreen },
                                { "k9", legacyScreen } },
                              {}) }
    };
    themes::Themes themes(families);
    platform::FileQuery fileQuery;
    profiles::ProfileList profiles(root / "songs.sqlite",
                                   &database,
                                   families,
                                   root / "profiles",
                                   {},
                                   &network,
                                   &assets);
    auto* profile = profiles.getMainProfile();
    REQUIRE(profile);
    if (!character.isEmpty()) {
        auto* screens = profile->getVars()
                          ->getThemeVars()
                          ->value("k9")
                          .value<QQmlPropertyMap*>();
        REQUIRE(screens);
        auto* vars = screens->value("Default").value<QQmlPropertyMap*>();
        REQUIRE(vars);
        const QString prefix =
          external.endsWith(".json") ? "pomyu_chara_" : "character_pomyu_";
        REQUIRE(vars->contains(prefix + "1p"));
        REQUIRE(vars->contains(prefix + "2p"));
        vars->insert(prefix + "1p", character);
        vars->insert(prefix + "2p", "Muni");
    }
    if (popn) {
        profile->getVars()->getGeneralVars()->setGaugeMode(
          profiles::GaugeMode::Exclusive);
        profile->getVars()->getGeneralVars()->setGaugeType("NORMAL");
    }
    arena::test::FakeArenaTransport transport;
    arena::test::FakeArenaIdentityProvider identity;
    arena::test::FakeArenaScheduler scheduler;
    arena::ArenaSession arena(&transport,
                              &identity,
                              &scheduler,
                              QUrl("wss://arena.example.test"),
                              "test");
    const bool lightPop = external.endsWith("/OA_LP/play_9.lr2skin");
    if (popn) {
        QImage frame(256, 256, QImage::Format_RGB32);
        frame.fill(QColor("#285690"));
        REQUIRE(frame.save(directory.filePath("panel.png")));
        profile->getVars()->getGeneralVars()->setBgaSize(autoplay ? 1 : 0);
        if (lightPop) {
            profile->getVars()->getGeneralVars()->setScoreGraphEnabled(false);
        }
    }
    gameplay::ChartFactory factory(&audio, &input, &assets);
    auto components = charts::ChartDataFactory{}.loadChartData(
      popn ? "#TITLE PMS\n#BPM 120\n#BMP01 "
             "panel.png\n#00004:01\n#00024:0001\n#00025:0001\n#00111:01\n"
           : "#TITLE Legacy scoring\n#BPM 120\n#00011:0001\n#00118:01\n"
             "#00251:01\n#00351:01\n"
             "#00252:01\n#00352:01\n#00253:01\n#00353:01\n",
      root / (popn ? "chart.pms" : "chart.bms"),
      [](auto) { return 1; });
    gameplay::ChartFactory::PlayerSpecificData player{
        .profile = profile,
        .gauges =
          popn ? gameplay::rules::selectGauges(
                   profile, gameplay::rules::Lr2Gauge::getPopnGauges(260, 3))
               : gameplay::rules::GaugeFactory{}.getStandardGauges(
                   profile, 200, 5),
        .hitRules =
          gameplay::rules::HitRules{
            gameplay::rules::timingWindowsFromHash(
              components.chartData->getTimingWindowsHash()),
            gameplay::rules::lr2_hit_values::getLr2HitValue,
            popn ? std::optional<double>{ 70 } : std::nullopt },
        .replayedScore = nullptr,
        .noteOrderAlgorithm = profiles::NoteOrderAlgorithm::Normal,
        .noteOrderAlgorithmP2 = profiles::NoteOrderAlgorithm::Normal,
        .randomSeed = 0,
        .autoPlay = autoplay
    };
    auto runner =
      factory.createChart(std::move(components), player, std::nullopt, 2.0);
    auto* chart = runner.get();
    auto* score = chart->getPlayer1()->getScore();
    qml::ScreenContexts contexts;
    std::unique_ptr<qml::GameplayContext> gameplay(
      contexts.createGameplay(runner.release()));
    REQUIRE(QTest::qWaitFor(
      [&] { return chart->getStatus() == gameplay::ChartRunner::Ready; },
      5000));
    QQmlEngine engine;
    app::Languages languages({}, &engine);
    qml::Rg rg{ &settings,  &input,     nullptr, nullptr,   &folders, nullptr,
                &fileQuery, &themes,    nullptr, &profiles, &arena,   nullptr,
                &tables,    &languages, &audio,  nullptr,   &assets };
    auto* previousRg = qml::Rg::instance;
    auto* previousInput = qml::InputAttached::inputSignalProvider;
    auto* previousAudio = audio::AudioPlayer::engine;
    auto* previousAssets = audio::AudioPlayer::assetStore;
    qml::Rg::instance = &rg;
    qml::InputAttached::inputSignalProvider = &input;
    audio::AudioPlayer::engine = &audio;
    audio::AudioPlayer::assetStore = &assets;
    const auto restore = qScopeGuard([&] {
        qml::Rg::instance = previousRg;
        qml::InputAttached::inputSignalProvider = previousInput;
        audio::AudioPlayer::engine = previousAudio;
        audio::AudioPlayer::assetStore = previousAssets;
    });
    QFile skin(directory.filePath("play.lr2skin"));
    REQUIRE(skin.open(QIODevice::WriteOnly));
    if (popn) {
        skin.write(
          "#INFORMATION,4,Test,Test\n#LOADEND,1\n#PLAYSTART,1\n#IMAGE,"
          "atlas.png\n"
          "#SRC_GROOVEGAUGE,0,0,0,0,60,10,6,1,0,0,0,0,24,3,0,1500\n"
          "#DST_GROOVEGAUGE,0,0,10,430,240,10,0,128,255,255,255,1,0,0,0\n");
        skin.write(
          "#SRC_BGA,0,0,0,0,0,0,0,0,0,0,0,0,0\n"
          "#DST_BGA,0,0,0,100,64,64,0,255,255,255,255,0,0,0,0,0,0,0,0,0\n"
          "#SRC_BGA,0,0,0,0,0,0,0,0,0,0,0,0,0\n"
          "#DST_BGA,0,0,540,100,64,64,0,255,255,255,255,0,0,0,0,0,0,0,0,0\n"
          "#SRC_IMAGE,0,0,0,0,10,10,1,1,0,0,0,0,0\n"
          "#DST_IMAGE,0,0,508,77,104,26,0,255,255,255,255,1,0,0,0,0,0,200,0,"
          "0\n");
        QFile chp(directory.filePath("test.chp"));
        REQUIRE(chp.open(QIODevice::WriteOnly));
        // A 16 ms neutral loop puts every render tick inside beatoraja's
        // 17 ms reaction window. Keep reactions visible for a full second.
        chp.write("#CharBMP\tatlas.png\n#Size\t10\t10\n#Anime\t500\n"
                  "#Frame\t01\t8\n"
                  "#01\t0\t0\t10\t10\n#02\t10\t0\t10\t10\n"
                  "#Patern\t01\t0102\n#Pattern\t06\t0201\n"
                  "#Pattern\t07\t0102\n#Pattern\t10\t0102\n"
                  "#Pattern\t14\t0102\n#Pattern\t17\t0102\n");
        chp.close();
        skin.write(
          "#DST_PM_CHARA_1P,420,100,60,60,1,0,test.chp\n"
          "#DST_PM_CHARA_2P,500,100,60,60,1,0,test.chp\n"
          "#DST_PM_CHARA_ANIMATION,420,200,60,60,1,9,909,0,0,0,0,test.chp\n"
          "#SRC_PM_CHARA_IMAGE,1,0,test.chp\n"
          "#DST_PM_CHARA_IMAGE,0,0,500,200,60,60,0,255,255,255,255,1,0,0,0\n");
        for (int region = 1; region <= 3; ++region) {
            skin.write(
              QString("#SRC_NOWJUDGE_%1P,5,0,0,0,10,10,1,1,0,%2,1\n"
                      "#DST_NOWJUDGE_%1P,5,0,30,200,10,10,0,255,255,255,255,1,"
                      "0,0,0,-1,%2\n"
                      "#SRC_NOWCOMBO_%1P,5,0,0,0,100,10,10,1,0,%3,0,1,7\n"
                      "#DST_NOWCOMBO_%1P,5,0,0,10,10,10,0,255,255,255,255,1,0,"
                      "0,0,-1,%3\n")
                .arg(region)
                .arg(region == 3 ? 247 : 45 + region)
                .arg(445 + region)
                .toUtf8());
        }
        for (int lane = 1; lane <= 9; ++lane) {
            skin.write(QString("#SRC_NOTE,%1,0,0,0,10,10,1,1,0,0\n#DST_NOTE,%1,"
                               "0,%2,400,30,10,0,255,255,255,255,1,0,0,0\n")
                         .arg(lane)
                         .arg(lane * 30)
                         .toUtf8());
        }
    } else {
        skin.write(
          "#INFORMATION,0,Test,Test\n#LOADEND,1\n#PLAYSTART,1\n"
          "#IMAGE,atlas.png\n"
          "#SRC_NUMBER,0,0,0,0,100,10,10,1,0,0,101,0,4\n"
          "#DST_NUMBER,0,0,0,0,10,10,0,255,255,255,255,1,0,0,0\n"
          "#SRC_NUMBER,1,0,0,0,100,10,10,1,0,0,105,0,4\n"
          "#DST_NUMBER,1,0,0,20,10,10,0,255,255,255,255,1,0,0,0\n"
          "#SRC_NUMBER,2,0,0,0,100,10,10,1,0,0,107,0,4\n"
          "#DST_NUMBER,2,0,0,30,10,10,0,255,255,255,255,1,0,0,0\n"
          "#SRC_NUMBER,3,0,0,0,100,10,10,1,0,0,421,0,3\n"
          "#DST_NUMBER,3,0,0,50,10,10,0,255,255,255,255,1,0,0,0\n"
          "#SRC_NUMBER,4,0,0,0,100,10,10,1,0,0,422,0,3\n"
          "#DST_NUMBER,4,0,0,60,10,10,0,255,255,255,255,1,0,0,0\n"
          "#SRC_GROOVEGAUGE,0,0,0,0,40,10,4,1,0,0,1,0\n"
          "#DST_GROOVEGAUGE,0,0,0,40,1,10,0,255,255,255,255,1,0,0,0\n"
          "#SRC_IMAGE,0,0,0,0,10,10,1,1,0,0\n"
          "#DST_IMAGE,0,0,50,0,10,10,0,255,255,255,255,1,0,0,0,0,51\n"
          "#SRC_IMAGE,1,0,0,0,10,10,1,1,0,0\n"
          "#DST_IMAGE,1,0,60,0,10,10,0,255,255,255,255,1,0,0,0,0,71\n"
          "#SRC_IMAGE,2,0,0,0,10,10,1,1,0,0\n"
          "#DST_IMAGE,2,0,70,0,10,10,0,255,255,255,255,1,0,0,0,0,72\n"
          "#SRC_IMAGE,3,0,0,0,10,10,1,1,0,0\n"
          "#DST_IMAGE,3,0,80,0,10,10,0,255,255,255,255,1,0,0,0,0,73\n"
          "#SRC_IMAGE,4,0,0,0,10,10,1,1,0,0\n"
          "#DST_IMAGE,4,0,90,0,10,10,0,255,255,255,255,1,0,0,0,0,0,274,275\n");
    }
    skin.close();
    QImage atlas(100, 10, QImage::Format_RGBA8888);
    atlas.fill(Qt::white);
    atlas.setPixelColor(99, 9, Qt::magenta);
    REQUIRE(atlas.save(directory.filePath("atlas.png")));
    QStringList warnings;
    QObject::connect(
      &engine, &QQmlEngine::warnings, [&](const QList<QQmlError>& errors) {
          for (const auto& error : errors) {
              warnings.append(error.toString());
          }
      });
    QQmlComponent component(&engine);
    component.setData(R"(
import QtQuick
import QtQuick.Controls.Basic
import RhythmGameQml
import RhythmGameQml.Lr2
Item {
    id: host
    required property GameplayContext gameplay
    property alias currentScreen: stack.currentItem
    function returnToPreviousScreen() { return false; }
    StackView {
        id: stack
        anchors.fill: parent
    }
    Component {
        id: screen
        // Load the configured CSV during completion, as the game does.
        Lr2GameplayScreen { gameplay: host.gameplay }
    }
    Component.onCompleted: {
        const item = screen.createObject(stack, {enabled: false, visible: false});
        stack.pushItem(item, {}, StackView.Immediate);
        item.enabled = true;
        item.visible = true;
    }
})",
                      QUrl());
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    std::unique_ptr<QObject> host(component.beginCreate(engine.rootContext()));
    REQUIRE(host);
    engine.rootContext()->setContextProperty("globalRoot", host.get());
    component.setInitialProperties(
      host.get(), { { "gameplay", QVariant::fromValue(gameplay.get()) } });
    component.completeCreate();
    auto* item = qobject_cast<QQuickItem*>(host.get());
    REQUIRE(item);
    QQuickWindow window;
    window.resize(640, 480);
    item->setSize(window.size());
    item->setParentItem(window.contentItem());
    window.show();
    settings.attachFrameRateLimiter(&window);
    settings.setContinuousRendering(true);
    const auto started = QTest::qWaitFor(
      [&] { return chart->getStatus() == gameplay::ChartRunner::Running; },
      15000);
    INFO(warnings.join('\n').toStdString());
    REQUIRE(started);
    engine.collectGarbage();
    if (!autoplay) {
        REQUIRE(QTest::qWaitFor(
          [&] {
              return chart->currentOffsetFromStart() >=
                     std::chrono::milliseconds(950);
          },
          3000));
        const auto now =
          std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch() -
            chart->currentOffsetFromStart() + std::chrono::seconds(1))
            .count();
        if (popn) {
            for (auto key : { input::BmsKey::Col21, input::BmsKey::Col22 }) {
                input.buttonPressed(key, now);
                input.buttonReleased(key, now + 1);
            }
        } else {
            input.buttonPressed(input::BmsKey::Col11, now);
            input.buttonReleased(input::BmsKey::Col11, now + 1);
        }
    }
    if (popn) {
        REQUIRE(QTest::qWaitFor([&] { return score->getPoints() == 4; }, 3000));
        CHECK(score->getMaxCombo() == 2);
        CHECK(score->getGauges().front()->getGauge() == 120);
        auto* screen = host->property("currentScreen").value<QObject*>();
        REQUIRE(screen);
        auto eval = [&](const QString& expr) {
            QQmlExpression expression(qmlContext(screen), screen, expr);
            auto value = expression.evaluate();
            INFO(expression.error().toString().toStdString());
            REQUIRE_FALSE(expression.hasError());
            return value.toInt();
        };
        // LR2 STANDARD's wide layouts also declare an unused scratch lane.
        CHECK(eval("gameplayEngineColumnForLr2Lane(0)") == -1);
        CHECK(eval("gameplayKeyOnTimerForKey(8)") == 108);
        const auto advanceFrame = [&] {
            eval("skinClockRef.advancePreciseFrame(skinClockNowMs + 16)");
        };
        if (external.isEmpty()) {
            // Advance one neutral cycle after the hits, before polling the UI.
            REQUIRE(eval("skinModelRef.pomyuCycles[0]") == 16);
            REQUIRE(eval("skinModelRef.pomyuCycles[5]") == 16);
            advanceFrame();
            CHECK(eval("skinTimerStateRef.gameplayTimerFireTime(901) >= 0"));
            CHECK(eval("skinTimerStateRef.gameplayTimerFireTime(907) >= 0"));
        }
        const bool ec = external.endsWith("/P-Play/play_9.lr2skin");
        if (lightPop || external.isEmpty()) {
            REQUIRE(QTest::qWaitFor(
              [&] { return eval("runtimeActiveOptions.includes(200)"); }, 200));
            auto children = qobject_cast<QQuickItem*>(screen)->childItems();
            int activePanels = 0;
            for (int i = 0; i < children.size(); ++i) {
                auto* child = children.at(i);
                children.append(child->childItems());
                auto* sink = child->property("baseSink").value<QVideoSink*>();
                if ((sink == nullptr) ||
                    !child->property("hasRenderableState").toBool()) {
                    continue;
                }
                ++activePanels;
                CHECK(sink->videoFrame().isValid());
            }
            CHECK(activePanels == (lightPop && !autoplay ? 4 : 2));
        }
        if (external.isEmpty() || !character.isEmpty()) {
            CHECK(eval("skinModelRef.pomyuCycles.length") == 8);
            CHECK(eval("skinModelRef.pomyuCycles[0]") > 1);
            CHECK(eval("skinModelRef.pomyuCycles[5]") > 1);
            CHECK(eval("skinTimerStateRef.gameplayTimerFireTime(909) >= 0"));
            auto visibleLayers = [&] {
                auto children = qobject_cast<QQuickItem*>(screen)->childItems();
                int count = 0;
                for (int i = 0; i < children.size(); ++i) {
                    auto* child = children.at(i);
                    children.append(child->childItems());
                    if (child->isVisible() && child->width() > 0 &&
                        child->property("placement").isValid() &&
                        child->property("frameIndex").isValid()) {
                        ++count;
                    }
                }
                return count;
            };
            CHECK(QTest::qWaitFor([&] { return visibleLayers() >= 2; }, 200));
        }
        const int regions = eval("skinModelRef.judgeRegions");
        if (external.isEmpty() || ec || external.endsWith("/play9.json")) {
            CHECK(regions == 3);
        }
        for (int lane = 1; lane <= 9; ++lane) {
            const int column = lane <= 7 ? lane - 1 : lane;
            CAPTURE(lane, column);
            CHECK(
              eval(QString("skinModelRef.noteDsts[%1].length > 0").arg(lane)));
            CHECK(
              eval(QString("gameplayEngineColumnForLr2Lane(%1)").arg(lane)) ==
              column);
            CHECK(eval(QString("gameplayHitDisplaySide(1,%1)").arg(column)) ==
                  (regions == 3 ? (lane - 1) / 3 + 1 : 1));
        }
        if (regions == 3) {
            CHECK(eval("gameplayJudgeCombo3") == 2);
            CHECK(eval("gameplayLastJudgement3") == 5);
            CHECK(eval("gameplayJudgeSkinTime3 >= 0"));
            CHECK(eval("gameplayJudgeCombo1") == 0);
            CHECK(eval("gameplayJudgeCombo2") == 0);
            CHECK(
              eval("(() => { const t = {}; addGameplayTimers(t); "
                   "return t[247] >= 0 && t[448] >= 0 && !(446 in t); })()"));
            if (ec || external.endsWith("/play9.json")) {
                const auto hasRightCombo = [&] {
                    auto children =
                      qobject_cast<QQuickItem*>(screen)->childItems();
                    for (int i = 0; i < children.size(); ++i) {
                        auto* child = children.at(i);
                        children.append(child->childItems());
                        if (child->property("nowComboSide").toInt() == 3 &&
                            !child->property("hiddenByNowCombo").toBool() &&
                            child->property("currentNumberValue").toInt() ==
                              2 &&
                            child->isVisible()) {
                            return true;
                        }
                    }
                    return false;
                };
                CHECK(QTest::qWaitFor(hasRightCombo, 250));
            }
            // A separate centre hit moves only the combo, leaving the
            // independent right-hand judgement and timing intact.
            eval("updateGameplayHitTimers(2,1,4,-1,0,false,4,-20000000)");
            CHECK(eval("gameplayJudgeCombo2") == 2);
            CHECK(eval("gameplayJudgeCombo3") == 0);
            CHECK(eval("gameplayLastJudgement3") == 5);
            CHECK(eval("gameplayLastJudgeTiming2") == 20);
            CHECK(
              eval("(() => { const t = {}; addGameplayTimers(t); "
                   "return t[247] >= 0 && t[447] >= 0 && !(448 in t); })()"));
        }
        if (external.endsWith("/beatoraja-default/play9.json")) {
            CHECK(eval("skinModelRef.noteExpansionWidth") == 115);
            CHECK(eval("skinModelRef.noteExpansionHeight") == 112);
            CHECK(eval("skinModelRef.missedNoteY") == 636);
            CHECK(eval("resolveGameplayNumberValue({num:71})") == 4);
            CHECK(eval("resolveGameplayNumberValue({num:107})") == 120);
        }
        if (ec) {
            CHECK(eval("gameplayNowJudgeSourceMatches(3,6)"));
            CHECK_FALSE(eval("gameplayNowJudgeSourceMatches(3,5)"));
            CHECK(eval("skinModelRef.finishMargin") ==
                  (character.isEmpty() ? 0 : 5000));
            CHECK(eval("skinModelRef.judgeTimer") == 2);
            CHECK(eval("skinModelRef.noteExpansionWidth") == 115);
            CHECK(eval("skinModelRef.noteExpansionHeight") == 112);
            eval("updateGameplayHitTimers(3,1,9,-1,0,false,4,30000000)");
            eval("refreshGameplayRuntimeActiveOptions()");
            CHECK(eval("runtimeActiveOptions.includes(1262)"));
            CHECK(eval("runtimeActiveOptions.includes(1363)"));
            CHECK_FALSE(eval("runtimeActiveOptions.includes(1243)"));
        }
        CHECK(eval("gameplayLr2LaneForHitTimer(59)") == 9);
        CHECK(eval("gameplayLr2LaneForLongNoteTimer(78)") == 8);
        CHECK(eval("gameplayParseKeymodeOption(9,165)") == 169);
        if (external.isEmpty() || external.endsWith("/default/play9.json") ||
            external.endsWith("/beatoraja-default/play9.json")) {
            auto children = qobject_cast<QQuickItem*>(screen)->childItems();
            QQuickItem* gauge = nullptr;
            QQuickItem* tip = nullptr;
            for (int i = 0; i < children.size(); ++i) {
                auto* child = children.at(i);
                children.append(child->childItems());
                if (child->property("tipAlpha").isValid()) {
                    gauge = child;
                }
                if (child->property("nodeIndex").isValid() &&
                    child->property("overlay").toBool()) {
                    tip = child;
                }
            }
            REQUIRE(gauge);
            REQUIRE(tip);
            CHECK(gauge->property("segments").toInt() == 24);
            CHECK(gauge->property("animationCycle").toInt() == 1500);
            CHECK(tip->property("index").toInt() == 23);
            CHECK(tip->property("nodeIndex").toInt() ==
                  (external.isEmpty() ? 4 : 8));
            CHECK(tip->width() > 0);
            CHECK(tip->property("hasRenderableTexture").toBool());
            const auto alpha = tip->parentItem()->opacity();
            advanceFrame();
            CHECK(tip->parentItem()->opacity() != alpha);
        }
        if (!autoplay) {
            const auto tapAt = [&](int ms) {
                using namespace std::chrono;
                REQUIRE(QTest::qWaitFor(
                  [&] {
                      return chart->currentOffsetFromStart() >=
                             milliseconds(ms - 30);
                  },
                  2000));
                auto time =
                  duration_cast<milliseconds>(
                    steady_clock::now().time_since_epoch() -
                    chart->currentOffsetFromStart() + milliseconds(ms))
                    .count();
                input.buttonPressed(input::BmsKey::Col11, time);
                input.buttonReleased(input::BmsKey::Col11, time + 1);
            };
            tapAt(1600);
            REQUIRE(QTest::qWaitFor([&] { return score->getCombo() == 0; }));
            CHECK(score->getGauges().front()->getGauge() == 114);
            tapAt(2000);
            REQUIRE(QTest::qWaitFor([&] { return score->getPoints() == 6; }));
            CHECK(score->getCombo() == 1);
            CHECK(eval("gameplayJudgeCombo1") == 1);
            CHECK(eval("gameplayJudgeCombo2") == 0);
            CHECK(eval("gameplayJudgeCombo3") == 0);
            CHECK(score->getResult()->getClearType() == "NORMAL");
        }
        if (ec && !character.isEmpty() && autoplay) {
            eval("scheduleGameplayFinishedTransition()");
            CHECK(eval("skinTimerStateRef.gameplayTimerFireTime(908) >= 0"));
            CHECK(eval("skinTimerStateRef.gameplayTimerFireTime(909) < 0"));
            CHECK(eval("skinTimerStateRef.gameplayTimerFireTime(900) < 0"));
            CHECK(eval("skinTimerStateRef.gameplayTimerFireTime(905) < 0"));
            eval("cancelGameplayFinishedTransition()");
        }
        for (auto size : { QSize(1280, 720), QSize(800, 600) }) {
            window.resize(size);
            item->setSize(size);
            QCoreApplication::processEvents();
        }
        INFO(warnings.join('\n').toStdString());
        CHECK(warnings.isEmpty());
        return;
    }
    // Both opening notes must be judged, including the manual player's miss.
    REQUIRE(QTest::qWaitFor([&] { return score->getMaxPointsNow() == 4; }));
    INFO(warnings.join('\n').toStdString());
    CHECK(chart->getPlayer1()->getElapsed() > 0);
    CHECK(score->getPoints() > 0);
    CHECK(score->getMaxCombo() > 0);
    CHECK(score->judgementCount(static_cast<int>(gameplay::Judgement::Poor)) ==
          (autoplay ? 0 : 1));
    auto* currentScreen = host->property("currentScreen").value<QObject*>();
    REQUIRE(currentScreen);
    const auto laneCoverOptions = [currentScreen] {
        return currentScreen->property("runtimeActiveOptions")
          .value<QList<int>>();
    };
    auto* generalVars = profile->getVars()->getGeneralVars();
    generalVars->setLaneCoverOn(true);
    REQUIRE(QTest::qWaitFor([&] { return laneCoverOptions().contains(274); }));
    CHECK_FALSE(laneCoverOptions().contains(275));
    generalVars->setLaneCoverRatio(0.25);
    const auto duration = generalVars->getNoteScreenTimeMillis();
    input.buttonPressed(input::BmsKey::Start1, 3000);
    input.col1sDownTicked(1, input::InputTranslator::AnalogScratchTick);
    input.buttonReleased(input::BmsKey::Start1, 3001);
    CHECK(generalVars->getLaneCoverRatio() == Catch::Approx(0.2505));
    CHECK(generalVars->getNoteScreenTimeMillis() == duration);
    input.buttonPressed(input::BmsKey::Select1, 4000);
    input.col1sDownTicked(1, input::InputTranslator::AnalogScratchTick);
    input.buttonReleased(input::BmsKey::Select1, 4001);
    CHECK(generalVars->getLaneCoverRatio() == Catch::Approx(0.2505));
    CHECK(generalVars->getNoteScreenTimeMillis() ==
          Catch::Approx(duration * 1.001));
    generalVars->setLaneCoverOn(false);
    REQUIRE(QTest::qWaitFor([&] { return !laneCoverOptions().contains(274); }));

    generalVars->setLiftRatio(0.37);
    generalVars->setLiftOn(true);
    auto children = qobject_cast<QQuickItem*>(currentScreen)->childItems();
    for (qsizetype i = 0; i < children.size(); ++i) {
        children.append(children.at(i)->childItems());
    }
    auto checkedScore = false;
    auto checkedCombo = false;
    auto checkedGauge = false;
    auto checkedGaugeNumber = false;
    auto checkedRuntimeState = false;
    bool checkedGaugeDecimals = false;
    bool checkedTotalJudgments = false;
    const auto gauge = currentScreen->property("gameplayFrameStateRef")
                         .value<QObject*>()
                         ->property("gaugeValue1")
                         .toDouble();
    for (auto* child : children) {
        if (child->property("elementIndex").isValid()) {
            checkedRuntimeState = true;
            CHECK(
              child->property("elementActiveOptionsState").value<QObject*>());
            CHECK(child->property("elementTimerState").value<QObject*>());
            CHECK(child->property("elementNumberState").value<QObject*>());
        }
        const auto numberId = child->property("numberId");
        if (numberId.isValid() && numberId.toInt() == 101) {
            checkedScore = true;
            CHECK(child->property("value").toDouble() == score->getPoints());
        }
        if (numberId.isValid() && numberId.toInt() == 105) {
            checkedCombo = true;
            CHECK(child->property("value").toInt() == score->getMaxCombo());
        }
        if (numberId.isValid() && numberId.toInt() == 107) {
            checkedGaugeNumber = true;
            CHECK(child->property("value").toDouble() == std::floor(gauge));
        }
        if (numberId.toInt() == 421) {
            checkedGaugeDecimals = true;
            CHECK(child->property("value").toInt() ==
                  static_cast<int>(std::floor(gauge * 100)) % 100);
        }
        if (numberId.toInt() == 422) {
            checkedTotalJudgments = true;
            CHECK(child->property("value").toInt() == 2);
        }
        const auto gaugeValue = child->property("gaugeValue");
        if (gaugeValue.isValid()) {
            checkedGauge = true;
            CHECK(gaugeValue.toDouble() == gauge);
        }
    }
    CHECK(checkedScore);
    CHECK(checkedCombo);
    CHECK(checkedGauge);
    CHECK(checkedGaugeNumber);
    CHECK(checkedGaugeDecimals);
    CHECK(checkedTotalJudgments);
    CHECK(checkedRuntimeState);

    QObject* hitBomb = nullptr;
    QObject* longNoteBomb = nullptr;
    QObject* earlyBadBomb = nullptr;
    QObject* lateBadBomb = nullptr;
    for (auto* child : children) {
        const auto timer = child->property("dstTimer");
        if (timer.isValid() && timer.toInt() == 51) {
            hitBomb = child;
        }
        if (timer.isValid() && timer.toInt() == 71) {
            longNoteBomb = child;
        }
        if (timer.isValid() && timer.toInt() == 72) {
            earlyBadBomb = child;
        }
        if (timer.isValid() && timer.toInt() == 73) {
            lateBadBomb = child;
        }
    }
    REQUIRE(hitBomb);
    REQUIRE(longNoteBomb);
    REQUIRE(earlyBadBomb);
    REQUIRE(lateBadBomb);
    auto* column = chart->getPlayer1()->getState()->getColumnStates().at(0);
    auto* earlyBadColumn =
      chart->getPlayer1()->getState()->getColumnStates().at(1);
    auto* lateBadColumn =
      chart->getPlayer1()->getState()->getColumnStates().at(2);
    const auto inputTime = [&](std::chrono::milliseconds offset) {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                 std::chrono::steady_clock::now().time_since_epoch() -
                 chart->currentOffsetFromStart() + offset)
          .count();
    };
    // Timer notifications are batched until the next event-loop turn.
    const auto timersCommitted = [&] {
        return !currentScreen->property("gameplayTimerRevisionPending")
                  .toBool();
    };
    CHECK_FALSE(column->isHoldingLongNote());
    CHECK(longNoteBomb->property("dstTimerFire").toInt() < 0);
    if (!autoplay) {
        // An early press names the upcoming LN but does not hit its head.
        const auto previousHitTimer = hitBomb->property("dstTimerFire").toInt();
        const auto earlyPress = inputTime(std::chrono::milliseconds(3300));
        input.buttonPressed(input::BmsKey::Col11, earlyPress);
        REQUIRE(QTest::qWaitFor([&] {
            return score->judgementCount(
                     static_cast<int>(gameplay::Judgement::EmptyPoor)) == 1;
        }));
        REQUIRE(QTest::qWaitFor(timersCommitted));
        CHECK_FALSE(column->isHoldingLongNote());
        CHECK_FALSE(
          column->data(column->index(1), gameplay::ColumnState::NoteHitRole)
            .toBool());
        CHECK(hitBomb->property("dstTimerFire").toInt() == previousHitTimer);
        CHECK(longNoteBomb->property("dstTimerFire").toInt() < 0);
        input.buttonReleased(input::BmsKey::Col11, earlyPress + 1);
        REQUIRE(QTest::qWaitFor([&] { return !column->isPressed(); }));
        REQUIRE(QTest::qWaitFor(timersCommitted));
        CHECK_FALSE(column->isHoldingLongNote());
        CHECK(longNoteBomb->property("dstTimerFire").toInt() < 0);
        CHECK(hitBomb->property("dstTimerFire").toInt() == previousHitTimer);

        // Early BAD consumes both ends immediately, without a lasting hold.
        input.buttonPressed(input::BmsKey::Col12,
                            inputTime(std::chrono::milliseconds(3850)));
        REQUIRE(QTest::qWaitFor([&] {
            return score->judgementCount(
                     static_cast<int>(gameplay::Judgement::Bad)) == 1;
        }));
        REQUIRE(QTest::qWaitFor(timersCommitted));
        CHECK_FALSE(earlyBadColumn->isHoldingLongNote());
        CHECK_FALSE(earlyBadColumn
                      ->data(earlyBadColumn->index(0),
                             gameplay::ColumnState::HeldLongNoteRole)
                      .toBool());
        CHECK(earlyBadBomb->property("dstTimerFire").toInt() < 0);
        input.buttonReleased(input::BmsKey::Col12,
                             inputTime(std::chrono::milliseconds(3851)));

        REQUIRE(QTest::qWaitFor([&] {
            return chart->currentOffsetFromStart() >=
                   std::chrono::milliseconds(3950);
        }));
        input.buttonPressed(input::BmsKey::Col11,
                            inputTime(std::chrono::seconds(4)));
    }
    REQUIRE(QTest::qWaitFor([&] { return column->isHoldingLongNote(); }));
    REQUIRE(QTest::qWaitFor(
      [&] { return longNoteBomb->property("dstTimerFire").toInt() >= 0; }));
    if (!autoplay) {
        // Late BAD cannot start the third LN. It is missed normally afterwards.
        input.buttonPressed(input::BmsKey::Col13,
                            inputTime(std::chrono::milliseconds(4150)));
        REQUIRE(QTest::qWaitFor([&] { return lateBadColumn->isPressed(); }));
        REQUIRE(QTest::qWaitFor(timersCommitted));
        CHECK_FALSE(lateBadColumn->isHoldingLongNote());
        CHECK(lateBadBomb->property("dstTimerFire").toInt() < 0);
        CHECK(score->judgementCount(
                static_cast<int>(gameplay::Judgement::Bad)) == 1);
        input.buttonReleased(input::BmsKey::Col13,
                             inputTime(std::chrono::milliseconds(4151)));
        input.buttonReleased(input::BmsKey::Col11,
                             inputTime(std::chrono::milliseconds(4200)));
    }
    REQUIRE(QTest::qWaitFor([&] { return !column->isHoldingLongNote(); }));
    REQUIRE(QTest::qWaitFor(
      [&] { return longNoteBomb->property("dstTimerFire").toInt() < 0; }));
    CHECK_FALSE(
      column->data(column->index(1), gameplay::ColumnState::HeldLongNoteRole)
        .toBool());
    if (!autoplay) {
        REQUIRE(QTest::qWaitFor([&] {
            return score->judgementCount(
                     static_cast<int>(gameplay::Judgement::Poor)) == 2;
        }));
        CHECK(score->judgementCount(
                static_cast<int>(gameplay::Judgement::Bad)) == 2);
        CHECK_FALSE(lateBadColumn->isHoldingLongNote());
        CHECK(lateBadBomb->property("dstTimerFire").toInt() < 0);

        // The open model follows both in-game and external option changes.
        auto* model = currentScreen->findChild<themes::lr2::Lr2SkinModel*>();
        REQUIRE(model);
        REQUIRE(model->settingValues().value("testOption").toBool());
        const auto key = currentScreen->property("screenKey").toString();
        profiles::writeJsonConfig(
          profile->getPath().parent_path() / "Default-vars.json",
          { { key, QJsonObject{ { "testOption", false } } } });
        REQUIRE(QTest::qWaitFor(
          [&] { return model->settingValues().value("testOption") == false; },
          4000));
        auto* options = profile->getVars()
                          ->getThemeVars()
                          ->value(key)
                          .value<QQmlPropertyMap*>()
                          ->value("Default")
                          .value<QQmlPropertyMap*>();
        REQUIRE(options);
        options->insert("testOption", true);
        CHECK(model->settingValues().value("testOption").toBool());
    }
}

TEST_CASE(
  "Legacy gameplay controls follow hits and misses after loading the skin",
  "[qml][LegacyGameplay]")
{
    checkLegacyGameplay(GENERATE(false, true), false);
}

TEST_CASE(
  "Nine-button gameplay routes the two rightmost keys and timers to player one",
  "[qml][LegacyGameplay][pms]")
{
    checkLegacyGameplay(GENERATE(false, true), true);
}
