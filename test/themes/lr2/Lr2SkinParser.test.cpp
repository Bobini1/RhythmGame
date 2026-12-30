#include "themes/lr2/Lr2SkinParser.h"
#include "themes/lr2/Lr2SkinModel.h"

#include "support/PathToQString.h"
#include "support/QStringToPath.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QImage>
#include <QUrl>
#include <QString>
#include <QTemporaryDir>
#include <QTimer>
#include <QVariant>

#include <filesystem>
#include <memory>

using themes::lr2::Lr2Dst;
using themes::lr2::Lr2SkinModel;
using themes::lr2::Lr2SkinParser;
using themes::lr2::Lr2SrcBarGraph;
using themes::lr2::Lr2SrcImage;
using themes::lr2::Lr2SrcNumber;

namespace {

void
ensureCoreApplication()
{
    if (QCoreApplication::instance() != nullptr) {
        return;
    }
    static auto argc = 1;
    static char appName[] = "RhythmGame_test";
    static char* argv[] = { appName, nullptr };
    static auto application = std::make_unique<QCoreApplication>(argc, argv);
}

void
waitForSkinLoadCount(Lr2SkinModel& model, const int& loadCount, int expected)
{
    if (loadCount >= expected) {
        return;
    }
    auto loop = QEventLoop{};
    const auto connection = QObject::connect(&model,
                                             &Lr2SkinModel::skinLoaded,
                                             &loop,
                                             [&loop, &loadCount, expected]() {
                                                 if (loadCount >= expected) {
                                                     loop.quit();
                                                 }
                                             });
    QTimer::singleShot(1'000, &loop, &QEventLoop::quit);
    loop.exec();
    QObject::disconnect(connection);
}

void
writeSkinFile(const std::filesystem::path& path, const QString& text)
{
    QFile file(support::pathToQString(path));
    REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Text));
    file.write(text.toUtf8());
}

auto
tempSkinPath(QTemporaryDir& tempDir) -> std::filesystem::path
{
    REQUIRE(tempDir.isValid());
    return support::qStringToPath(tempDir.path()) / "skin.lr2skin";
}

auto
fullScreenSprite(const int time = 0) -> QString
{
    return QStringLiteral(
             "#SRC_IMAGE,0,0,0,0,640,480,1,1,0,0,0,0,0\n"
             "#DST_IMAGE,%1,0,0,0,320,320,0,255,255,255,255,1,0,0,0\n")
      .arg(time);
}

auto
runtimeGatedSprite(const int option) -> QString
{
    return QStringLiteral("#SRC_IMAGE,0,0,0,0,640,480,1,1,0,0,0,0,0\n"
                          "#DST_IMAGE,0,0,0,0,320,320,0,255,255,255,255,1,0,0,"
                          "0,0,0,%1,0,0\n")
      .arg(option);
}

} // namespace

TEST_CASE("LR2 skin parser infers repeated square canvases", "[lr2][skin]")
{
    QTemporaryDir tempDir;
    const auto path = tempSkinPath(tempDir);

    writeSkinFile(path,
                  QStringLiteral("#IMAGE,full.png\n") + fullScreenSprite(0) +
                    fullScreenSprite(100) + fullScreenSprite(200));

    const auto skin = Lr2SkinParser::parseData(support::pathToQString(path));

    CHECK(skin.skinWidth == 320);
    CHECK(skin.skinHeight == 320);
}

TEST_CASE("LR2 skin parser keeps fallback for isolated small destinations",
          "[lr2][skin]")
{
    QTemporaryDir tempDir;
    const auto path = tempSkinPath(tempDir);

    writeSkinFile(path,
                  QStringLiteral("#IMAGE,full.png\n") + fullScreenSprite());

    const auto skin = Lr2SkinParser::parseData(support::pathToQString(path));

    CHECK(skin.skinWidth == 640);
    CHECK(skin.skinHeight == 480);
}

TEST_CASE("LR2 skin parser honors explicit resolution over inferred canvas",
          "[lr2][skin]")
{
    QTemporaryDir tempDir;
    const auto path = tempSkinPath(tempDir);

    writeSkinFile(path,
                  QStringLiteral("#RESOLUTION,1\n#IMAGE,full.png\n") +
                    fullScreenSprite(0) + fullScreenSprite(100) +
                    fullScreenSprite(200));

    const auto skin = Lr2SkinParser::parseData(support::pathToQString(path));

    CHECK(skin.skinWidth == 1280);
    CHECK(skin.skinHeight == 720);
}

TEST_CASE("LR2 skin parser accepts fractional destination coordinates",
          "[lr2][skin]")
{
    QTemporaryDir tempDir;
    const auto path = tempSkinPath(tempDir);

    writeSkinFile(
      path,
      QStringLiteral("#IMAGE,full.png\n"
                     "#SRC_NUMBER,0,0,0,120,730,120,10,1,0,0,46,2,2\n"
                     "#DST_NUMBER,0,260,248.5,340.9,73.5,120.2,0,255,255,255,"
                     "255,1,0,0,0\n"));

    const auto skin = Lr2SkinParser::parseData(support::pathToQString(path));

    REQUIRE(skin.elements.size() == 1);
    REQUIRE(skin.elements.first().dsts.size() == 1);

    const auto dst = skin.elements.first().dsts.first().value<Lr2Dst>();
    CHECK(dst.x == 248);
    CHECK(dst.y == 340);
    CHECK(dst.w == 73);
    CHECK(dst.h == 120);
}

TEST_CASE("LR2 skin parser ignores image slots in skipped branches",
          "[lr2][skin]")
{
    QTemporaryDir tempDir;
    const auto path = tempSkinPath(tempDir);

    writeSkinFile(path,
                  QStringLiteral("#IMAGE,base.png\n"
                                 "#IF,42\n"
                                 "#IMAGE,gauge.png\n"
                                 "#ENDIF\n"
                                 "#IMAGE,notes.png\n"
                                 "#IMAGE,judge.png\n"
                                 "#SRC_NOTE,0,1,0,0,60,30,1,1,0,0,0,0,0\n"));

    const auto skin = Lr2SkinParser::parseData(
      support::pathToQString(path), QVariantMap{}, QVariantList{});

    REQUIRE(skin.noteSources.size() == 1);
    const auto source = skin.noteSources.first().value<Lr2SrcImage>();
    CHECK(source.gr == 1);
    CHECK(source.source.contains(QStringLiteral("notes.png")));
}

TEST_CASE("LR2 skin parser resolves suffixed image commands by dialect",
          "[lr2][skin]")
{
    QTemporaryDir tempDir;
    const auto path = tempSkinPath(tempDir);

    QString header = "#INCLUDE,images.csv\n";
    const bool beatoraja = GENERATE(false, true);
    if (beatoraja) {
        header += "#CUSTOMOFFSET,Notes,30\n";
    }
    writeSkinFile(path, header);
    writeSkinFile(path.parent_path() / "images.csv",
                  QStringLiteral("#IMAGE,base.png\n"
                                 "#imagedummy,dummy.png\n"
                                 "#IMAGEunused\n"
                                 "#IMAGE,notes.png\n"
                                 "#SRC_NOTE,0,1,0,0,60,30,1,1,0,0,0,0,0\n"
                                 "#SRC_NOTE,1,2,0,0,60,30,1,1,0,0,0,0,0\n"
                                 "#SRC_NOTE,2,3,0,0,60,30,1,1,0,0,0,0,0\n"));

    const auto skin = Lr2SkinParser::parseData(support::pathToQString(path));

    REQUIRE(skin.noteSources.size() == 3);
    const auto source = [&](int i) {
        return skin.noteSources[i].value<Lr2SrcImage>().source;
    };
    CHECK(source(0).endsWith(beatoraja ? "notes.png" : "dummy.png"));
    CHECK(source(1).isEmpty());
    if (beatoraja) {
        CHECK(source(2).isEmpty());
    } else {
        CHECK(source(2).endsWith("notes.png"));
    }
}

TEST_CASE("LR2 skin parser records select detail option gates", "[lr2][skin]")
{
    QTemporaryDir tempDir;
    const auto path = tempSkinPath(tempDir);

    writeSkinFile(
      path,
      QStringLiteral(
        "#IMAGE,full.png\n"
        "#SRC_IMAGE,0,0,0,0,10,10,1,1,0,0,0,0,0\n"
        "#DST_IMAGE,0,0,0,0,10,10,0,255,255,255,255,1,0,0,0,0,0,2,160,0\n"
        "#SRC_IMAGE,1,0,0,0,10,10,1,1,0,0,0,0,0\n"
        "#DST_IMAGE,1,0,0,0,10,10,0,255,255,255,255,1,0,0,0,0,0,2,180,0\n"
        "#SRC_BARGRAPH,0,0,0,0,10,10,1,1,0,0,5,0,0\n"
        "#DST_BARGRAPH,0,0,0,0,10,10,0,255,255,255,255,1,0,0,0,0,0,70,505,"
        "620\n"));

    const auto skin = Lr2SkinParser::parseData(support::pathToQString(path));
    const auto hasUsedOption = [&skin](int option) {
        return skin.usedOptions.contains(QVariant(option));
    };
    const auto hasElementOption = [&skin](int option) {
        return skin.usedElementOptions.contains(QVariant(option));
    };

    CHECK(hasUsedOption(2));
    CHECK(hasUsedOption(70));
    CHECK(hasUsedOption(160));
    CHECK(hasUsedOption(180));
    CHECK(hasUsedOption(505));
    CHECK(hasUsedOption(620));
    CHECK(hasElementOption(160));
    CHECK(hasElementOption(180));
    CHECK(hasElementOption(505));
}

TEST_CASE("LR2 skin parser records conditional option dependencies",
          "[lr2][skin]")
{
    QTemporaryDir tempDir;
    const auto path = tempSkinPath(tempDir);

    writeSkinFile(path,
                  QStringLiteral("#IMAGE,full.png\n"
                                 "#IF,38,!987\n") +
                    fullScreenSprite() + QStringLiteral("#ENDIF\n"));

    const auto skin = Lr2SkinParser::parseData(
      support::pathToQString(path), QVariantMap{}, QVariantList{ 38 });

    CHECK(skin.conditionOptions.contains(QVariant(38)));
    CHECK(skin.conditionOptions.contains(QVariant(987)));
}

TEST_CASE("LR2 skin model keeps DST-only runtime option changes hot",
          "[lr2][skin]")
{
    QTemporaryDir tempDir;
    const auto path = tempSkinPath(tempDir);

    writeSkinFile(path,
                  QStringLiteral("#IMAGE,full.png\n") + runtimeGatedSprite(39));

    Lr2SkinModel model;
    int loadCount = 0;
    QObject::connect(
      &model, &Lr2SkinModel::skinLoaded, [&loadCount]() { ++loadCount; });

    model.setActiveOptions(QVariantList{ 34, 39 });
    model.setCsvPath(support::pathToQString(path));
    REQUIRE(loadCount == 1);

    model.setActiveOptions(QVariantList{ 35, 39 });

    CHECK(loadCount == 1);
    CHECK(model.activeOptions() == QVariantList{ 35, 39 });
}

TEST_CASE("LR2 skin model reloads when conditional options change",
          "[lr2][skin]")
{
    ensureCoreApplication();
    QTemporaryDir tempDir;
    const auto path = tempSkinPath(tempDir);

    writeSkinFile(path,
                  QStringLiteral("#IMAGE,full.png\n"
                                 "#IF,34\n") +
                    fullScreenSprite() + QStringLiteral("#ELSE\n") +
                    fullScreenSprite(100) + QStringLiteral("#ENDIF\n"));

    Lr2SkinModel model;
    int loadCount = 0;
    QObject::connect(
      &model, &Lr2SkinModel::skinLoaded, [&loadCount]() { ++loadCount; });

    model.setActiveOptions(QVariantList{ 34, 39 });
    model.setCsvPath(support::pathToQString(path));
    REQUIRE(loadCount == 1);
    REQUIRE(model.conditionOptions().contains(QVariant(34)));

    model.setActiveOptions(QVariantList{ 35, 39 });
    waitForSkinLoadCount(model, loadCount, 2);

    CHECK(loadCount == 2);
}

TEST_CASE("LR2 sparse changes notify delegates by range and the runtime once",
          "[lr2][skin]")
{
    ensureCoreApplication();
    QTemporaryDir tempDir;
    const auto path = tempSkinPath(tempDir);
    const auto conditional = QStringLiteral("#IF,34\n") + fullScreenSprite(0) +
                             QStringLiteral("#ELSE\n") + fullScreenSprite(100) +
                             QStringLiteral("#ENDIF\n");
    writeSkinFile(path,
                  QStringLiteral("#IMAGE,full.png\n") + conditional +
                    fullScreenSprite(200) + conditional);
    Lr2SkinModel model;
    model.setActiveOptions(QVariantList{ 34 });
    model.setCsvPath(support::pathToQString(path));
    REQUIRE(model.rowCount() == 3);
    int contentsChanged = 0;
    int loaded = 0;
    QList<int> changedRows;
    QObject::connect(
      &model, &Lr2SkinModel::skinContentsChanged, [&] { ++contentsChanged; });
    QObject::connect(&model, &Lr2SkinModel::skinLoaded, [&] { ++loaded; });
    QObject::connect(&model,
                     &QAbstractItemModel::dataChanged,
                     [&](const QModelIndex& first, const QModelIndex& last) {
                         for (int i = first.row(); i <= last.row(); ++i) {
                             changedRows.append(i);
                         }
                     });
    model.setActiveOptions(QVariantList{ 35 });
    waitForSkinLoadCount(model, loaded, 1);
    CHECK(contentsChanged == 1);
    CHECK(changedRows == QList<int>{ 0, 2 });
}

TEST_CASE("Saving a new LR2 source before its destination keeps existing rows",
          "[lr2][skin][AssetReload]")
{
    ensureCoreApplication();
    QTemporaryDir tempDir;
    const auto path = tempSkinPath(tempDir);
    auto csv = QStringLiteral("#IMAGE,full.png\n") + fullScreenSprite() +
               fullScreenSprite(100);
    writeSkinFile(path, csv);
    Lr2SkinModel model;
    model.setCsvPath(support::pathToQString(path));
    REQUIRE(model.rowCount() == 2);

    int loaded = 0;
    QList<int> changedRows;
    QObject::connect(&model, &Lr2SkinModel::skinLoaded, [&] { ++loaded; });
    QObject::connect(&model,
                     &QAbstractItemModel::dataChanged,
                     [&](const QModelIndex& first, const QModelIndex& last) {
                         for (int i = first.row(); i <= last.row(); ++i) {
                             changedRows.append(i);
                         }
                     });

    csv += QStringLiteral("#SRC_NUMBER,0,0,0,406,132,13,11,1,0,0,31,0,8\n");
    writeSkinFile(path, csv);
    waitForSkinLoadCount(model, loaded, 1);
    REQUIRE(loaded == 1);
    CHECK(changedRows.isEmpty());
    REQUIRE(model.rowCount() == 3);
    CHECK(model.data(model.index(2), Lr2SkinModel::TypeRole).toInt() == 1);

    changedRows.clear();
    csv += QStringLiteral(
      "#DST_NUMBER,0,200,220,144,6,8,0,0,255,255,255,1,0,0,0,250,26\n");
    writeSkinFile(path, csv);
    waitForSkinLoadCount(model, loaded, 2);
    REQUIRE(loaded == 2);
    CHECK(changedRows == QList<int>{ 2 });
    CHECK(model.data(model.index(2), Lr2SkinModel::DstsRole).toList().size() ==
          1);
}

TEST_CASE("LR2 skin model identifies event-driven gameplay textures",
          "[lr2][skin]")
{
    QTemporaryDir tempDir;
    const auto path = tempSkinPath(tempDir);

    writeSkinFile(
      path,
      QStringLiteral(
        "#IMAGE,static.png\n"
        "#SRC_IMAGE,0,0,0,0,10,10,1,1,0,0,0,0,0\n"
        "#DST_IMAGE,0,0,0,0,10,10,0,255,255,255,255,1,0,0,0,-1,0\n"
        "#IMAGE,bomb.png\n"
        "#SRC_IMAGE,1,1,0,0,10,10,1,1,0,0,0,0,0\n"
        "#DST_IMAGE,0,0,0,0,10,10,0,255,255,255,255,1,0,0,0,-1,50\n"
        "#IMAGE,keybeam.png\n"
        "#SRC_IMAGE,2,2,0,0,10,10,1,1,0,100,0,0,0\n"
        "#DST_IMAGE,0,0,0,0,10,10,0,255,255,255,255,1,0,0,0,-1,0\n"));

    Lr2SkinModel model;
    model.setCsvPath(support::pathToQString(path));

    const auto sources = model.gameplayPreloadSources();
    REQUIRE(sources.size() == 2);
    CHECK(sources.at(0).toString().endsWith(QStringLiteral("/bomb.png")));
    CHECK(sources.at(1).toString().endsWith(QStringLiteral("/keybeam.png")));
}

TEST_CASE(
  "PMS folder selectors and note options follow the active skin settings",
  "[lr2][skin]")
{
    QTemporaryDir tempDir;
    const auto path = tempSkinPath(tempDir);
    const auto dir = path.parent_path();
    for (const auto* name : { "left", "right" }) {
        std::filesystem::create_directories(dir / name);
        writeSkinFile(dir / name / "option.csv",
                      QStringLiteral("#SETOPTION,%1,1\n")
                        .arg(QString::fromLatin1(name) == "left" ? 988 : 989));
        writeSkinFile(dir / name / "main.png", {});
    }
    writeSkinFile(
      path,
      QStringLiteral("#INFORMATION,4,Test,Test\n"
                     "#CUSTOMFILE,A,*|1P|,left\n"
                     "#CUSTOMFILE,B,*|2P|,right\n"
                     "#CUSTOMOPTION,Sequence,905,PM,BM\n"
                     "#ENDOFHEADER\n"
                     "#INCLUDE,*|1P|/option.csv\n"
                     "#INCLUDE,*|2P|/option.csv\n"
                     "#IF,988,989\n#JUDGETIMER,2\n#ENDIF\n"
                     "#IF,905\n#DST_NOTE_EXPANSION_RATE,115,112\n#ENDIF\n"
                     "#DST_NOTE2,605\n"
                     "#IMAGE,*|2P|/main.png\n"
                     "#SRC_NOTE,1,0,0,0,10,10,1,1,0,0\n"));
    const auto definition =
      Lr2SkinParser::compile(support::pathToQString(path));
    const auto pm = Lr2SkinParser::materialize(definition);
    CHECK(pm.playOptions.judgeTimer == 2);
    CHECK(pm.playOptions.noteExpansionWidth == 115);
    CHECK(pm.playOptions.noteExpansionHeight == 112);
    CHECK(pm.playOptions.missedNoteY == 605);
    REQUIRE(pm.noteSources.size() == 2);
    CHECK(pm.noteSources.at(1).value<Lr2SrcImage>().source.contains("right"));
    const auto bm = Lr2SkinParser::materialize(
      definition, { { "sequence", "BM" }, { "b", "left" } });
    CHECK(bm.playOptions.judgeTimer == -1);
    CHECK(bm.playOptions.noteExpansionWidth == 100);
    CHECK(bm.playOptions.noteExpansionHeight == 100);
    REQUIRE(bm.noteSources.size() == 2);
    CHECK(bm.noteSources.at(1).value<Lr2SrcImage>().source.contains("left"));
}

TEST_CASE("POMYU resolves per-player folders, layers, palettes and loops",
          "[lr2][skin][pms]")
{
    QTemporaryDir tempDir;
    const auto path = tempSkinPath(tempDir);
    const auto dir = path.parent_path();
    for (const auto* name : { "A", "B" }) {
        const auto folder = dir / name;
        std::filesystem::create_directory(folder);
        QImage atlas(64, 32, QImage::Format_ARGB32);
        atlas.fill(Qt::red);
        atlas.setPixelColor(63, 31, Qt::cyan);
        for (const auto* filename : { "a.png", "b.png", "tex.png" }) {
            REQUIRE(atlas.save(support::pathToQString(folder / filename)));
        }
        writeSkinFile(folder / "Pack.chP",
                      "#CharBMP\ta.png\n#CharBMP2P\tb.png\n"
                      "#CharTex\ttex.png\n#CharTex2P\ttex.png\n"
                      "#Size\t16\t16\n#Anime\t25\n#Flame\t01\t32\n"
                      "#01\t0\t0\t16\t16\n#0A\t16\t0\t16\t16\n"
                      "#0B\t32\t0\t16\t16\n#Loop\t01\t0\n"
                      "#Layer\t01\t010101\n"
                      "#Texture\t01\t0A0A0A\t01--0B\t00--FF\t00--80\n"
                      "#Patern\t01\t0A0B0A\n#Pattern\t14\t0101\n"
                      "#Patern\t17\t0101\n");
    }
    writeSkinFile(
      path,
      "#CUSTOMFILE,First,*|1P|,A\n#CUSTOMFILE,Second,*|2P|,A\n"
      "#ENDOFHEADER\n#SRC_PM_CHARA_IMAGE,2,0,*|1P|\n"
      "#DST_PM_CHARA_IMAGE,0,0,100,100,16,16\n"
      "#DST_PM_CHARA_1P,1,2,16,16,2,0,*|1P|\n"
      "#DST_PM_CHARA_2P,3,4,16,16,1,0,*|2P|\n"
      "#DST_PM_CHARA_ANIMATION,5,6,16,16,1,9,909,913,0,0,0,B/Pack.chP\n");
    const auto skin = Lr2SkinParser::parseData(support::pathToQString(path),
                                               { { "second", "B" } });
    REQUIRE(skin.playOptions.pomyuCycles.size() == 8);
    CHECK(skin.playOptions.pomyuCycles[0].toInt() == 96);
    CHECK(skin.playOptions.pomyuCycles[5].toInt() == 96);
    REQUIRE(skin.elements.size() == 9);
    const auto source = [&](int i) { return skin.elements.at(i).src.toMap(); };
    const auto dst = [&](int i) {
        return skin.elements.at(i).dsts.first().value<Lr2Dst>();
    };
    CHECK(source(0)["url"].toUrl().toLocalFile().endsWith("/A/b.png"));
    CHECK(source(0)["key"].value<QColor>() == QColor(Qt::cyan));
    CHECK(source(0)["area"].toRect() == QRect(0, 0, 16, 16));
    CHECK(dst(1).timer == 900);
    CHECK(source(1)["loop"].toInt() == 1);
    CHECK(source(1)["frames"].toList().first().toMap()["area"].toRect().x() ==
          16);
    CHECK(source(2)["url"].toUrl().toLocalFile().endsWith("/A/tex.png"));
    const auto frames = source(2)["frames"].toList();
    REQUIRE(frames.size() == 6);
    CHECK(frames[2].toMap()["position"].toRect().x() == 10);
    CHECK(frames[2].toMap()["alpha"].toInt() == 85);
    CHECK(frames[3].toMap()["angle"].toInt() == 120);
    CHECK(dst(4).timer == 908);
    CHECK(dst(4).op1 == 240);
    CHECK(dst(5).timer == 905);
    CHECK(source(5)["url"].toUrl().toLocalFile().endsWith("/B/a.png"));
    CHECK(dst(8).timer == 909);
    CHECK(dst(8).op1 == 913);
}

TEST_CASE("PMS CSV combos respect the skin dialect and judgement anchor",
          "[pms][lr2]")
{
    QTemporaryDir dir;
    const auto path = dir.filePath("play_9.lr2skin");
    QFile file(path);
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write("#INFORMATION,4,Test,Test\n");
    const bool beatoraja = GENERATE(false, true);
    if (beatoraja) {
        file.write("#CUSTOMOPTION_ADDITION_SETTING,1,1,1,0\n"
                   "#IMAGE,judge.png\n"
                   "#SRC_NOWJUDGE_3P,5,0,0,0,125,28,1,1,0,247,1\n"
                   "#DST_NOWJUDGE_3P,5,0,733,439,125,28,0,255,255,255,255,1,0,"
                   "0,0,-1,247\n"
                   "#SRC_NOWCOMBO_3P,5,0,0,0,220,30,10,1,0,448,0,1,7\n"
                   "#DST_NOWCOMBO_3P,5,0,60,30,22,30,0,255,255,255,255,1,0,0,0,"
                   "-1,448\n");
    } else {
        file.write(
          "#IMAGE,judge.png\n"
          "#SRC_NOWJUDGE_1P,5,0,0,0,98,18,1,1,0,46,1\n"
          "#DST_NOWJUDGE_1P,5,0,271,293,98,18,0,255,255,255,255,1,0,0,0,-1,46\n"
          "#SRC_NOWCOMBO_1P,5,0,0,0,180,18,10,1,0,46,0,1,7\n"
          "#DST_NOWCOMBO_1P,5,0,40,19,18,18,0,255,255,255,255,1,0,0,0,-1,46\n");
    }
    file.close();
    const auto skin = Lr2SkinParser::parseData(path);
    REQUIRE(skin.elements.size() == 2);
    const auto& number = skin.elements[1];
    const auto src = number.src.value<Lr2SrcNumber>();
    REQUIRE(number.dsts.size() == 1);
    const auto dst = number.dsts.first().value<Lr2Dst>();
    if (beatoraja) {
        CHECK(src.align == 2);
        CHECK(dst.x == 733 + 60 - 7 * 22 / 2);
        CHECK(dst.y == 439 + 28 - 30 - 30);
        CHECK(dst.timer == 448);
    } else {
        CHECK(src.align == 1);
        CHECK(dst.x == 271 + 40 + 9);
        CHECK(dst.y == 293 - 19);
        CHECK(dst.timer == 46);
    }
}

TEST_CASE("LR2 NOWJUDGE and NOWCOMBO select their judgement directly",
          "[lr2][skin]")
{
    QTemporaryDir tempDir;
    const auto path = tempSkinPath(tempDir);

    writeSkinFile(
      path,
      QStringLiteral(
        "#IMAGE,judge.png\n"
        "#SRC_NOWJUDGE_1P,4,0,0,0,100,20,1,1,0,46,0,0,0\n"
        "#DST_NOWJUDGE_1P,4,0,0,0,100,20,0,255,255,255,255,1,0,0,0,-1,46\n"
        "#SRC_NOWCOMBO_1P,4,0,0,0,100,20,10,1,0,46,0,0,4\n"
        "#DST_NOWCOMBO_1P,4,0,0,0,10,20,0,255,255,255,255,1,0,0,0,-1,46\n"
        "#SRC_NOWJUDGE_2P,3,0,0,0,100,20,1,1,0,46,0,0,0\n"
        "#DST_NOWJUDGE_2P,3,0,0,0,100,20,0,255,255,255,255,1,0,0,0,-1,46\n"
        "#SRC_NOWCOMBO_2P,3,0,0,0,100,20,10,1,0,46,0,0,4\n"
        "#DST_NOWCOMBO_2P,3,0,0,0,10,20,0,255,255,255,255,1,0,0,0,-1,46\n") +
        QStringLiteral(
          "#SRC_NOWJUDGE_1P,6,0,0,0,100,20,1,1,0,46,1,0,0\n"
          "#DST_NOWJUDGE_1P,6,0,0,0,100,20,0,255,255,255,255,1,0,0,0,-1,46\n"
          "#SRC_NOWCOMBO_1P,6,0,0,0,100,20,10,1,0,446,0,0,4\n"
          "#DST_NOWCOMBO_1P,6,0,0,0,10,20,0,255,255,255,255,1,0,0,0,-1,446\n"
          "#SRC_NOWJUDGE_2P,6,0,0,0,100,20,1,1,0,47,1,0,0\n"
          "#DST_NOWJUDGE_2P,6,0,0,0,100,20,0,255,255,255,255,1,0,0,0,-1,47\n"
          "#SRC_NOWCOMBO_2P,6,0,0,0,100,20,10,1,0,447,0,0,4\n"
          "#DST_NOWCOMBO_2P,6,0,0,0,10,20,0,255,255,255,255,1,0,0,0,-1,447\n") +
        runtimeGatedSprite(261));

    const auto skin = Lr2SkinParser::parseData(support::pathToQString(path));

    REQUIRE(skin.elements.size() == 9);
    const auto judgeSource = skin.elements.at(0).src.value<Lr2SrcImage>();
    CHECK(judgeSource.nowJudge);
    CHECK(judgeSource.side == 1);
    CHECK(judgeSource.judgementIndex == 4);
    CHECK(judgeSource.timer == 46);
    const auto comboSource = skin.elements.at(1).src.value<Lr2SrcNumber>();
    CHECK(comboSource.nowCombo);
    CHECK(comboSource.side == 1);
    CHECK(comboSource.judgementIndex == 4);
    CHECK(comboSource.timer == 46);
    const auto judgeSource2 = skin.elements.at(2).src.value<Lr2SrcImage>();
    CHECK(judgeSource2.nowJudge);
    CHECK(judgeSource2.side == 2);
    CHECK(judgeSource2.judgementIndex == 3);
    CHECK(judgeSource2.timer == 47);
    const auto comboSource2 = skin.elements.at(3).src.value<Lr2SrcNumber>();
    CHECK(comboSource2.nowCombo);
    CHECK(comboSource2.side == 2);
    CHECK(comboSource2.judgementIndex == 3);
    CHECK(comboSource2.timer == 47);
    const auto maxJudgeSource = skin.elements.at(4).src.value<Lr2SrcImage>();
    CHECK(maxJudgeSource.nowJudge);
    CHECK(maxJudgeSource.side == 1);
    CHECK(maxJudgeSource.judgementIndex == 6);
    CHECK(maxJudgeSource.timer == 46);
    CHECK(maxJudgeSource.op1 == 1);
    const auto maxComboSource = skin.elements.at(5).src.value<Lr2SrcNumber>();
    CHECK(maxComboSource.nowCombo);
    CHECK(maxComboSource.side == 1);
    CHECK(maxComboSource.judgementIndex == 6);
    CHECK(maxComboSource.timer == 446);
    const auto maxJudgeSource2 = skin.elements.at(6).src.value<Lr2SrcImage>();
    CHECK(maxJudgeSource2.nowJudge);
    CHECK(maxJudgeSource2.side == 2);
    CHECK(maxJudgeSource2.judgementIndex == 6);
    CHECK(maxJudgeSource2.timer == 47);
    CHECK(maxJudgeSource2.op1 == 1);
    const auto maxComboSource2 = skin.elements.at(7).src.value<Lr2SrcNumber>();
    CHECK(maxComboSource2.nowCombo);
    CHECK(maxComboSource2.side == 2);
    CHECK(maxComboSource2.judgementIndex == 6);
    CHECK(maxComboSource2.timer == 447);
    for (qsizetype index = 0; index < 8; ++index) {
        const auto& element = skin.elements.at(index);
        REQUIRE(element.dsts.size() == 1);
        const auto dst = element.dsts.first().value<Lr2Dst>();
        CHECK(dst.op1 == 0);
        CHECK(dst.op2 == 0);
        CHECK(dst.op3 == 0);
        if (index == 5) {
            CHECK(dst.timer == 446);
        } else if (index == 7) {
            CHECK(dst.timer == 447);
        }
    }
    CHECK_FALSE(skin.usedOptions.contains(QVariant(242)));
    CHECK_FALSE(skin.usedOptions.contains(QVariant(263)));
    const auto ordinarySource = skin.elements.at(8).src.value<Lr2SrcImage>();
    CHECK_FALSE(ordinarySource.nowJudge);
    const auto ordinaryDst = skin.elements.at(8).dsts.first().value<Lr2Dst>();
    CHECK(ordinaryDst.op1 == 261);
    CHECK(skin.usedOptions.contains(QVariant(261)));

    Lr2SkinModel model;
    int loadCount = 0;
    QObject::connect(
      &model, &Lr2SkinModel::skinLoaded, [&loadCount]() { ++loadCount; });
    model.setCsvPath(support::pathToQString(path));
    REQUIRE(loadCount == 1);
    CHECK(model.hasNowJudgeMaxGaugeVariant1());
    CHECK(model.hasNowJudgeMaxGaugeVariant2());
}

TEST_CASE(
  "Beatoraja JSON play9 skins preserve lane indices and bottom-up coordinates",
  "[pms][lr2]")
{
    QTemporaryDir dir;
    QFile skinFile(dir.filePath("play9.json"));
    REQUIRE(skinFile.open(QIODevice::WriteOnly));
    skinFile.write(R"({"type":4,"w":1280,"h":720,"playstart":123,
        "source":[{"id":"atlas","path":"notes.png"}],
        "image":[{"id":"n","src":"atlas","x":3,"y":4,"w":32,"h":16}],
        "note":{"id":"field","note":["n","n","n","n","n","n","n","n","n"],
          "dst2":84,"expansionrate":[115,112],
          "dst":[{},{},{},{},{},{},{},{},{"x":800,"y":100,"w":64,"h":600}]},
        "gauge":{"id":"bar","parts":24,"type":3,"range":0,"cycle":1500,
                 "nodes":["n","n","n","n"]},
        "destination":[{"id":"field"},{"id":"bar","dst":[{"x":0,"y":0,"w":240,"h":24}]}]})");
    skinFile.close();
    const auto skin = Lr2SkinParser::parseData(skinFile.fileName());
    CHECK(skin.playStart == 123);
    CHECK(skin.playOptions.judgeTimer == 1);
    CHECK(skin.playOptions.noteExpansionWidth == 115);
    CHECK(skin.playOptions.noteExpansionHeight == 112);
    CHECK(skin.playOptions.missedNoteY == 636);
    CHECK(skin.skinWidth == 1280);
    REQUIRE(skin.noteSources.size() == 10);
    CHECK(skin.noteSources[9].value<Lr2SrcImage>().x == 3);
    REQUIRE(skin.noteDsts.size() == 10);
    auto dst = skin.noteDsts[9].toList().first().value<Lr2Dst>();
    CHECK(dst.x == 800);
    CHECK(dst.y == 604);
    const auto bar = skin.elements.last().src.value<Lr2SrcImage>();
    REQUIRE(bar.imageSetSources.size() == 4);
    CHECK(bar.op3 == 24);
    CHECK(bar.gaugeAnimationType == 3);
    CHECK(bar.gaugeAnimationRange == 0);
    CHECK(bar.gaugeAnimationCycle == 1500);
}

TEST_CASE("Beatoraja JSON centers combos relative to the judgement and "
          "fills vertical graphs from the bottom",
          "[pms][lr2]")
{
    QTemporaryDir dir;
    QFile file(dir.filePath("play9.json"));
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(R"({"type":4,"w":1280,"h":720,
        "source":[{"id":"a","path":"atlas.png"}],
        "image":[{"id":"great","src":"a","w":180,"h":50}],
        "value":[{"id":"combo","src":"a","w":300,"h":50,"divx":10,"digit":6},
                 {"id":"ms","src":"a","divx":12,"divy":2,"digit":4,"ref":525,"zeropadding":1}],
        "note":{"dst":[{},{},{},{},{},{},{},{},{}],"note":[0,1,2,3,4,5,6,7,8]},
        "judge":[{"id":"j","index":0,"shift":false,
          "images":[{"id":"great","timer":46,"dst":[
            {"x":375,"y":240,"w":140,"h":20},{"time":500}]}],
          "numbers":[{"id":"combo","timer":446,"dst":[
            {"x":70,"y":-30,"w":20,"h":20},{"time":500}]}]}],
        "hiddenCover":[{"id":"hidden","src":"a","disapearLine":140}],
        "liftCover":[{"id":"lift","src":"a","disapearLine":140}],
        "graph":[{"id":"score","src":"a","type":110},
                 {"id":"load","src":"a","type":102,"angle":0}],
        "destination":[{"id":"j"},
          {"id":"score","dst":[{"x":1092,"y":220,"w":56,"h":480}]},
          {"id":"load","dst":[{"x":345,"y":440,"w":590,"h":4}]},
          {"id":"ms","dst":[{"x":420,"y":290,"w":10,"h":20}]},
          {"id":"hidden","dst":[{"x":345,"y":-440,"w":590,"h":580}]},
          {"id":"lift","dst":[{"x":345,"y":-440,"w":590,"h":580}]}]})");
    file.close();
    const auto skin = Lr2SkinParser::parseData(file.fileName());
    REQUIRE(skin.elements.size() == 7);
    const auto hidden = skin.elements[5].src.value<Lr2SrcImage>();
    CHECK(hidden.hiddenDisappearLine == 580);
    CHECK(hidden.hiddenDisappearLineLinkLift);
    const auto lift = skin.elements[6].src.value<Lr2SrcImage>();
    CHECK(lift.liftCover);
    CHECK_FALSE(lift.hiddenDisappearLineLinkLift);
    const auto timing = skin.elements[4].src.value<Lr2SrcNumber>();
    CHECK(timing.signWithinDigits);
    CHECK(timing.keta == 4);
    CHECK(timing.zeropadding == 1);
    const auto& judge = skin.elements[0];
    const auto& combo = skin.elements[1];
    CHECK(judge.src.value<Lr2SrcImage>().op1 == 1);
    CHECK(combo.src.value<Lr2SrcNumber>().align == 2);
    REQUIRE(judge.dsts.size() == 2);
    REQUIRE(combo.dsts.size() == 2);
    for (int i = 0; i < 2; ++i) {
        const auto label = judge.dsts[i].value<Lr2Dst>();
        const auto digits = combo.dsts[i].value<Lr2Dst>();
        CHECK(digits.x + 3 * digits.w == label.x + label.w / 2);
        CHECK(digits.y == label.y + label.h + 10);
    }
    const auto& score = skin.elements[2];
    const auto& load = skin.elements[3];
    CHECK(score.src.value<Lr2SrcBarGraph>().direction == 1);
    REQUIRE(score.dsts.size() == 1);
    CHECK(score.dsts.first().value<Lr2Dst>().y == 500);
    CHECK(score.dsts.first().value<Lr2Dst>().h == -480);
    CHECK(load.src.value<Lr2SrcBarGraph>().direction == 0);
    REQUIRE(load.dsts.size() == 1);
    CHECK(load.dsts.first().value<Lr2Dst>().y == 276);
    CHECK(load.dsts.first().value<Lr2Dst>().h == 4);
}

TEST_CASE("PMS CSV gauge animation is independent of atlas timing",
          "[pms][lr2]")
{
    QTemporaryDir dir;
    QFile file(dir.filePath("play.lr2skin"));
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write("#INFORMATION,4,Test,Test\n#IMAGE,atlas.png\n"
               "#SRC_GROOVEGAUGE_EX,0,0,0,0,120,16,12,1,500,0,0,0,24,3,2,2500\n"
               "#DST_GROOVEGAUGE,0,0,0,0,240,16,0,255,255,255,255,1,0,0,0\n");
    file.close();
    const auto skin = Lr2SkinParser::parseData(file.fileName());
    REQUIRE(skin.elements.size() == 1);
    const auto bar = skin.elements.first().src.value<Lr2SrcImage>();
    CHECK(bar.grooveGaugeEx);
    CHECK(bar.cycle == 500);
    CHECK(bar.op3 == 24);
    CHECK(bar.gaugeAnimationType == 3);
    CHECK(bar.gaugeAnimationRange == 2);
    CHECK(bar.gaugeAnimationCycle == 2500);
}
