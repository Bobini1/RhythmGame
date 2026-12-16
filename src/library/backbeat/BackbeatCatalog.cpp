#include "BackbeatCatalog.h"

#include "charts/ChartDataFactory.h"
#include "db/SqliteCppDb.h"
#include "support/PathToQString.h"
#include "support/QStringToPath.h"

#include <QFileInfo>
#include <QCryptographicHash>
#include <QSet>
#include <QThread>
#include <QtConcurrent>
#include <chrono>
#include <cstdint>
#include <spdlog/spdlog.h>

namespace library::backbeat {

BackbeatCatalog::BackbeatCatalog(
  std::shared_ptr<BackbeatSource> sourceArg,
  const std::filesystem::path& initialDatabasePath,
  db::SqliteCppDb* initialModelDatabase,
  db::SqliteCppDb* initialWriteDatabase,
  QObject* parent)
  : QObject(parent)
  , source(std::move(sourceArg))
  , databasePath(initialDatabasePath)
  , modelDatabase(initialModelDatabase)
  , writeDatabase(initialWriteDatabase)
{
    threadPool.setMaxThreadCount(1);
    threadPool.setThreadPriority(QThread::LowPriority);
    refreshTimer.setInterval(std::chrono::seconds(5));
    connect(&refreshTimer, &QTimer::timeout, this, [this] { refresh(); });
    refreshTimer.start();
    connect(&watcher, &QFutureWatcher<Update>::finished, this, [this] {
        active = false;
        const auto update = watcher.result();
        if (update.revision) {
            revision = update.revision;
            emit updated(update.collections);
            if (update.added != 0 || update.removed != 0) {
                emit chartSetChanged();
            }
        }
        if (update.revision || !update.error.isEmpty()) {
            emit errorChanged(update.error);
        }
        emit busyChanged(false);
        if (pendingRefresh) {
            pendingRefresh = false;
            refresh(true);
        }
    });
}

BackbeatCatalog::~BackbeatCatalog()
{
    cancelled = true;
    watcher.waitForFinished();
}

void
BackbeatCatalog::refresh(bool force)
{
    if (active) {
        pendingRefresh = pendingRefresh || force;
        return;
    }
    active = true;
    watcher.setFuture(QtConcurrent::run(
      &threadPool, [this, previous = force ? std::nullopt : revision] {
          try {
              return synchronize(previous);
          } catch (const std::exception& error) {
              spdlog::warn("Backbeat library refresh failed: {}", error.what());
              return Update{ .error = QString::fromUtf8(error.what()) };
          }
      }));
}

auto
BackbeatCatalog::synchronize(std::optional<qint64> previousRevision) -> Update
{
    const auto currentRevision = source->revision();
    if (previousRevision == currentRevision || cancelled) {
        return {};
    }
    emit busyChanged(true);
    auto ids = source->bundles(cancelled);
    if (cancelled) {
        return {};
    }
    const QSet<QString> installed(ids.cbegin(), ids.cend());
    writeDatabase->execute(
      "CREATE TABLE IF NOT EXISTS backbeat_bundles ("
      "bundle_id TEXT PRIMARY KEY, path TEXT NOT NULL UNIQUE "
      "REFERENCES charts(path) ON DELETE CASCADE)");
    auto reader =
      db::SqliteCppDb::openReadOnly(databasePath, std::chrono::seconds(5));
    auto cachedQuery = reader.createStatement(
      "SELECT b.bundle_id, c.path, c.md5, c.sha256 FROM backbeat_bundles b "
      "JOIN charts c ON c.path = b.path");
    struct Cached
    {
        std::string id;
        std::string path;
        std::string md5;
        std::string sha256;
    };
    QHash<QString, BackbeatSource::IndexedBundle> indexed;
    for (const auto& row : cachedQuery.executeAndGetAll<Cached>()) {
        indexed.insert(QString::fromStdString(row.id),
                       { QString::fromStdString(row.path),
                         QString::fromStdString(row.md5),
                         QString::fromStdString(row.sha256) });
    }
    struct Parsed
    {
        QString id;
        std::unique_ptr<charts::ChartData> chart;
        charts::ChartData::PreparedData prepared;
        QString preview;
        QString readme;
    };
    std::vector<Parsed> parsed;
    QStringList errors;
    for (const auto& id : ids) {
        if (cancelled) {
            return {};
        }
        if (indexed.contains(id)) {
            continue;
        }
        try {
            const auto bundle = source->bundle(id);
            const auto path = BackbeatSource::chartPath(id, bundle.filename);
            const auto contents =
              std::string_view(bundle.chart.constData(),
                               static_cast<size_t>(bundle.chart.size()));
            const charts::ChartDataFactory factory;
            auto components =
              factory.loadChartData(contents, path, [](auto) { return 1; }, -1);
            if (!components.chartData->hasNotes()) {
                continue;
            }
            auto prepared = components.chartData->prepareSave();
            Parsed item{
                id, std::move(components.chartData), std::move(prepared), {}, {}
            };
            for (const auto& asset : bundle.assets) {
                if (!item.readme.isEmpty() && !item.preview.isEmpty()) {
                    break;
                }
                const auto name = QFileInfo(asset).fileName().toLower();
                const auto suffix = QFileInfo(name).suffix();
                if (item.readme.isEmpty() && suffix == "txt" &&
                    !name.startsWith('.')) {
                    item.readme = support::pathToQString(
                      path.parent_path() / support::qStringToPath(asset));
                } else if (item.preview.isEmpty() &&
                           name.startsWith("preview") &&
                           (suffix == "ogg" || suffix == "wav" ||
                            suffix == "flac" || suffix == "mp3")) {
                    item.preview = support::pathToQString(
                      path.parent_path() / support::qStringToPath(asset));
                }
            }
            indexed.insert(id,
                           { item.chart->getPath(),
                             item.chart->getMd5(),
                             item.chart->getSha256() });
            parsed.push_back(std::move(item));
        } catch (const std::exception& error) {
            spdlog::warn("Could not index Backbeat bundle {}: {}",
                         id.toStdString(),
                         error.what());
            errors.append(QString::fromUtf8(error.what()));
        }
    }
    const auto packs = source->packs();
    auto collections = source->collections(modelDatabase, indexed);
    // Pagination and parsing span multiple SDK calls. Only publish a complete,
    // stable snapshot; a concurrent import will be picked up on the next check.
    if (cancelled || source->revision() != currentRevision) {
        return {};
    }
    Update update{ .collections = std::move(collections),
                   .revision = currentRevision };
    {
        auto& database = *writeDatabase;
        auto transaction = database.transaction();
        database.execute(
          "DELETE FROM folder_charts WHERE directory IN "
          "(SELECT id FROM parent_dir WHERE dir GLOB 'backbeat:/packs/*')");
        std::int64_t directory = -1;
        if (!parsed.empty()) {
            auto insert =
              database.createStatement("INSERT OR IGNORE INTO parent_dir "
                                       "(parent_dir, dir) VALUES (NULL, ?)");
            insert.bind(1, BackbeatSource::rootPath().toStdString());
            insert.execute();
            auto query = database.createStatement(
              "SELECT id FROM parent_dir WHERE dir = ?");
            query.bind(1, BackbeatSource::rootPath().toStdString());
            directory = query.executeAndGet<std::int64_t>().value();
        }
        auto remove =
          database.createStatement("DELETE FROM charts WHERE path = ?");
        for (auto it = indexed.cbegin(); it != indexed.cend(); ++it) {
            if (installed.contains(it.key())) {
                continue;
            }
            remove.reset();
            remove.bind(1, it->path.toStdString());
            remove.execute();
            ++update.removed;
        }
        auto saveBundle = database.createStatement(
          "INSERT INTO backbeat_bundles (bundle_id, path) VALUES (?, ?)");
        auto savePreview =
          database.createStatement("INSERT OR REPLACE INTO preview_files "
                                   "(directory, path) VALUES (?, ?)");
        auto saveReadme =
          database.createStatement("INSERT OR REPLACE INTO readme_files "
                                   "(directory, path) VALUES (?, ?)");
        for (const auto& item : parsed) {
            if (cancelled) {
                return {};
            }
            item.chart->save(database, directory, item.prepared);
            saveBundle.reset();
            saveBundle.bind(1, item.id.toStdString());
            saveBundle.bind(2, item.chart->getPath().toStdString());
            saveBundle.execute();
            const auto saveFile = [&](db::SqliteCppDb::Statement& query,
                                      const QString& path) {
                if (path.isEmpty()) {
                    return;
                }
                query.reset();
                query.bind(1, item.chart->getChartDirectory().toStdString());
                query.bind(2, path.toStdString());
                query.execute();
            };
            saveFile(savePreview, item.preview);
            saveFile(saveReadme, item.readme);
            ++update.added;
        }
        auto saveFolder = database.createStatement(
          "INSERT INTO parent_dir (parent_dir, dir) VALUES (NULL, ?) "
          "ON CONFLICT(dir) DO UPDATE SET parent_dir = NULL RETURNING id");
        auto saveMembership = database.createStatement(
          "INSERT OR IGNORE INTO folder_charts (directory, chart_id) "
          "SELECT ?, c.id FROM backbeat_bundles b "
          "JOIN charts c ON c.path = b.path WHERE b.bundle_id = ?");
        for (const auto& pack : packs) {
            const auto id = QCryptographicHash::hash(pack.url.toUtf8(),
                                                     QCryptographicHash::Sha256)
                              .toHex();
            const auto path =
              QStringLiteral("backbeat:/packs/%1/%2/")
                .arg(QString::fromLatin1(id),
                     QString::fromLatin1(QUrl::toPercentEncoding(pack.name)));
            saveFolder.reset();
            saveFolder.bind(1, path.toStdString());
            const auto folderId =
              saveFolder.executeAndGet<std::int64_t>().value();
            for (const auto& bundle : pack.bundles) {
                saveMembership.reset();
                saveMembership.bind(1, folderId);
                saveMembership.bind(2, bundle.toStdString());
                saveMembership.execute();
            }
        }
        database.execute("DELETE FROM histogram_data WHERE chart_id NOT IN "
                         "(SELECT id FROM charts)");
        database.execute(
          "DELETE FROM preview_files WHERE path GLOB 'backbeat:/*' AND "
          "directory NOT IN (SELECT chart_directory FROM charts)");
        database.execute(
          "DELETE FROM readme_files WHERE path GLOB 'backbeat:/*' AND "
          "directory NOT IN (SELECT chart_directory FROM charts)");
        database.execute(
          "DELETE FROM parent_dir WHERE dir GLOB 'backbeat:/*' AND "
          "id NOT IN (SELECT directory FROM charts WHERE directory IS NOT "
          "NULL) AND id NOT IN (SELECT directory FROM folder_charts)");
        transaction.commit();
    }
    if (!errors.isEmpty()) {
        update.error = tr("Backbeat: %1 chart(s) could not be indexed. %2")
                         .arg(errors.size())
                         .arg(errors.first());
    }
    spdlog::info("Backbeat library: {} new, {} removed, {} collection(s)",
                 update.added,
                 update.removed,
                 update.collections.size());
    return update;
}

} // namespace library::backbeat
