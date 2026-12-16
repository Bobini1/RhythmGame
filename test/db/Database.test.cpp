#include "db/SqliteCppDb.h"
#include "charts/ChartData.h"
#include "library/ChartFolderModel.h"
#include "library/RootSongFoldersConfig.h"
#include "library/SongDirectoryFilePathFetcher.h"
#include "library/SongFolderFactory.h"
#include "charts/ChartDataFactory.h"
#include "db/DefineDb.h"
#include "library/SongAssetStore.h"
#include "support/QStringToPath.h"
#include "support/Version.h"
#include "support/FolderName.h"
#include "support/Compress.h"
#include "platform/FileQuery.h"
#include <QMetaProperty>

#include <QCoreApplication>
#include <QTemporaryDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QScopeGuard>
#include <QThread>
#include <QThreadPool>
#include <QTest>
#include <future>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/catch_test_macros.hpp>

namespace {
struct Catalog
{
    QTemporaryDir directory;
    db::SqliteCppDb database{ support::qStringToPath(
      directory.filePath("songs.sqlite")) };

    Catalog()
    {
        if (QCoreApplication::instance() == nullptr) {
            static int argc = 1;
            static char name[] = "Database.test";
            static char* argv[] = { name, nullptr };
            static QCoreApplication application(argc, argv);
        }
        db::defineDb(database);
    }

    void save(const QString& path, int directoryId)
    {
        const charts::ChartDataFactory factory;
        auto components = factory.loadChartData(
          "#PLAYER 1\n#TITLE Test\n#ARTIST Test\n#BPM 120\n#00111:0100\n",
          support::qStringToPath(path),
          [](auto) { return 1; },
          directoryId);
        components.chartData->save(database);
    }
};

void
deleteCharts(const QVariantList& charts)
{
    for (const auto& chart : charts) {
        if (chart.canConvert<charts::ChartData*>()) {
            delete chart.value<charts::ChartData*>();
        }
    }
}

TEST_CASE("Asynchronous search cancels stale work and returns usable charts on "
          "the application thread",
          "[Database][search]")
{
    Catalog catalog;
    catalog.database.execute(
      "INSERT INTO parent_dir(id,parent_dir,dir) VALUES (1,NULL,'C:/songs/')");
    catalog.save("C:/songs/one.bms", 1);
    library::SongFolderFactory folders(&catalog.database);
    std::unique_ptr<support::PendingReply> cancelled(
      folders.searchAsync("Test"));
    cancelled->cancel();
    std::unique_ptr<support::PendingReply> reply(folders.searchAsync("Test"));
    REQUIRE(QTest::qWaitFor([&] { return reply->isResultAvailable(); }, 5000));
    CHECK(cancelled->isResultAvailable());
    CHECK_FALSE(cancelled->isSuccessful());
    CHECK_FALSE(cancelled->value().isValid());
    REQUIRE(reply->isSuccessful());
    const auto rows = reply->value().toList();
    const auto cleanup = qScopeGuard([&] { deleteCharts(rows); });
    REQUIRE(rows.size() == 1);
    auto* chart = rows.first().value<charts::ChartData*>();
    REQUIRE(chart);
    CHECK(chart->thread() == QThread::currentThread());
    const auto copy = chart->clone();
    CHECK_FALSE(copy->getBpmChanges().isEmpty());
    CHECK_FALSE(copy->getHistogramData().isEmpty());
    CHECK(copy->toJson() == chart->toJson());
}

TEST_CASE("Search indexes song files once per directory and refreshes artwork "
          "after rescanning",
          "[Database][search]")
{
    Catalog catalog;
    const auto dir = catalog.directory.path() + "/song #1/";
    catalog.save(dir + "easy.bms", -1);
    catalog.save(dir + "hard.bms", -1);
    catalog.database.execute(
      "INSERT INTO preview_files(directory,path) "
      "SELECT DISTINCT chart_directory, chart_directory || 'preview.ogg' "
      "FROM charts");
    catalog.database.execute(
      "INSERT INTO readme_files(directory,path) "
      "SELECT DISTINCT chart_directory, chart_directory || 'readme.txt' "
      "FROM charts");

    library::SongFolderFactory folders(&catalog.database);
    const auto rows = folders.search("Test");
    const auto cleanup = qScopeGuard([&] { deleteCharts(rows); });
    REQUIRE(rows.size() == 2);
    library::ChartFolderModel model;
    model.rebuildFolderIndexes(rows);
    const auto dirs = model.chartDirectories();
    REQUIRE(dirs == QStringList{ dir });
    library::SongDirectoryFilePathFetcher files(&catalog.database);
    const auto previews = files.getPreviewFilePaths(dirs);
    const auto source = previews.value(dir).toString();
    REQUIRE(library::SongAssetStore::isAudioUrl(source));
    CHECK(library::SongAssetStore::pathFromUrl(source) ==
          support::qStringToPath(dir + "preview.ogg"));
    CHECK(files.getReadmeFilePaths(dirs).value(dir).toString() ==
          dir + "readme.txt");

    auto* chart = rows.first().value<charts::ChartData*>();
    REQUIRE(chart);
    const auto banner = chart->assetSource("banner #1.png");
    CHECK(banner.startsWith("image://song-assets/"));
    CHECK(library::SongAssetStore::pathFromUrl(banner) ==
          support::qStringToPath(dir + "banner #1.png"));
    CHECK(chart->assetSource("").isEmpty());
    catalog.save(chart->getPath(), -1);
    const auto refreshed =
      folders.search(QFileInfo(chart->getPath()).baseName());
    const auto cleanupRefreshed = qScopeGuard([&] { deleteCharts(refreshed); });
    REQUIRE(refreshed.size() == 1);
    auto* updated = refreshed.first().value<charts::ChartData*>();
    REQUIRE(updated);
    CHECK(updated->assetSource("banner #1.png") != banner);
    model.rebuildFolderIndexes({});
    CHECK(model.chartDirectories().isEmpty());
}

TEST_CASE("Catalog skips charts without normal long or mine notes",
          "[Database][charts]")
{
    Catalog catalog;
    const auto [notes, included] =
      GENERATE(std::pair{ "", false },
               std::pair{ "#00101:01\n", false },
               std::pair{ "#00131:01\n", false },
               std::pair{ "#00111:01\n", true },
               std::pair{ "#00116:01\n", true },
               std::pair{ "#LNTYPE 1\n#00151:0101\n", true },
               std::pair{ "#LNTYPE 1\n#00156:0101\n", true },
               std::pair{ "#001D1:01\n", true });
    const auto text = std::string("#PLAYER 1\n#TITLE Test\n#BPM 120\n") + notes;
    const charts::ChartDataFactory factory;
    auto chart =
      factory.loadChartData(text, "test.bms", [](auto) { return 1; }, -1);
    CHECK(chart.chartData->hasNotes() == included);
    chart.chartData->save(catalog.database);
    CHECK(catalog.database.createStatement("SELECT count(*) FROM charts")
            .executeAndGet<int>() == static_cast<int>(included));
    CHECK(
      catalog.database.createStatement("SELECT count(*) FROM histogram_data")
        .executeAndGet<int>() == static_cast<int>(included));
}

TEST_CASE("BMSON discovery and parsing accept mixed case filenames",
          "[Database][charts]")
{
    Catalog catalog;
    const auto filename = GENERATE("chart.bmson", "chart.BMSON", "chart.BmSoN");
    QFile file(catalog.directory.filePath(filename));
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(
      R"({"version":"1.0.0","info":{"title":"BMSON fixture","mode_hint":"beat-7k","init_bpm":120,"resolution":240},"sound_channels":[{"name":"sound.wav","notes":[{"x":1,"y":240,"l":0,"c":false}]}]})");
    file.close();
    library::SongAssetStore assets;
    library::SongDbScanner scanner(&catalog.database, &assets);
    std::atomic_bool stop{ false };
    scanner.scanDirectory(
      support::qStringToPath(catalog.directory.path()),
      [](const QString&) {},
      &stop);
    CHECK(catalog.database.createStatement("SELECT title FROM charts")
            .executeAndGet<std::string>() == "BMSON fixture");
    const charts::ChartDataFactory factory;
    auto chart = factory.loadChartData(
      assets, support::qStringToPath(file.fileName()), [](auto) { return 1; });
    CHECK(chart.chartData->getNormalNoteCount() == 1);
}

TEST_CASE("Scanned charts are available before the scan finishes",
          "[Database][scanning]")
{
    Catalog catalog;
    db::SqliteCppDb writer(
      support::qStringToPath(catalog.directory.filePath("songs.sqlite")));
    library::SongAssetStore assets;
    library::SongDbScanner scanner(&writer, &assets);
    library::SongFolderFactory folders(&catalog.database);
    std::atomic_bool stop{ false };
    for (const auto* name : { "one.bms", "two.bms" }) {
        QFile file(catalog.directory.filePath(name));
        REQUIRE(file.open(QIODevice::WriteOnly));
        REQUIRE(file.write("#TITLE Test\n#BPM 120\n#00111:01\n") > 0);
    }
    std::atomic_int started{};
    std::promise<void> secondStarted;
    auto paused = secondStarted.get_future();
    std::promise<void> releaseSecond;
    auto released = releaseSecond.get_future().share();
    auto scan = std::async(std::launch::async, [&] {
        scanner.scanDirectory(
          support::qStringToPath(catalog.directory.path()),
          [&](const QString& path) {
              if (!path.isEmpty() && started.fetch_add(1) == 1) {
                  secondStarted.set_value();
                  released.wait();
              }
          },
          &stop);
    });
    {
        const auto unblock = qScopeGuard([&] { releaseSecond.set_value(); });
        REQUIRE(paused.wait_for(std::chrono::seconds(5)) ==
                std::future_status::ready);
        QElapsedTimer timer;
        timer.start();
        while (folders.folderSize("") == 0 && timer.elapsed() < 5000) {
            QThread::msleep(1);
        }
        CHECK(scan.wait_for(std::chrono::seconds(0)) ==
              std::future_status::timeout);
        const auto charts = folders.open("");
        CHECK(charts.size() == 1);
        deleteCharts(charts);
        CHECK(catalog.database
                .createStatement("SELECT count(*) FROM histogram_data")
                .executeAndGet<int>() == 1);
    }
    scan.get();
    CHECK(folders.folderSize("") == 2);
}
}

TEST_CASE("Catalog migration rolls back schema data and version together",
          "[Database]")
{
    Catalog catalog;
    auto& db = catalog.database;
    catalog.save("C:/songs/chart.bms", -1);
    db.execute("UPDATE charts SET rank = 2");
    auto version = db.createStatement(
      "UPDATE properties SET value = ? WHERE key = 'version'");
    version.bind(1, static_cast<int64_t>(support::packVersion(1, 3, 5)));
    version.execute();
    db.execute("CREATE TRIGGER reject_version BEFORE INSERT ON properties "
               "WHEN new.key = 'version' BEGIN "
               "SELECT RAISE(ABORT, 'injected migration failure'); END");

    REQUIRE_THROWS(db::defineDb(db));
    CHECK(db.createStatement("SELECT rank FROM charts").executeAndGet<int>() ==
          2);
    CHECK(db.createStatement("SELECT count(*) FROM pragma_table_info('charts') "
                             "WHERE name = 'rank_old'")
            .executeAndGet<int>() == 0);
    CHECK(
      db.createStatement("SELECT value FROM properties WHERE key = 'version'")
        .executeAndGet<int64_t>() == support::packVersion(1, 3, 5));

    db.execute("DROP TRIGGER reject_version");
    REQUIRE_NOTHROW(db::defineDb(db));
    CHECK(db.createStatement("SELECT rank FROM charts").executeAndGet<int>() ==
          75);
    CHECK(
      db.createStatement("SELECT value FROM properties WHERE key = 'version'")
        .executeAndGet<int64_t>() == support::currentVersion);
}

TEST_CASE("Clearing a root preserves another scan's unpublished directories",
          "[Database]")
{
    Catalog catalog;
    auto& db = catalog.database;
    db.execute("INSERT INTO parent_dir(id, dir) VALUES "
               "(1, 'C:/songs_100%/'), (2, 'C:/songsX100more/'), "
               "(3, 'C:/scanning/')");
    for (const auto* table : { "preview_files", "readme_files" }) {
        db.execute(std::string("INSERT INTO ") + table +
                   "(path, directory) VALUES "
                   "('remove', 'C:/songs_100%/'), "
                   "('keep', 'C:/scanning/')");
    }
    catalog.save("C:/songs_100%/remove.bms", 1);
    catalog.save("C:/songsX100more/keep.bms", 2);
    library::SongAssetStore assets;
    library::ScanningQueue queue{ &db, library::SongDbScanner{ &db, &assets } };
    queue.clear("C:/songs_100%");

    CHECK(
      db.createStatement("SELECT count(*) FROM charts").executeAndGet<int>() ==
      1);
    CHECK(db.createStatement("SELECT count(*) FROM parent_dir")
            .executeAndGet<int>() == 2);
    for (const auto* table : { "preview_files", "readme_files" }) {
        CHECK(db.createStatement(std::string("SELECT path FROM ") + table)
                .executeAndGet<std::string>() == "keep");
    }
    catalog.save("C:/scanning/late.bms", 3);
    CHECK(db.createStatement("SELECT count(*) FROM charts c "
                             "JOIN parent_dir p ON c.directory = p.id")
            .executeAndGet<int>() == 2);
}

TEST_CASE(
  "Folder counts and recursive queries include every matching directory",
  "[Database]")
{
    Catalog catalog;
    auto& db = catalog.database;
    db.execute("INSERT INTO parent_dir(id, parent_dir, dir) VALUES "
               "(1, NULL, 'C:/songs_100%/'), "
               "(2, 'C:/songs_100%/', 'C:/songs_100%/child/'), "
               "(3, NULL, 'C:/songsX100more/')");
    catalog.save("C:/songs_100%/one.bms", 1);
    catalog.save("C:/songs_100%/child/two.bms", 2);
    catalog.save("C:/songsX100more/three.bms", 3);
    library::SongFolderFactory folders(&db);

    CHECK(folders.folderSize("C:/songs_100%/") == 2);
    CHECK(folders.folderSize("C:/empty/") == 0);
    CHECK(folders.folderSize("") == 2);
    const auto descendants = folders.openRecursive("C:/songs_100%");
    CHECK(descendants.size() == 2);
    deleteCharts(descendants);
    const auto all = folders.openRecursive("");
    CHECK(all.size() == 3);
    deleteCharts(all);
}

TEST_CASE("Folder names decode URLs and preserve literal filesystem names",
          "[folders]")
{
    CHECK(support::folderName("C:/songs/100%20 #1/") == "100%20 #1");
    CHECK(support::folderName("/songs/100%20 #1/") == "100%20 #1");
    CHECK(support::folderName("C:\\songs\\name\\") == "name");
    CHECK(support::folderName("catalog:/packs/Pack%2F100%25/") == "Pack/100%");
    CHECK(support::folderName("file:///C:/songs/100%25%20%231/") == "100% #1");
}

TEST_CASE("Song scanning leaves UI reads and the global pool independent",
          "[Database][scheduling]")
{
    Catalog catalog;
    const auto path = catalog.directory.filePath("songs.sqlite");
    db::SqliteCppDb writer(support::qStringToPath(path));
    library::SongAssetStore assets;
    library::ScanningQueue queue(&writer,
                                 library::SongDbScanner(&writer, &assets));
    const auto rootPath = catalog.directory.path() + '/';
    catalog.save(rootPath + "removed.bms", -1);
    auto folder = QSharedPointer<library::RootSongFolder>::create(
      rootPath, library::RootSongFolder::Scanned);
    auto root = writer.createStatement("INSERT INTO root_dir(path) VALUES(?)");
    root.bind(1, rootPath.toStdString());
    root.execute();
    QFile chart(catalog.directory.filePath("chart.bms"));
    REQUIRE(chart.open(QIODevice::WriteOnly));
    REQUIRE(chart.write(
              "#PLAYER 1\n#TITLE Test\n#ARTIST Test\n#BPM 120\n#00111:0100\n") >
            0);
    chart.close();

    auto* pool = QThreadPool::globalInstance();
    const auto previousLimit = pool->maxThreadCount();
    pool->setMaxThreadCount(1);
    std::promise<void> release;
    auto released = release.get_future().share();
    std::promise<void> started;
    auto occupied = started.get_future();
    pool->start([&] {
        started.set_value();
        released.wait();
    });
    const auto restore = qScopeGuard([&] {
        release.set_value();
        pool->waitForDone();
        pool->setMaxThreadCount(previousLimit);
    });
    occupied.wait();
    auto transaction = writer.transaction();
    REQUIRE(queue.scan(folder.get()));
    CHECK(queue.scan(folder.get()));
    CHECK(queue.rowCount() == 1);
    CHECK(catalog.database.createStatement("SELECT count(*) FROM charts")
            .executeAndGet<int>() == 1);
    transaction.commit();
    QElapsedTimer timer;
    timer.start();
    while (queue.rowCount() != 0 && timer.elapsed() < 5000) {
        QCoreApplication::processEvents();
        QThread::msleep(1);
    }
    CHECK(queue.rowCount() == 0);
    CHECK(folder->getStatus() == library::RootSongFolder::Scanned);
    CHECK(catalog.database.createStatement("SELECT path FROM charts")
            .executeAndGetAll<std::string>() ==
          std::vector<std::string>{ chart.fileName().toStdString() });
    CHECK(catalog.database.createStatement("SELECT status FROM root_dir")
            .executeAndGet<int>() == library::RootSongFolder::Scanned);
}

TEST_CASE(
  "An unreadable chart does not prevent other charts from being scanned",
  "[Database][scanning]")
{
    Catalog catalog;
    const auto path = catalog.directory.filePath("chart.bms");
    QFile file(path);
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write("#TITLE Test\n#BPM 120\n#00111:01\n");
    file.close();
    QFile readable(catalog.directory.filePath("readable.bms"));
    REQUIRE(readable.open(QIODevice::WriteOnly));
    REQUIRE(readable.write("#TITLE Readable\n#BPM 120\n#00111:01\n") > 0);
    readable.close();
    library::SongAssetStore assets;
    library::SongDbScanner scanner(&catalog.database, &assets);
    std::atomic_bool stop{ false };
    scanner.scanDirectory(
      support::qStringToPath(catalog.directory.path()),
      [&](const QString& scanned) {
          if (scanned == path) {
              QFile::remove(path);
          }
      },
      &stop);
    CHECK(catalog.database.createStatement("SELECT title FROM charts")
            .executeAndGetAll<std::string>() ==
          std::vector<std::string>{ "Readable" });
}

TEST_CASE("BMSON with only background audio is not cataloged",
          "[Database][charts]")
{
    Catalog catalog;
    const charts::ChartDataFactory factory;
    const auto content = GENERATE(
      R"({"version":"1.0.0","info":{"mode_hint":"beat-7k","init_bpm":120,"resolution":240},"sound_channels":[]})",
      R"({"version":"1.0.0","info":{"mode_hint":"beat-7k","init_bpm":120,"resolution":240},"sound_channels":[{"name":"bgm.wav","notes":[{"x":0,"y":240,"l":0,"c":false}]}]})");
    auto chart =
      factory.loadChartData(content, "empty.BMSON", [](auto) { return 1; }, -1);
    CHECK_FALSE(chart.chartData->hasNotes());
    chart.chartData->save(catalog.database);
    CHECK(catalog.database.createStatement("SELECT count(*) FROM charts")
            .executeAndGet<int>() == 0);
}

TEST_CASE(
  "Folder reload matches native paths and local URLs at directory boundaries",
  "[Database][RootSongFolders]")
{
    Catalog catalog;
    const auto root = catalog.directory.filePath("Songs #音");
    for (const auto& path : { root, root + "/nested" }) {
        auto insert = catalog.database.createStatement(
          "INSERT INTO root_dir(path, status) VALUES (?, 2)");
        insert.bind(1, path.toStdString());
        insert.execute();
    }
    library::RootSongFolders folders(&catalog.database, nullptr);
    REQUIRE(folders.containing(root + "/chart.bms"));
    CHECK(folders.containing(root + "/chart.bms")->getName() == root);
    CHECK(
      folders
        .containing(QUrl::fromLocalFile(root + "/nested/chart.bms").toString())
        ->getName() == root + "/nested");
    CHECK_FALSE(folders.containing(root + "-other/chart.bms"));
#ifdef Q_OS_WIN
    CHECK(folders.containing(root.toUpper()));
#else
    CHECK_FALSE(folders.containing(root.toUpper()));
#endif
}

namespace {
struct LegacyBpms
{
    QList<charts::BpmChange> values;
};
QDataStream&
operator<<(QDataStream& stream, const LegacyBpms& changes)
{
    stream << static_cast<quint32>(changes.values.size());
    for (const auto& change : changes.values) {
        stream << static_cast<qint64>(change.time.timestamp)
               << change.time.position << change.bpm << change.scroll;
    }
    return stream;
}
}

TEST_CASE("Chart BPM persistence retains unscaled beats and reads legacy "
          "scroll and stop data",
          "[Database][BpmChange]")
{
    using namespace charts;
    ChartData::DTO dto{};
    dto.randomSequence = support::compress(QList<qint64>{}).toStdString();
    const QList<BpmChange> changes{ { { 0, 0, 0 }, 120, 1 },
                                    { { 1'000'000'000, 2, 2 }, 120, 0 },
                                    { { 2'000'000'000, 2, 4 }, 0, 0 },
                                    { { 3'000'000'000, 2, 4 }, 120, 2 },
                                    { { 4'000'000'000, 6, 6 }, 180, 2 } };
    auto chart = ChartData::load(dto);
    chart->getBpmChanges() = changes;
    SECTION("New exact representation")
    {
        dto.bpmChanges = chart->prepareSave().bpmChanges.toStdString();
    }
    SECTION("Old representation reconstructs unscaled beats")
    {
        dto.bpmChanges = support::compress(LegacyBpms{ changes }).toStdString();
    }
    const auto restored = ChartData::load(dto);
    const auto browsing = ChartData::loadForBrowsing(dto);
    CHECK(browsing->prepareSave().bpmChanges ==
          restored->prepareSave().bpmChanges);
    CHECK(browsing->toJson() == restored->toJson());
    REQUIRE(restored->getBpmChanges().size() == changes.size());
    for (int i = 0; i < changes.size(); ++i) {
        const auto& time = restored->getBpmChanges()[i].time;
        CHECK(time == changes[i].time);
        const auto property = Time::staticMetaObject.property(
          Time::staticMetaObject.indexOfProperty("beatPosition"));
        CHECK(property.readOnGadget(&time).toDouble() ==
              changes[i].time.beatPosition);
    }
    const auto time =
      support::decompress<Time>(support::compress(changes[2].time));
    CHECK(time == changes[2].time);
}

TEST_CASE("Theme text defaults to UTF-8 with explicit legacy decoding",
          "[FileQuery]")
{
    Catalog catalog;
    platform::FileQuery query;
    const auto filename = catalog.directory.filePath("text #音.txt");
    QFile file(filename);
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(QString::fromUtf8("日本語 ąć").toUtf8());
    file.close();
    CHECK(query.readTextFile(QUrl::fromLocalFile(filename).toString()) ==
          QString::fromUtf8("日本語 ąć"));
    REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(QByteArray::fromHex("93fa967b8cea"));
    file.close();
    CHECK(query.readTextFile(filename, "CP932") == QString::fromUtf8("日本語"));
}
