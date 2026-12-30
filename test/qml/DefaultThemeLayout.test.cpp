#include "Rg.h"
#include "gameplay/ChartFactory.h"
#include "gameplay/rules/GaugeFactory.h"
#include "providers/IniImageProvider.h"
#include "app/Languages.h"
#include "gameplay/rules/Lr2Gauge.h"
#include "gameplay/rules/Lr2TimingWindows.h"
#include "InputAttached.h"
#include "db/DefineDb.h"
#include "support/QStringToPath.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <QDir>
#include <QFile>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>

namespace {
class EmptyImageProvider : public QQuickImageProvider
{
  public:
    EmptyImageProvider()
      : QQuickImageProvider(Image)
    {
    }

    QImage requestImage(const QString&, QSize* size, const QSize&) override
    {
        QImage image(1, 1, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        *size = image.size();
        return image;
    }
};
} // namespace

TEST_CASE("Default shared helpers resolve judgements without caller imports",
          "[qml][DefaultTheme]")
{
    QQmlEngine engine;
    QQmlComponent sample(&engine);
    sample.setData(
      R"(
import QtQml
import "helpers.js" as Helpers
QtObject {
    readonly property int buckets: Helpers.getEarlyLate(null).early.length
    readonly property int misses: Helpers.getBestStats([
        { maxCombo: 3, judgementCounts: [1, 2, 4, 8, 16, 32] }
    ]).missCount
}
)",
      QUrl::fromLocalFile(QString::fromUtf8(RHYTHMGAME_SOURCE_DIR) +
                          "/share/RhythmGame/themes/Default/"
                          "scripts/common/HelperTest.qml"));
    INFO(sample.errorString().toStdString());
    REQUIRE(sample.isReady());
    auto item = std::unique_ptr<QObject>{ sample.create() };
    REQUIRE(item);
    CHECK(item->property("buckets").toInt() ==
          static_cast<int>(gameplay::Judgement::Perfect) + 1);
    CHECK(item->property("misses").toInt() == 7);
}

TEST_CASE("Default sprite sheets crop only the requested INI frames",
          "[qml][DefaultTheme][ini]")
{
    QTemporaryDir directory;
    const auto path = directory.filePath("sheet.png");
    QImage image(4, 2, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    image.setPixelColor(2, 0, Qt::red);
    REQUIRE(image.save(path));
    QFile ini(directory.filePath("folder.ini"));
    REQUIRE(ini.open(QIODevice::WriteOnly));
    ini.write("[General]\nleft=@Rect(0 0 2 2)\nright=@Rect(2 0 2 2)\n"
              "[Animation]\ncycle=100\n");
    ini.close();

    qml::providers::IniImageProvider provider;
    QSize size;
    const auto right = provider.requestPixmap(path + "/right", &size, {});
    REQUIRE(size == QSize(2, 2));
    REQUIRE_FALSE(right.isNull());
    CHECK(right.toImage().pixelColor(0, 0) == QColor(Qt::red));
    const auto left =
      provider.requestPixmap(path + "/left", &size, QSize(4, 4));
    CHECK(size == QSize(2, 2));
    REQUIRE(left.size() == QSize(4, 4));
    CHECK(left.toImage().pixelColor(0, 0).alpha() == 0);
    CHECK(provider.requestPixmap(path + "/missing", nullptr, {}).isNull());
}

TEST_CASE("Default density graph keeps the peak stack in a narrow column",
          "[qml][DefaultTheme][density]")
{
    QQmlEngine engine;
    QQmlComponent graph(
      &engine,
      QUrl::fromLocalFile(QString::fromUtf8(RHYTHMGAME_SOURCE_DIR) +
                          "/share/RhythmGame/themes/Default/scripts/common/"
                          "DensityGraphContent.qml"));
    INFO(graph.errorString().toStdString());
    REQUIRE(graph.isReady());
    // Four seconds share each pixel. Only the third second has notes.
    QVariantList histogram;
    for (const int notes : { 4, 3, 2, 6 }) {
        QVariantList series(400, 0);
        series[98] = notes;
        histogram.append(QVariant(series));
    }
    QQuickWindow window;
    window.resize(102, 60);
    std::unique_ptr<QObject> object(
      graph.createWithInitialProperties({ { "histogramData", histogram },
                                          { "bpms", QVariantList{} },
                                          { "length", 400 },
                                          { "mainBpm", 120 },
                                          { "minBpm", 120 },
                                          { "maxBpm", 120 },
                                          { "gapsEnabled", true },
                                          { "bpmConnectorOpacity", 0.4 } }));
    auto* item = qobject_cast<QQuickItem*>(object.get());
    REQUIRE(item);
    item->setParentItem(window.contentItem());
    item->setSize(window.size());
    window.show();
    const auto grab = item->grabToImage();
    REQUIRE(grab);
    REQUIRE(QTest::qWaitFor([&] { return !grab->image().isNull(); }));
    const auto image = grab->image();
    const auto color = [&](int y) {
        return image.pixelColor(qRound(25 * image.devicePixelRatio()),
                                qRound(y * image.devicePixelRatio()));
    };
    CHECK(color(8) == QColor("#CCCCCC"));
    CHECK(color(20) == QColor("#4444FF"));
    CHECK(color(30) == QColor("#FF4444"));
    CHECK(color(48) == QColor("#3BDC3B"));
}

TEST_CASE("Default gameplay resizing preserves saved settings",
          "[qml][DefaultTheme]")
{
    // Use the same customizable controls style as the application.
    const auto previousStyle = qgetenv("QT_QUICK_CONTROLS_STYLE");
    qputenv("QT_QUICK_CONTROLS_STYLE", "FluentWinUI3");
    const auto restoreStyle = qScopeGuard([&] {
        if (previousStyle.isNull()) {
            qunsetenv("QT_QUICK_CONTROLS_STYLE");
        } else {
            qputenv("QT_QUICK_CONTROLS_STYLE", previousStyle);
        }
    });
    const bool popn = GENERATE(false, true);
    const QString key = popn ? "k9" : "k7";
    QTemporaryDir directory;
    const auto root = support::qStringToPath(directory.path());
    const auto themePath = QString::fromUtf8(RHYTHMGAME_SOURCE_DIR) +
                           "/share/RhythmGame/themes/Default";
    const auto settingsPath = themePath + "/settings/" + key + ".json";
    const themes::ThemeFamily theme(
      themePath,
      { { key,
          themes::Screen{
            QUrl::fromLocalFile(themePath + "/scripts/gameplay/Gameplay.qml"),
            QUrl::fromLocalFile(settingsPath),
            themes::ThemeSettings::fromFile(
              support::qStringToPath(themePath),
              support::qStringToPath(settingsPath)),
            {} } } },
      {});
    db::SqliteCppDb database(root / "songs.sqlite");
    db::defineDb(database);
    input::InputTranslator input(&database);
    QNetworkAccessManager network;
    audio::AudioEngine audio;
    library::SongAssetStore assets;
    profiles::Profile profile(root / "songs.sqlite",
                              root / "profile.sqlite",
                              { { "Default", theme } },
                              {},
                              &network,
                              &assets);
    auto* screenSettings =
      profile.getVars()->getThemeVars()->value(key).value<QQmlPropertyMap*>();
    REQUIRE(screenSettings);
    auto* settings = screenSettings->value("Default").value<QQmlPropertyMap*>();
    REQUIRE(settings);
    const auto snapshot = [&] {
        QVariantMap values;
        for (const auto& itemKey : settings->keys()) {
            values.insert(itemKey, settings->value(itemKey));
        }
        return values;
    };
    const auto initial = snapshot();

    gameplay::ChartFactory factory(&audio, &input, &assets);
    auto components = charts::ChartDataFactory{}.loadChartData(
      "#TITLE Layout\n#BPM 120\n#01011:01\n",
      root / (popn ? "chart.pms" : "chart.bms"),
      [](auto) { return 1; });
    gameplay::ChartFactory::PlayerSpecificData player{
        .profile = &profile,
        .gauges =
          popn ? gameplay::rules::selectGauges(
                   &profile, gameplay::rules::Lr2Gauge::getPopnGauges(260, 1))
               : gameplay::rules::GaugeFactory{}.getStandardGauges(
                   &profile, 200, 1),
        .hitRules =
          gameplay::rules::HitRules{
            gameplay::rules::lr2_timing_windows::judgeNormal(),
            [](std::chrono::nanoseconds, gameplay::Judgement) { return 2.0; } },
        .replayedScore = nullptr,
        .noteOrderAlgorithm = profiles::NoteOrderAlgorithm::Normal,
        .noteOrderAlgorithmP2 = profiles::NoteOrderAlgorithm::Normal,
        .randomSeed = 0
    };
    auto runner = factory.createChart(
      std::move(components), std::move(player), std::nullopt, 2.0);

    QQmlEngine engine;
    engine.addImageProvider("test", new EmptyImageProvider);
    engine.addImageProvider("ini", new qml::providers::IniImageProvider);
    app::Languages languages({}, &engine);
    platform::FileQuery fileQuery;
    qml::Rg rg{ nullptr,    &input,     nullptr, nullptr, nullptr, nullptr,
                &fileQuery, nullptr,    nullptr, nullptr, nullptr, nullptr,
                nullptr,    &languages, &audio,  nullptr, &assets };
    auto* previousRg = qml::Rg::instance;
    auto* previousInput = qml::InputAttached::inputSignalProvider;
    qml::Rg::instance = &rg;
    qml::InputAttached::inputSignalProvider = &input;
    const auto restore = qScopeGuard([&] {
        qml::Rg::instance = previousRg;
        qml::InputAttached::inputSignalProvider = previousInput;
    });
    QStringList warnings;
    QObject::connect(
      &engine, &QQmlEngine::warnings, [&](const QList<QQmlError>& errors) {
          for (const auto& error : errors) {
              warnings.append(error.toString());
          }
      });
    QQmlComponent component(&engine);
    component.setData(
      R"(
import QtQuick
import RhythmGameQml
import "." as Gameplay
Item {
    id: root
    required property Player player
    required property ChartData chartData
    property string screen: player.score.keymode === 9 ? "k9" : "k7"
    property string themeName: "Default"
    property string imagesUrl: "image://test/"
    property string rootUrl: QmlUtils.fileName.slice(0, QmlUtils.fileName.lastIndexOf("/") + 1)
    property string iniImagesUrl: "image://test/"
    property bool customizeMode: true
    Gameplay.Side {
        anchors.fill: parent
        player: root.player
        columns: root.screen === "k9" ? root.player.columns : [7, 0, 1, 2, 3, 4, 5, 6]
        dpSuffix: ""
        index: 0
        pointTarget: 0
    }
})",
      QUrl::fromLocalFile(themePath + "/scripts/gameplay/LayoutTest.qml"));
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    std::unique_ptr<QObject> scene(component.createWithInitialProperties(
      { { "player", QVariant::fromValue(runner->getPlayer1()) },
        { "chartData", QVariant::fromValue(runner->getChartData()) } }));
    INFO(component.errorString().toStdString());
    REQUIRE(scene);
    QQuickWindow window;
    auto* sceneItem = qobject_cast<QQuickItem*>(scene.get());
    REQUIRE(sceneItem);
    sceneItem->setParentItem(window.contentItem());
    window.resize(1280, 720);
    sceneItem->setSize(QSizeF(1280, 720));
    window.show();
    QCoreApplication::processEvents();
    CHECK(snapshot() == initial);

    for (const auto size :
         { QSizeF(800, 600), QSizeF(1920, 1080), QSizeF(900, 1200) }) {
        sceneItem->setSize(size);
        QCoreApplication::processEvents();
        CHECK(snapshot() == initial);
    }
    const auto itemsWith = [sceneItem](const char* property) {
        QList<QQuickItem*> items;
        const auto visit = [&](auto&& self, QQuickItem* item) -> void {
            if (item->property(property).isValid()) {
                items.append(item);
            }
            for (auto* child : item->childItems()) {
                self(self, child);
            }
        };
        visit(visit, sceneItem);
        return items;
    };
    const auto checkGauges = [&] {
        const auto gauges = itemsWith("filledSegments");
        REQUIRE(gauges.size() == 6);
        for (const auto* gauge : gauges) {
            const int segments = popn ? 24 : 50;
            CHECK(gauge->parentItem()->property("segmentCount").toInt() ==
                  segments);
            const auto full = gauge->property("value").toDouble() == 100;
            const int initialFill = popn ? 6 : 10;
            CHECK(gauge->property("filledSegments").toInt() ==
                  (full ? segments : initialFill));
        }
    };
    checkGauges();
    SECTION("Custom note sheets supply their own animation timing")
    {
        const auto folder = popn ? QString("notes9") : QString("notes");
        const auto path = directory.path() + "/images/" + folder + "/";
        REQUIRE(QDir().mkpath(path));
        QImage sheet(8, 8, QImage::Format_ARGB32);
        sheet.fill(Qt::red);
        REQUIRE(sheet.save(path + "custom.png"));
        QFile ini(path + "custom.png.ini");
        REQUIRE(ini.open(QIODevice::WriteOnly));
        ini.write("[General]\nnote_1=@Rect(0 0 8 8)\n"
                  "[Animation]\nframes=3\ncycle=600\n");
        ini.close();
        const auto metadata = fileQuery.readIniSection(
          QUrl::fromLocalFile(ini.fileName()).toString(), "Animation");
        CHECK(metadata.size() == 2);
        CHECK(metadata.value("cycle").toInt() == 600);
        const auto originalRoot = scene->property("rootUrl");
        const auto originalSheet = settings->value(folder);
        scene->setProperty("rootUrl", directory.path() + "/");
        settings->insert(folder, "custom.png");
        const auto lanes = itemsWith("normalNote");
        REQUIRE_FALSE(lanes.isEmpty());
        REQUIRE(QTest::qWaitFor(
          [&] { return lanes.front()->property("noteFrame").toInt() == 2; },
          1500));
        for (const auto* lane : lanes) {
            CHECK(lane->property("normalNote")
                    .toUrl()
                    .path()
                    .endsWith("/custom.png/note_frame2_" +
                              lane->property("noteKey").toString()));
        }
        settings->insert(folder, originalSheet);
        CHECK(lanes.front()->property("noteFrame").toInt() == 0);
        scene->setProperty("rootUrl", originalRoot);
    }
    if (popn) {
        auto* field = itemsWith("activeLiftRatio").value(0);
        auto* bar = itemsWith("verticalGauge").value(0);
        REQUIRE(field);
        REQUIRE(bar);
        CHECK(bar->width() == field->width());
        CHECK(bar->y() == field->y() + field->height());
        settings->insert("verticalGauge", true);
        QCoreApplication::processEvents();
        checkGauges();
        settings->insert("verticalGauge", false);
        const auto columns = itemsWith("normalNote");
        REQUIRE(columns.size() == 9);
        for (const auto* panel : { "judgementCountsX",
                                   "scoreGraphX",
                                   "bpmDisplayX",
                                   "hitDistributionX" }) {
            CHECK(field->x() + field->width() <= initial.value(panel).toReal());
        }

        CHECK(settings->value("notes9").toString() == "lightpop.png");
        qml::providers::IniImageProvider provider;
        CHECK(settings->value("gauge").toString() == "dotgradation.png");
        for (const auto* sheet : { "lightpop.png",
                                   "dotgradation.png",
                                   "separate.png",
                                   "simple.png" }) {
            const auto path =
              themePath + "/scripts/gameplay/images/gauge9/" + sheet + "/";
            for (const auto* color :
                 { "blue", "green", "purple", "red", "yellow", "orange" }) {
                const auto base =
                  provider.requestPixmap(path + color, nullptr, {});
                const auto bright =
                  provider.requestPixmap(path + color + "_bright", nullptr, {});
                REQUIRE_FALSE(bright.isNull());
                CHECK(bright.size() == base.size());
                CHECK(bright.toImage() != base.toImage());
            }
        }
        for (const auto* sheet : { "simple-5color.png",
                                   "lightpop.png",
                                   "simple.png",
                                   "default.png" }) {
            const bool lightPop = QString(sheet) == "lightpop.png";
            settings->insert("notes9", QString::fromLatin1(sheet));
            QCoreApplication::processEvents();
            QSet<QRgb> colors;
            for (int i = 0; i < columns.size(); ++i) {
                auto* column = columns.at(i);
                CHECK(column->property("noteKey").toString() ==
                      QString::number(i + 1));
                for (const auto* part : { "normalNote",
                                          "lnBegin",
                                          "lnEnd",
                                          "lnBodyInactive",
                                          "lnBodyActive",
                                          "lnBodyFlashing" }) {
                    const auto path = column->property(part).toUrl().path();
                    REQUIRE(path.startsWith(QString("/notes9/%1/").arg(sheet)));
                    CHECK(path.endsWith("_" + QString::number(i + 1)));
                    const auto sprite = provider.requestPixmap(
                      themePath + "/scripts/gameplay/images" + path,
                      nullptr,
                      {});
                    REQUIRE_FALSE(sprite.isNull());
                    if (QStringView(u"normalNote") == QLatin1String(part)) {
                        // Light Pop has a white stripe through the center.
                        colors.insert(sprite.toImage().pixel(
                          sprite.width() / 2,
                          lightPop ? 1 : sprite.height() / 2));
                    }
                }
            }
            CHECK(colors.size() ==
                  (lightPop || QString(sheet) == "simple-5color.png" ? 5 : 2));
            if (lightPop) {
                REQUIRE(QTest::qWaitFor(
                  [&] {
                      return columns.front()->property("noteFrame").toInt() !=
                             0;
                  },
                  1000));
                for (int lane = 1; lane <= 9; ++lane) {
                    for (int frame = 1; frame < 6; ++frame) {
                        const auto path =
                          themePath + QString("/scripts/gameplay/images/notes9/"
                                              "lightpop.png/note_frame%1_%2")
                                        .arg(frame)
                                        .arg(lane);
                        CHECK_FALSE(
                          provider.requestPixmap(path, nullptr, {}).isNull());
                    }
                }
            }
        }

        input.setPopnMenus(true);
        QQmlComponent editor(
          &engine,
          QUrl::fromLocalFile(themePath + "/scripts/settings/KeySettings.qml"));
        INFO(editor.errorString().toStdString());
        REQUIRE(editor.isReady());
        std::unique_ptr<QObject> bindings(editor.create());
        REQUIRE(bindings);
        auto* page = qobject_cast<QQuickItem*>(bindings.get());
        REQUIRE(page);
        page->setParentItem(window.contentItem());
        for (auto size : { QSizeF(800, 600), QSizeF(1280, 720) }) {
            page->setSize(size);
            QCoreApplication::processEvents();
            CHECK(input.getEditingKeymode() == 9);
        }
        page->setVisible(false);
        CHECK(input.getEditingKeymode() == 0);
    }
    INFO(warnings.join('\n').toStdString());
    CHECK(warnings.isEmpty());
}
