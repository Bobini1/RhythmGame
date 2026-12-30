#include "FileWatch.h"
#include "Rg.h"
#include "providers/AvatarImageProvider.h"
#include "providers/IniImageProvider.h"
#include "providers/LiveImages.h"
#include "themes/AssetWatcher.h"
#include "themes/ScanThemes.h"
#include "themes/Themes.h"
#include "themes/lr2/Lr2SkinModel.h"
#include "themes/lr2/Lr2FontCache.h"
#include "platform/FileQuery.h"
#include "support/QStringToPath.h"
#include "audio/AudioEngine.h"
#include "audio/AudioPlayer.h"
#include "profiles/ProfileList.h"
#include "profiles/SerializeConfig.h"
#include "db/DefineDb.h"
#include "library/SongAssetStore.h"
#include <QNetworkAccessManager>

#include <catch2/catch_test_macros.hpp>
#include <QBuffer>
#include <QDataStream>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QQuickWindow>
#include <QQuickItem>
#include <QQmlComponent>
#include <QSaveFile>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {
class UnrelatedImage final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QUrl source READ source CONSTANT)
    Q_PROPERTY(QSize sourceSize MEMBER size CONSTANT)

  public:
    QSize size;
    mutable int reads = 0;
    auto source() const -> QUrl
    {
        ++reads;
        return QUrl("qrc:/unrelated.png");
    }
};

struct FileQueryHost
{
    platform::FileQuery files;
    qml::Rg rg{ nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                &files,  nullptr, nullptr, nullptr, nullptr, nullptr,
                nullptr, nullptr, nullptr, nullptr, nullptr };
    qml::Rg* previous = std::exchange(qml::Rg::instance, &rg);
    ~FileQueryHost() { qml::Rg::instance = previous; }
};

void
save(const QString& path,
     const QByteArray& data,
     const QDateTime& modified = {})
{
    INFO(path.toStdString());
    REQUIRE(QTest::qWaitFor(
      [&] {
          QSaveFile file(path);
          return file.open(QIODevice::WriteOnly) &&
                 file.write(data) == data.size() &&
                 (!modified.isValid() ||
                  (file.flush() &&
                   file.setFileTime(modified,
                                    QFileDevice::FileModificationTime))) &&
                 file.commit();
      },
      1000));
}

void
image(const QString& path, int width)
{
    QImage pixels(width, 12, QImage::Format_ARGB32_Premultiplied);
    pixels.fill(Qt::red);
    QBuffer png;
    REQUIRE(png.open(QIODevice::WriteOnly));
    REQUIRE(pixels.save(&png, "PNG"));
    save(path, png.data());
}

void
sound(const QString& path, quint32 frames)
{
    const auto dataBytes = frames * 4U;
    QByteArray bytes;
    QDataStream out(&bytes, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    out.writeRawData("RIFF", 4);
    out << dataBytes + 36U;
    out.writeRawData("WAVEfmt ", 8);
    out << quint32{ 16 } << quint16{ 1 } << quint16{ 2 } << quint32{ 48000 }
        << quint32{ 192000 } << quint16{ 4 } << quint16{ 16 };
    out.writeRawData("data", 4);
    out << dataBytes;
    bytes.append(QByteArray(dataBytes, 0));
    save(path, bytes);
}
}

TEST_CASE("A same-size avatar replacement bypasses stale pixmap data",
          "[AssetReload]")
{
    QTemporaryDir directory;
    REQUIRE(QDir().mkpath(directory.filePath("avatars")));
    const auto path = directory.filePath("avatars/avatar.bmp");
    QImage pixels(5, 5, QImage::Format_RGB32);
    pixels.fill(Qt::red);
    REQUIRE(pixels.save(path));
    const auto time = QFileInfo(path).lastModified();
    qml::providers::AvatarImageProvider avatars(
      { support::qStringToPath(directory.path()) });
    auto color = [&](const QString& id) {
        return avatars.requestPixmap(id, nullptr, {})
          .toImage()
          .pixelColor(0, 0);
    };
    REQUIRE(color("avatar.bmp") == QColor(Qt::red));
    pixels.fill(Qt::blue);
    REQUIRE(pixels.save(path));
    QFile file(path);
    REQUIRE(file.open(QIODevice::ReadWrite));
    REQUIRE(file.setFileTime(time, QFileDevice::FileModificationTime));
    file.close();
    CHECK(color("avatar.bmp?_rg=1") == QColor(Qt::blue));
}

TEST_CASE("Image edits reuse the consumer index until a new image loads",
          "[AssetReload][ImageIndex]")
{
    QTemporaryDir directory;
    const auto file = directory.filePath("art.png");
    image(file, 8);
    image(directory.filePath("other.png"), 6);
    QQmlEngine engine;
    qml::providers::enableLiveImages(engine, { directory.path() }, {});
    QQmlComponent component(&engine);
    component.setData(R"(
import QtQuick
Image {
    property bool other: false
    source: other ? "other.png" : "art.png"
})",
                      QUrl::fromLocalFile(directory.filePath("ImageUse.qml")));
    REQUIRE(component.isReady());
    QQuickWindow window;
    auto create = [&] {
        std::unique_ptr<QQuickItem> item(
          qobject_cast<QQuickItem*>(component.create()));
        REQUIRE(item);
        item->setParentItem(window.contentItem());
        return item;
    };
    auto original = create();
    UnrelatedImage unrelated;
    unrelated.setParent(original.get());
    QQmlEngine::setContextForObject(&unrelated, qmlContext(original.get()));
    QCoreApplication::processEvents();
    image(file, 10);
    REQUIRE(QTest::qWaitFor([&] { return original->implicitWidth() == 10; }));
    const auto reads = unrelated.reads;
    REQUIRE(reads > 0);
    image(file, 12);
    REQUIRE(QTest::qWaitFor([&] { return original->implicitWidth() == 12; }));
    CHECK(unrelated.reads == reads);

    auto added = create();
    CHECK(added->implicitWidth() == 12);
    image(file, 14);
    REQUIRE(QTest::qWaitFor([&] {
        return original->implicitWidth() == 14 && added->implicitWidth() == 14;
    }));
    original->setProperty("other", true);
    const auto afterCreation = unrelated.reads;
    image(file, 16);
    REQUIRE(QTest::qWaitFor([&] { return added->implicitWidth() == 16; }));
    CHECK(original->implicitWidth() == 6);
    CHECK(unrelated.reads == afterCreation);
    added.reset();
    original->setProperty("other", false);
    image(file, 18);
    REQUIRE(QTest::qWaitFor([&] { return original->implicitWidth() == 18; }));
}

TEST_CASE("Live images keep bindings and publish valid sprite sheets",
          "[AssetReload][ImageIndex]")
{
    QTemporaryDir directory;
    const auto root = directory.filePath("Art #1");
    REQUIRE(QDir().mkpath(root));
    const auto png = root + "/sheet.png";
    const auto ini = png + ".ini";
    image(png, 9);
    image(root + "/other.png", 7);
    const auto folder = root + "/folder.ini";
    save(folder, "[General]\nnote_1=@Rect(0 0 2 3)\nnote_2=@Rect(0 3 6 3)\n");
    QQmlEngine engine;
    auto* provider = new qml::providers::IniImageProvider;
    engine.addImageProvider("ini", provider);
    qml::providers::enableLiveImages(engine, { root }, {});
    QQmlComponent component(&engine);
    component.setData(R"(
import QtQuick
import RhythmGameQml
Item {
    id: screen
    required property string folder
    property bool other: false
    property alias fileWidth: ordinary.implicitWidth
    property alias cropWidth: crop.implicitWidth
    property alias cropUrl: crop.source
    property alias otherCropWidth: inherited.implicitWidth
    property alias otherCropUrl: inherited.source
    property alias secondWidth: second.implicitWidth
    property alias secondUrl: second.source
    property int cycle: Number(sheet.animation.cycle || 0)
    SpriteSheet { id: sheet; source: screen.folder + "/sheet.png" }
    Image { id: ordinary; source: screen.other ? "other.png" : "sheet.png" }
    Image { id: crop; source: QmlUtils.atlasPrefix(sheet.source + "/") + "note_1" }
    Image { id: inherited; source: QmlUtils.atlasPrefix(screen.folder + "/other.png/") + "note_1" }
    Image { id: second; source: QmlUtils.atlasPrefix(screen.folder + "/other.png/") + "note_2" }
})",
                      QUrl::fromLocalFile(root + "/Screen.qml"));
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    QQuickWindow window;
    auto screen = std::unique_ptr<QObject>{
        component.createWithInitialProperties({ { "folder", root } })
    };
    REQUIRE(screen);
    qobject_cast<QQuickItem*>(screen.get())
      ->setParentItem(window.contentItem());
    auto width = [&](const char* name) {
        return screen->property(name).toInt();
    };
    REQUIRE(width("fileWidth") == 9);
    REQUIRE(width("cropWidth") == 2);
    REQUIRE(width("otherCropWidth") == 2);
    REQUIRE(width("secondWidth") == 6);
    QCoreApplication::processEvents();
    image(png, 15);
    save(
      ini,
      "[General]\nnote_1=@Rect(0 0 4 3)\n[Animation]\ncycle=1500\nframes=2\n");
    REQUIRE(QTest::qWaitFor(
      [&] {
          return width("fileWidth") == 15 && width("cropWidth") == 4 &&
                 width("cycle") == 1500;
      },
      4000));
    screen->setProperty("other", true);
    CHECK(width("fileWidth") == 7);
    screen->setProperty("other", false);
    CHECK(width("fileWidth") == 15);

    // Neither timing nor a shadowed folder edit should invalidate this image.
    const auto cropUrl = screen->property("cropUrl").toUrl();
    const auto savedTime = QFileInfo(ini).lastModified();
    // Set the timestamp before the rename. Otherwise the watcher might see
    // a transient change and miss the preserved-timestamp case entirely.
    save(
      ini,
      "[General]\nnote_1=@Rect(0 0 4 3)\n[Animation]\ncycle=1200\nframes=2\n",
      savedTime);
    REQUIRE(QTest::qWaitFor([&] { return width("cycle") == 1200; }, 3000));
    const auto secondUrl = screen->property("secondUrl").toUrl();
    save(folder, "[General]\nnote_1=@Rect(0 0 3 3)\nnote_2=@Rect(0 3 6 3)\n");
    REQUIRE(
      QTest::qWaitFor([&] { return width("otherCropWidth") == 3; }, 3000));
    CHECK(screen->property("cropUrl").toUrl() == cropUrl);
    CHECK(width("cropWidth") == 4);
    CHECK(screen->property("secondUrl").toUrl() == secondUrl);

    // A move with no size change affects only that crop. New pixels affect
    // both.
    const auto otherUrl = screen->property("otherCropUrl").toUrl();
    save(folder, "[General]\nnote_1=@Rect(0 0 3 3)\nnote_2=@Rect(1 3 6 3)\n");
    REQUIRE(QTest::qWaitFor(
      [&] { return screen->property("secondUrl").toUrl() != secondUrl; }));
    CHECK(screen->property("otherCropUrl").toUrl() == otherUrl);
    const auto movedUrl = screen->property("secondUrl").toUrl();
    image(root + "/other.png", 9);
    REQUIRE(QTest::qWaitFor([&] {
        return screen->property("secondUrl").toUrl() != movedUrl &&
               screen->property("otherCropUrl").toUrl() != otherUrl;
    }));

    // A repaired layout needs the replacement pixels, even though the
    // first attempt to publish them failed.
    image(png, 18);
    save(ini, "[General]\nnote_1=@Rect(0 0 88 3)\n");
    REQUIRE(QTest::qWaitFor([&] { return width("fileWidth") == 18; }, 3000));
    QTest::qWait(200);
    CHECK(width("cropWidth") == 4);
    CHECK(width("cycle") == 1200);
    save(
      ini,
      "[General]\nnote_1=@Rect(0 0 17 3)\n[Animation]\ncycle=800\nframes=3\n");
    REQUIRE(QTest::qWaitFor(
      [&] { return width("cropWidth") == 17 && width("cycle") == 800; }, 3000));
    REQUIRE(QFile::remove(ini));
    REQUIRE(QTest::qWaitFor(
      [&] { return width("cropWidth") == 3 && width("cycle") == 0; }, 3000));
    save(ini, "[General]\nnote_1=@Rect(0 0 5 3)\n");
    REQUIRE(QTest::qWaitFor([&] { return width("cropWidth") == 5; }, 3000));
}

TEST_CASE(
  "Theme discovery and selectors follow additions, broken saves and removal",
  "[AssetReload]")
{
    QTemporaryDir directory;
    const auto root = support::qStringToPath(directory.path());
    const auto initial = directory.filePath("Default");
    REQUIRE(QDir().mkpath(initial));
    save(initial + "/main.qml", "import QtQuick\nItem {}");
    save(initial + "/theme.json", R"({"scripts":{"main":"main.qml"}})");
    QSet<QString> dependencies;
    themes::Themes catalog(themes::scanThemes(root, {}, &dependencies));
    catalog.watch(root, {}, dependencies);
    platform::FileQuery files;
    auto* listing = files.files(initial, { "*.png" });
    const auto extra = directory.filePath("Extra");
    REQUIRE(QDir().mkpath(extra));
    image(initial + "/new.png", 8);
    save(extra + "/entry.qml", "import QtQuick\nItem {}");
    save(extra + "/theme.json", R"({"scripts":{"select":"entry.qml"}})");
    REQUIRE(QTest::qWaitFor(
      [&] {
          return catalog.catalog().contains("Extra") &&
                 listing->files().contains("new.png");
      },
      4000));
    save(extra + "/theme.json", "{");
    QTest::qWait(350);
    CHECK(catalog.catalog().contains("Extra"));
    save(extra + "/theme.json", R"({"scripts":{"k7":"entry.qml"}})");
    REQUIRE(QTest::qWaitFor(
      [&] {
          return catalog.catalog().value("Extra").getScreens().contains("k5");
      },
      3000));
    REQUIRE(QFile::remove(extra + "/theme.json"));
    REQUIRE(QFile::remove(extra + "/entry.qml"));
    REQUIRE(QDir().rmdir(extra));
    REQUIRE(QTest::qWaitFor(
      [&] { return !catalog.catalog().contains("Extra"); }, 3000));
}

TEST_CASE("Shared watches follow a missing directory and release each owner",
          "[AssetReload]")
{
    QTemporaryDir directory;
    const auto folder = directory.filePath("images");
    const auto file = folder + "/folder.ini";
    auto& watcher = themes::AssetWatcher::instance();
    QSet<QString> changed;
    QObject owner;
    QObject::connect(&watcher,
                     &themes::AssetWatcher::changed,
                     &owner,
                     [&](const QSet<QString>& paths) { changed.unite(paths); });
    auto received = [&](const QString& path) {
        return QTest::qWaitFor([&] { return changed.contains(path); }, 3000);
    };
    watcher.watch(&owner, file);
    {
        QObject other;
        watcher.replace(&other, { folder, file });
        REQUIRE(QDir().mkpath(folder));
        save(file, "[General]\nnote=@Rect(0 0 1 1)\n");
        REQUIRE(received(file));
        CHECK(changed.contains(folder));
    }

    changed.clear();
    REQUIRE(QFile::remove(file));
    REQUIRE(received(file));
    changed.clear();
    save(file, "[General]\nnote=@Rect(0 0 2 2)\n");
    REQUIRE(received(file));
    CHECK_FALSE(changed.contains(folder));

    watcher.replace(&owner, { folder });
    changed.clear();
    REQUIRE(QFile::remove(file));
    REQUIRE(received(folder));
    CHECK_FALSE(changed.contains(file));
}

TEST_CASE("Image choices track the selected filename across directory edits",
          "[AssetReload][ImageChoices]")
{
    QTemporaryDir directory;
    const auto folder = directory.filePath("images/notes/");
    REQUIRE(QDir().mkpath(folder));
    image(folder + "b.png", 4);
    image(folder + "c.png", 6);
    FileQueryHost hostServices;
    QQmlEngine engine;
    QQmlComponent sample(&engine);
    sample.setData(
      R"(
import QtQuick
Item {
    id: root
    required property string rootUrl
    property string notes: "c.png"
    ImageSelection {
        propertyId: "notes"
        src: root
    }
}
)",
      QUrl::fromLocalFile(QString::fromUtf8(RHYTHMGAME_SOURCE_DIR) +
                          "/share/RhythmGame/themes/Default/scripts/gameplay/"
                          "popups/ChoiceTest.qml"));
    INFO(sample.errorString().toStdString());
    REQUIRE(sample.isReady());
    const std::unique_ptr<QObject> host(sample.createWithInitialProperties(
      { { "rootUrl", directory.path() + "/" } }));
    REQUIRE(host);
    auto* grid = host->findChild<QObject*>("imageChoices");
    REQUIRE(grid);
    const auto highlighted = [&] {
        return grid->property("files").toStringList().value(
          grid->property("currentIndex").toInt());
    };
    REQUIRE(host->property("notes") == "c.png");
    REQUIRE(highlighted() == "c.png");
    image(folder + "a.png", 5);
    REQUIRE(
      QTest::qWaitFor([&] { return grid->property("count") == 3; }, 3000));
    CHECK(host->property("notes") == "c.png");
    CHECK(highlighted() == "c.png");
    REQUIRE(host->setProperty("notes", "b.png"));
    CHECK(highlighted() == "b.png");
    // Grid delegates decode on a worker that can briefly hold the file.
    REQUIRE(
      QTest::qWaitFor([&] { return QFile::remove(folder + "a.png"); }, 1000));
    REQUIRE(
      QTest::qWaitFor([&] { return grid->property("count") == 2; }, 3000));
    CHECK(host->property("notes") == "b.png");
    CHECK(highlighted() == "b.png");
}

TEST_CASE("A busy directory cannot starve independent edits",
          "[AssetReload][FileWatch]")
{
    QTemporaryDir directory;
    const auto file = directory.filePath("screen.qml");
    const auto busy = directory.filePath("busy.log");
    save(file, "old");
    save(busy, "0");
    auto& watcher = themes::AssetWatcher::instance();
    QObject owner;
    watcher.replace(&owner, { file, busy });
    bool received = false;
    QObject::connect(
      &watcher,
      &themes::AssetWatcher::changed,
      &owner,
      [&](const QSet<QString>& paths) { received |= paths.contains(file); });
    save(file, "new");
    for (int i = 0; i < 30 && !received; ++i) {
        save(busy, QByteArray::number(i));
        QTest::qWait(50);
    }
    CHECK(received);
}

#ifdef Q_OS_WIN
TEST_CASE("Windows aliases share a watch without losing either subscriber",
          "[AssetReload][FileWatch]")
{
    QTemporaryDir directory;
    const auto file = directory.filePath("Help.txt");
    const auto alias = directory.filePath("HELP.TXT");
    save(file, "0");
    if (!QFileInfo::exists(alias)) {
        SKIP("Case-sensitive filesystem");
    }
    auto& watcher = themes::AssetWatcher::instance();
    QObject owner;
    QSet<QString> changed;
    QObject::connect(&watcher,
                     &themes::AssetWatcher::changed,
                     &owner,
                     [&](const QSet<QString>& paths) { changed.unite(paths); });
    watcher.watch(&owner, alias);
    {
        QObject other;
        watcher.watch(&other, file);
        save(file, "1");
        REQUIRE(QTest::qWaitFor(
          [&] { return changed.contains(file) && changed.contains(alias); },
          2000));
    }
    changed.clear();
    save(file, "2");
    REQUIRE(QTest::qWaitFor([&] { return changed.contains(alias); }, 2000));
    CHECK_FALSE(changed.contains(file));
}
#endif

TEST_CASE("Open LR2 help follows its CSV slot and edits to the current file",
          "[AssetReload][HelpReload]")
{
    QTemporaryDir directory;
    const auto header = directory.filePath("select.lr2skin");
    const auto csv = directory.filePath("select.csv");
    const auto file = directory.filePath("main.txt");
    save(header,
         "#INFORMATION,5,Test,Test\n#ENDOFHEADER\n#INCLUDE,select.csv\n");
    save(csv, "#HELPFILE,other.txt\n#HELPFILE,missing.txt\n");
    FileQueryHost hostServices;
    QQmlEngine engine;
    themes::lr2::Lr2SkinModel model;
    model.setCsvPath(header);
    QQmlComponent component(&engine);
    component.setData(R"(
import QtQuick
import RhythmGameQml.Lr2
Lr2ReadmeState {
    host: null
    skinHeight: 40
    required property var model
    helpFiles: model.helpFiles
    Component.onCompleted: openHelpFile(1)
})",
                      {});
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    const std::unique_ptr<QObject> dialog(component.createWithInitialProperties(
      { { "model", QVariant::fromValue(&model) } }));
    REQUIRE(dialog);
    const auto* textFile = dialog->findChild<qml::FileWatch*>();
    REQUIRE(textFile);
    const auto watchedPath = [&] {
        return textFile->property("path").toString();
    };
    const auto text = [&] { return dialog->property("text").toString(); };
    CHECK(watchedPath() == directory.filePath("missing.txt"));
    REQUIRE(text().endsWith("missing.txt"));
    dialog->setProperty("skinTime", 2000);
    save(csv, "#HELPFILE,other.txt\n#HELPFILE,main.txt\n");
    REQUIRE(QTest::qWaitFor([&] { return model.helpFiles().value(1) == file; },
                            4000));
    CHECK(watchedPath() == file);
    REQUIRE(text().endsWith("main.txt"));
    save(file, "one\ntwo\nthree\nfour");
    REQUIRE(QTest::qWaitFor([&] { return text().endsWith("four"); }, 3000));
    dialog->setProperty("offsetY", -18);
    save(file, "one\ntwo\nthree\nfive");
    REQUIRE(QTest::qWaitFor([&] { return text().endsWith("five"); }, 3000));
    CHECK(dialog->property("offsetY").toInt() == -18);
    save(file, "short");
    REQUIRE(QTest::qWaitFor([&] { return text() == "short"; }, 3000));
    CHECK(dialog->property("offsetY").toInt() == 0);
    CHECK(dialog->property("startSkinTime").toInt() == 0);
    REQUIRE(QFile::remove(file));
    REQUIRE(QTest::qWaitFor([&] { return text().endsWith("main.txt"); }, 3000));
    save(csv, "#HELPFILE,other.txt\n");
    REQUIRE(
      QTest::qWaitFor([&] { return dialog->property("mode") == 0; }, 3000));
    CHECK(watchedPath().isEmpty());
    CHECK(text().isEmpty());
}

TEST_CASE("LR2 recompiles nested includes and keeps scene timing",
          "[AssetReload]")
{
    QTemporaryDir directory;
    const auto root = directory.filePath("main.lr2skin");
    const auto leaf = directory.filePath("child.csv");
    save(root, "#INFORMATION,4,Test,Test\n#ENDOFHEADER\n#INCLUDE,items.csv\n");
    save(directory.filePath("items.csv"), "#INCLUDE,child.csv\n");
    save(leaf, "#JUDGETIMER,1\n#FADEOUT,140\n");
    themes::lr2::Lr2SkinModel model;
    model.setCsvPath(root);
    REQUIRE(model.judgeTimer() == 1);
    save(leaf, "#JUDGETIMER,2\n#FADEOUT,230\n");
    REQUIRE(QTest::qWaitFor([&] { return model.judgeTimer() == 2; }, 4000));
    CHECK(model.fadeOut() == 140);
    // Change options in the same event delivery that starts the failed
    // compile, before its worker can publish on the application thread.
    QSignalSpy applied(&model, &themes::lr2::Lr2SkinModel::skinLoaded);
    const auto edit = QObject::connect(&themes::AssetWatcher::instance(),
                                       &themes::AssetWatcher::changed,
                                       &model,
                                       [&](const QSet<QString>& paths) {
                                           if (paths.contains(leaf)) {
                                               model.setSettingValues(
                                                 { { "value", "changed" } });
                                           }
                                       });
    REQUIRE(QFile::remove(leaf));
    REQUIRE(applied.wait(4000));
    QObject::disconnect(edit);
    CHECK(model.settingValues().value("value") == "changed");
    CHECK(model.judgeTimer() == 2);
    save(leaf, "#JUDGETIMER,3\n");
    REQUIRE(QTest::qWaitFor([&] { return model.judgeTimer() == 3; }, 4000));
    save(leaf, "#INCLUDE,items.csv\n#JUDGETIMER,4\n");
    QTest::qWait(350);
    CHECK(model.judgeTimer() == 3);
    save(leaf, "#JUDGETIMER,4\n");
    save(leaf, "#JUDGETIMER,5\n");
    REQUIRE(QTest::qWaitFor([&] { return model.judgeTimer() == 5; }, 4000));
    CHECK(model.fadeOut() == 140);
}

TEST_CASE("Local audio reload restarts loops and preserves one-shot playback",
          "[AssetReload][AudioReload]")
{
    QTemporaryDir directory;
    const auto stem = directory.filePath("sound");
    sound(stem + ".wav", 48000);
    audio::AudioEngine engine;
    const auto old = audio::AudioPlayer::engine;
    audio::AudioPlayer::engine = &engine;
    const auto restore = qScopeGuard([&] { audio::AudioPlayer::engine = old; });
    audio::AudioPlayer player;
    player.setSource(stem);
    REQUIRE(player.isLoaded());

    SECTION("a one-shot finishes before the replacement is played")
    {
        player.play();
        QSignalSpy changes(&player, &audio::AudioPlayer::playingChanged);
        sound(stem + ".wav", 14400);
        REQUIRE(QTest::qWaitFor([&] { return !player.isPlaying(); }, 3000));
        CHECK(changes.count() == 1);
        CHECK(player.getLength() > 0.99F);
        player.play();
        CHECK(player.getLength() > 0.29F);
        CHECK(player.getLength() < 0.31F);
    }

    SECTION("overlapping effects keep their source while a loop reloads")
    {
        REQUIRE(player.playOverlapping());
        sound(stem + ".wav", 9600);
        REQUIRE(
          QTest::qWaitFor([&] { return player.getLength() < 0.21F; }, 3000));
        CHECK(player.getLength() > 0.19F);
        CHECK_FALSE(player.isPlaying());
        REQUIRE(player.playOverlapping());
        save(stem + ".wav", "bad");
        QTest::qWait(350);
        CHECK(player.getLength() > 0.19F);
        sound(stem + ".wav", 24000);
        REQUIRE(
          QTest::qWaitFor([&] { return player.getLength() > 0.49F; }, 3000));
        player.setLooping(true);
        player.play();
        QSignalSpy changes(&player, &audio::AudioPlayer::playingChanged);
        save(stem + ".wav", "bad");
        QTest::qWait(350);
        CHECK(player.isPlaying());
        CHECK(player.getLength() > 0.49F);
        REQUIRE(player.playOverlapping());
        sound(stem + ".wav", 14400);
        REQUIRE(
          QTest::qWaitFor([&] { return player.getLength() < 0.31F; }, 3000));
        CHECK(player.getLength() > 0.29F);
        CHECK(player.isPlaying());
        CHECK(player.isLooping());
        CHECK(changes.isEmpty());
    }
}

TEST_CASE("A beatoraja JSON repair replaces the last valid definition",
          "[AssetReload]")
{
    QTemporaryDir directory;
    const auto path = directory.filePath("play.json");
    const auto skin = [](int timer) {
        return QByteArray(R"({"type":4,"name":"Probe","judgetimer":)") +
               QByteArray::number(timer) +
               R"(,"note":{"dst":[{},{},{},{},{},{},{},{},{}],"note":[1,2,3,4,5,6,7,8,9]}})";
    };
    save(path, skin(1));
    themes::lr2::Lr2SkinModel model;
    model.setCsvPath(path);
    REQUIRE(model.judgeTimer() == 1);
    save(path, "{");
    QTest::qWait(350);
    CHECK(model.judgeTimer() == 1);
    save(path, skin(2));
    REQUIRE(QTest::qWaitFor([&] { return model.judgeTimer() == 2; }, 4000));
}

TEST_CASE("LR2 font pages and definitions retire after readers release them",
          "[AssetReload]")
{
    QTemporaryDir directory;
    const auto font = directory.filePath("tiny.lr2font");
    const auto page = directory.filePath("page.png");
    image(page, 8);
    save(font, "#S,12\n#T,0,page.png\n#R,65,0,0,0,3,12\n");
    auto& cache = themes::lr2::Lr2FontCache::instance();
    cache.enableReload();
    const auto original = cache.load(font);
    REQUIRE(original);
    REQUIRE(original->textures.front().width() == 8);
    QCoreApplication::processEvents();
    image(page, 14);
    REQUIRE(QTest::qWaitFor(
      [&] { return cache.load(font)->textures.front().width() == 14; }, 4000));
    CHECK(original->textures.front().width() == 8);
    save(font, "#S,24\n#T,0,page.png\n#R,65,0,0,0,3,12\n");
    REQUIRE(
      QTest::qWaitFor([&] { return cache.load(font)->height == 24; }, 3000));
    CHECK(original->height == 12);
}

TEST_CASE(
  "The open editor and new profiles share the reloaded settings definition",
  "[AssetReload][SettingsEditor]")
{
    QTemporaryDir directory;
    const auto path = directory.filePath("themes/Default");
    REQUIRE(QDir().mkpath(path));
    const auto root = support::qStringToPath(directory.path());
    save(path + "/theme.json",
         R"({"scripts":{"k7":"game.qml"},"settings":{"k7":"./options.json"}})");
    save(path + "/game.qml", "import QtQuick\nItem {}");
    save(
      path + "/options.json",
      R"({"items":[{"id":"size","name":{"en":"Size"},"type":"range","min":1,"max":20,"default":5}]})");
    QSet<QString> dependencies;
    const auto original =
      themes::scanThemes(root / "themes", {}, &dependencies);
    REQUIRE(original.contains("Default"));
    themes::Themes catalog(original);
    catalog.watch(root / "themes", {}, dependencies);
    db::SqliteCppDb db(root / "songs.sqlite");
    db::defineDb(db);
    QNetworkAccessManager network;
    library::SongAssetStore assets;
    profiles::ProfileList profiles(root / "songs.sqlite",
                                   &db,
                                   original,
                                   root / "profiles",
                                   {},
                                   &network,
                                   &assets);
    QObject::connect(&catalog,
                     &themes::Themes::availableThemeFamiliesChanged,
                     &profiles,
                     [&] { profiles.reloadThemes(catalog.catalog()); });
    auto* player = profiles.getMainProfile();
    REQUIRE(player);
    QQmlEngine engine;
    app::Languages languages(original, &engine);
    platform::FileQuery files;
    qml::Rg rg{ nullptr, nullptr,    nullptr, nullptr,   nullptr, nullptr,
                &files,  &catalog,   nullptr, &profiles, nullptr, nullptr,
                nullptr, &languages, nullptr, nullptr,   &assets };
    auto* previous = std::exchange(qml::Rg::instance, &rg);
    const auto restore = qScopeGuard([&] { qml::Rg::instance = previous; });
    const auto editorUrl = QUrl::fromLocalFile(
      QString::fromUtf8(RHYTHMGAME_SOURCE_DIR) +
      "/share/RhythmGame/themes/Default/scripts/settings/ScreenSettings.qml");
    QQmlComponent component(&engine, editorUrl);
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    QQuickWindow window;
    std::unique_ptr<QQuickItem> editor(qobject_cast<QQuickItem*>(
      component.createWithInitialProperties({ { "screen", "k7" } })));
    REQUIRE(editor);
    editor->setParentItem(window.contentItem());
    editor->setWidth(900);
    const auto field = [&](const QString& name) -> QQuickItem* {
        QList<QQuickItem*> pending{ editor.get() };
        while (!pending.isEmpty()) {
            auto* item = pending.takeLast();
            if (item->property("id_") == name &&
                item->property("definition").isValid()) {
                return item;
            }
            pending.append(item->childItems());
        }
        return nullptr;
    };
    REQUIRE(QTest::qWaitFor([&] { return field("size"); }));
    CHECK(field("size")->property("name") == "Size");
    CHECK(field("size")->property("max").toInt() == 20);
    auto values = [](profiles::Profile* profile, const QString& mode) {
        auto* modes = profile->getVars()
                        ->getThemeVars()
                        ->value(mode)
                        .value<QQmlPropertyMap*>();
        REQUIRE(modes);
        auto* map = modes->value("Default").value<QQmlPropertyMap*>();
        REQUIRE(map);
        return map;
    };
    auto* map = values(player, "k7");
    map->insert("size", 9);
    emit map->valueChanged("size", 9);
    QSignalSpy changed(&catalog,
                       &themes::Themes::availableThemeFamiliesChanged);
    REQUIRE(QDir().mkpath(path + "/art"));
    image(path + "/art/first.png", 9);
    save(path + "/options.json",
         R"({"items":[{"type":"group","name":{"en":"Options"},"items":[
          {"id":"size","name":{"en":"Scale"},"type":"range","min":1,"max":30,"default":3},
          {"id":"show","name":{"en":"Show"},"type":"checkbox","default":true}]},
          {"id":"enabledFlag","name":{"en":"Enabled"},"type":"boolean","default":true},
          {"id":"tint","name":{"en":"Tint"},"type":"color","default":"#112233"},
          {"id":"title","name":{"en":"Title"},"type":"string","default":"Title"},
          {"id":"fontName","name":{"en":"Font"},"type":"font"},
          {"id":"art","name":{"en":"Image"},"type":"file","path":"art","filters":["*.png"]},
          {"id":"mode","name":{"en":"Mode"},"type":"choice","default":"a","choices":[
           {"value":"a","name":{"en":"First"}},{"value":"b","name":{"en":"Second"}}]},
          {"id":"hidden","name":{"en":"Hidden"},"type":"hidden"}]})");
    REQUIRE(changed.wait(3000));
    REQUIRE(QTest::qWaitFor([&] {
        return field("show") && field("size") && field("art") &&
               field("mode") && field("fontName") && field("title") &&
               field("enabledFlag") && field("tint");
    }));
    CHECK(field("size")->property("name") == "Scale");
    CHECK(field("size")->property("max").toInt() == 30);
    CHECK(field("show")->property("destination").value<QObject*>() ==
          values(player, "k7"));
    CHECK_FALSE(field("hidden"));
    CHECK(field("art")->property("themePath") == path);
    CHECK(field("mode")->property("default_") == "a");
    editor->setWidth(640);
    CHECK(values(player, "k7")->value("size").toInt() == 9);
    CHECK(values(player, "k7")->value("show").toBool());
    CHECK(values(player, "k5") == values(player, "k7"));
    REQUIRE(profiles.createProfile());
    CHECK(values(profiles.at(1), "k5")->value("size").toInt() == 3);
    CHECK(values(profiles.at(1), "k7")->value("show").toBool());
    const auto second = QFileInfo(profiles.at(1)->getPathQString())
                          .dir()
                          .filePath("Default-vars.json");
    REQUIRE(QTest::qWaitFor([&] { return QFileInfo::exists(second); }, 4000));
    save(second, R"({"k7":{"size":12}})");
    auto* alias = values(profiles.at(1), "k5");
    REQUIRE(QTest::qWaitFor([&] { return alias->value("size").toInt() == 12; },
                            4000));
    CHECK(values(player, "k7")->value("size").toInt() == 9);

    auto* reset = field("size")->findChild<QObject*>("resetSetting");
    REQUIRE(reset);
    REQUIRE(QMetaObject::invokeMethod(reset, "clicked"));
    CHECK(values(player, "k5")->value("size").toInt() == 3);
    CHECK(alias->value("size").toInt() == 12);

    save(path + "/options.json", R"({"items":[]})");
    REQUIRE(QTest::qWaitFor([&] { return !field("show"); }));
    save(path + "/custom.qml",
         "import QtQuick\nItem { objectName: 'customEditor' }");
    save(
      path + "/theme.json",
      R"({"scripts":{"k7":"game.qml"},"settingsScripts":{"k7":"custom.qml"}})");
    REQUIRE(QTest::qWaitFor(
      [&] { return editor->findChild<QObject*>("customEditor"); }));
    CHECK_FALSE(field("show"));
}

#ifdef Q_OS_WIN
TEST_CASE("A brief reader lock does not lose a pending profile save",
          "[AssetReload][ProfileReload]")
{
    QTemporaryDir directory;
    const auto path = directory.filePath("generalVars.json");
    save(path, "{}");
    QFile reader(path);
    REQUIRE(reader.open(QIODevice::ReadOnly));
    {
        profiles::ConfigWriter writer;
        writer.write(support::qStringToPath(path), { { "name", "Saved" } });
        QTest::qWait(30);
        reader.close();
    }
    CHECK(profiles::readJsonConfig(support::qStringToPath(path))["name"] ==
          "Saved");
}
#endif

TEST_CASE("Profile JSON edits update live bindings without echoing saves",
          "[AssetReload][ProfileReload]")
{
    QTemporaryDir directory;
    const auto root = support::qStringToPath(directory.path());
    db::SqliteCppDb db(root / "songs.sqlite");
    db::defineDb(db);
    QNetworkAccessManager network;
    library::SongAssetStore assets;
    const auto settings =
      themes::ThemeSettings::parse(root,
                                   QJsonDocument::fromJson(R"({"items":[
        {"id":"size","name":{"en":"Size"},"type":"range","min":1,"max":20,"default":5},
        {"id":"show","name":{"en":"Show"},"type":"checkbox","default":true},
        {"id":"color","name":{"en":"Color"},"type":"color","default":"#112233"},
        {"id":"layout","name":{"en":"Layout"},"type":"hidden"}
    ]})")
                                     .object());
    const themes::ThemeFamily family{
        directory.path(),
        { { "k7", themes::Screen({}, {}, settings, {}) },
          { "k5", themes::Screen({}, {}, settings, {}, true) } },
        {}
    };
    const QMap<QString, themes::ThemeFamily> families{ { "Default", family },
                                                       { "Other", family } };
    profiles::Profile player(root / "songs.sqlite",
                             root / "player/profile.sqlite",
                             families,
                             {},
                             &network,
                             &assets);
    const auto general = directory.filePath("player/generalVars.json");
    const auto config = directory.filePath("player/theme_config.json");
    const auto theme = directory.filePath("player/Default-vars.json");
    auto read = [](const QString& path) {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
    };
    REQUIRE(QTest::qWaitFor(
      [&] { return !read(general).isEmpty() && !read(theme).isEmpty(); },
      4000));

    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(R"(
import QtQml
QtObject {
    required property var player
    readonly property string name: player.vars.generalVars.name
    readonly property string selection: player.themeConfig.k7
    readonly property int size: player.vars.themeVars.k5.Default.size
    readonly property string tint: player.vars.themeVars.k7.Default.color
    readonly property int column: player.vars.themeVars.k7.Default.layout?.column ?? 0
    function edit() {
        player.vars.generalVars.name = "In game"
        player.themeConfig.k7 = "Default"
        player.vars.themeVars.k7.Default.show = false
    }
}
)",
                      {});
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    const auto view = std::unique_ptr<QObject>{
        component.createWithInitialProperties(
          { { "player", QVariant::fromValue(static_cast<QObject*>(&player)) } })
    };
    REQUIRE(view);
    REQUIRE(view->property("size").toInt() == 5);
    auto* vars = player.getVars();
    auto* generalVars = vars->getGeneralVars();
    QSignalSpy names(generalVars, &profiles::GeneralVars::nameChanged);
    QSignalSpy selections(player.getThemeConfig(),
                          &QQmlPropertyMap::valueChanged);
    QSignalSpy updates(view.get(), SIGNAL(sizeChanged()));
    const QByteArray manual =
      R"({"name":"Manual","noteOrderAlgorithm":"Mirror"})";
    const QByteArray screens = R"({"k7":"Other"})";
    const QByteArray values =
      R"({"k7":{"size":9,"layout":{"column":4}},"unused":{"keep":true}})";
    save(general, manual);
    save(config, screens);
    save(theme, values);
    REQUIRE(QTest::qWaitFor(
      [&] {
          return view->property("name") == "Manual" &&
                 view->property("selection") == "Other" &&
                 view->property("size").toInt() == 9;
      },
      4000));
    CHECK(generalVars->getNoteOrderAlgorithm() ==
          profiles::NoteOrderAlgorithm::Mirror);
    CHECK(view->property("column").toInt() == 4);
    QTest::qWait(450);
    CHECK(read(general) == manual);
    CHECK(read(config) == screens);
    CHECK(read(theme) == values);
    CHECK(selections.isEmpty());
    CHECK(updates.count() == 1);

    // A Windows reader can briefly block replacement of the selection file.
    // The QML edit and a concurrent catalog rescan must keep the new choice.
    QFile reader(config);
    REQUIRE(reader.open(QIODevice::ReadOnly));
    REQUIRE(QMetaObject::invokeMethod(view.get(), "edit"));
    player.reloadThemes(families);
    CHECK(view->property("selection") == "Default");
    reader.close();
    REQUIRE(QTest::qWaitFor(
      [&] {
          const auto data = QJsonDocument::fromJson(read(theme)).object();
          return read(general).contains("In game") &&
                 read(config).contains("Default") &&
                 data["k7"].toObject()["show"] == false &&
                 data["k7"].toObject()["size"].toInt() == 9 &&
                 data["unused"].toObject()["keep"].toBool();
      },
      4000));
    // The first save's notification must not undo the next unsaved edit.
    generalVars->setName("Latest");
    REQUIRE(
      QTest::qWaitFor([&] { return read(general).contains("Latest"); }, 4000));
    QTest::qWait(450);
    CHECK(names.count() == 3);
    CHECK(selections.count() == 1);
    CHECK(updates.count() == 1);
    // A write loop could rewrite identical bytes without changing a binding.
    const auto before = QFileInfo(general).lastModified();
    const auto selectionTime = QFileInfo(config).lastModified();
    const auto themeTime = QFileInfo(theme).lastModified();
    QTest::qWait(450);
    CHECK(QFileInfo(general).lastModified() == before);
    CHECK(QFileInfo(config).lastModified() == selectionTime);
    CHECK(QFileInfo(theme).lastModified() == themeTime);

    save(general, "{");
    save(config, R"({"k7":"Missing"})");
    save(theme, R"({"k7":{"size":500,"color":"#f2"}})");
    QTest::qWait(350);
    CHECK(view->property("name") == "Latest");
    CHECK(view->property("selection") == "Default");
    CHECK(view->property("size").toInt() == 9);
    CHECK(read(general) == "{");
    CHECK(view->property("tint") == "#112233");
    save(general, manual);
    save(config, screens);
    save(theme, R"({"k7":{"size":12}})");
    REQUIRE(QTest::qWaitFor(
      [&] {
          return view->property("name") == "Manual" &&
                 view->property("selection") == "Other" &&
                 view->property("size").toInt() == 12;
      },
      4000));
    auto external = QJsonDocument::fromJson(read(general)).object();
    external.insert("noteOrderAlgorithm", "Normal");
    // The game's 200 ms timer should commit before the editor's 150 ms
    // watcher notification. Both changes must reach disk and the live UI.
    generalVars->setName("Concurrent");
    QTest::qWait(120);
    save(general, QJsonDocument(external).toJson());
    REQUIRE(QTest::qWaitFor(
      [&] {
          const auto saved = QJsonDocument::fromJson(read(general)).object();
          return saved["name"] == "Concurrent" &&
                 saved["noteOrderAlgorithm"] == "Normal" &&
                 generalVars->getNoteOrderAlgorithm() ==
                   profiles::NoteOrderAlgorithm::Normal;
      },
      4000));
    CHECK(view->property("name") == "Concurrent");
    save(config, "{");
    player.reloadThemes(families);
    CHECK(view->property("selection") == "Other");
    CHECK(read(config) == "{");
    auto partial = families;
    partial["Default"] = themes::ThemeFamily{
        directory.path(), { { "main", themes::Screen({}, {}, {}, {}) } }, {}
    };
    player.reloadThemes(partial);
    CHECK(view->property("size").toInt() == 12);
}

TEST_CASE("A broken legacy header keeps the user override until actual removal",
          "[AssetReload]")
{
    QTemporaryDir directory;
    const auto root = support::qStringToPath(directory.path());
    const auto base = directory.filePath("bundled/Wmix");
    const auto overlay = directory.filePath("user/Wmix");
    const auto header = overlay + "/select.lr2skin";
    const auto key = QStringLiteral("Example (select.lr2skin)");
    const QByteArray start = "#INFORMATION,5,Example,Maker\n";
    for (const auto& folder : { base, overlay }) {
        REQUIRE(QDir().mkpath(folder));
        save(folder + "/select.lr2skin", start + "#ENDOFHEADER\n");
    }
    QSet<QString> paths;
    themes::Themes catalog(
      themes::scanThemes(root / "bundled", root / "user", &paths));
    catalog.watch(root / "bundled", root / "user", paths);
    auto active = [&] { return catalog.catalog().value(key).getPath(); };
    REQUIRE(active() == overlay);
    save(header, "#INFO");
    QTest::qWait(350);
    CHECK(active() == overlay);
    save(header, start + "#CUSTOMFILE,Notes,notes/\n");
    QTest::qWait(350);
    CHECK(active() == overlay);
    const auto settings = [&] {
        return catalog.catalog()
          .value(key)
          .getScreens()
          .value("select")
          .getSettingsData();
    };
    CHECK_FALSE(settings().contains("Notes"));
    save(header, start + "#CUSTOMFILE,Notes,notes/*.png\n#ENDOFHEADER\n");
    REQUIRE(
      QTest::qWaitFor([&] { return settings().contains("Notes"); }, 3000));
    REQUIRE(QFile::remove(header));
    REQUIRE(QTest::qWaitFor([&] { return active() == base; }, 3000));
}

TEST_CASE("A user override can be installed, repaired and removed",
          "[AssetReload]")
{
    QTemporaryDir directory;
    const auto base = directory.filePath("bundled/Default");
    const auto overlay = directory.filePath("user/Default");
    const auto root = support::qStringToPath(directory.path());
    const auto manifest = R"({"scripts":{"main":"./entry.qml"}})";
    REQUIRE(QDir().mkpath(base));
    save(base + "/entry.qml", "import QtQuick\nItem {}");
    save(base + "/theme.json", manifest);
    QSet<QString> paths;
    themes::Themes catalog(
      themes::scanThemes(root / "bundled", root / "user", &paths));
    catalog.watch(root / "bundled", root / "user", paths);
    auto active = [&] { return catalog.catalog().value("Default").getPath(); };
    REQUIRE(active() == base);
    REQUIRE(QDir().mkpath(overlay));
    save(overlay + "/theme.json", manifest);
    QTest::qWait(350);
    CHECK(active() == base);
    save(overlay + "/entry.qml", "import QtQuick\nItem {}");
    REQUIRE(QTest::qWaitFor([&] { return active() == overlay; }, 3000));
    save(overlay + "/theme.json", "{");
    QTest::qWait(350);
    CHECK(active() == overlay);
    save(overlay + "/theme.json", manifest);
    REQUIRE(QFile::remove(overlay + "/theme.json"));
    REQUIRE(QTest::qWaitFor([&] { return active() == base; }, 3000));
}

#include "AssetReload.test.moc"
