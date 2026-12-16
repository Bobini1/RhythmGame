//
// Created by bobini on 20.09.23.
//

#include "SongFolderFactory.h"
#include "charts/ChartData.h"
#include "spdlog/stopwatch.h"
#include "spdlog/spdlog.h"

namespace library {
namespace {
using Charts = std::vector<std::unique_ptr<charts::ChartData>>;

Charts
makeCharts(const std::vector<charts::ChartData::DTO>& rows,
           const std::stop_token& stop = {})
{
    Charts result;
    result.reserve(rows.size());
    for (const auto& row : rows) {
        if (stop.stop_requested()) {
            return {};
        }
        result.push_back(charts::ChartData::loadForBrowsing(row));
    }
    return result;
}

QVariantList
chartItems(Charts charts)
{
    QVariantList items;
    items.reserve(static_cast<qsizetype>(charts.size()));
    for (auto& chart : charts) {
        QQmlEngine::setObjectOwnership(chart.get(),
                                       QQmlEngine::JavaScriptOwnership);
        items.append(QVariant::fromValue(chart.release()));
    }
    return items;
}
} // namespace

void
SongFolderFactory::setRefreshing(bool value)
{
    if (refreshing != value) {
        refreshing = value;
        emit refreshStatusChanged();
    }
}

void
SongFolderFactory::setRefreshError(const QString& value)
{
    if (refreshError != value) {
        refreshError = value;
        emit refreshStatusChanged();
    }
}

QVariantList
SongFolderFactory::open(const QString& path)
{
    auto folder = QVariantList{};
    auto pathStd = path.toStdString();
    getFolders.reset();
    if (path.isEmpty()) {
        getFolders.bind(1);
    } else {
        getFolders.bind(1, pathStd);
    }
    for (const auto result = getFolders.executeAndGetAll<std::string>();
         const auto& row : result) {
        folder.append(QString::fromStdString(row));
    }
    getCharts.reset();
    if (path.isEmpty()) {
        getCharts.bind(1);
    } else {
        getCharts.bind(1, pathStd);
    }
    folder.append(chartItems(
      makeCharts(getCharts.executeAndGetAll<charts::ChartData::DTO>())));
    return folder;
}

QVariantList
SongFolderFactory::openChartDirectory(const QString& path)
{
    auto directory = path;
    if (!directory.isEmpty() && !directory.endsWith('/')) {
        directory += '/';
    }
    getChartsInChartDirectory.reset();
    getChartsInChartDirectory.bind(1, directory.toStdString());
    return chartItems(makeCharts(
      getChartsInChartDirectory.executeAndGetAll<charts::ChartData::DTO>()));
}

QVariantList
SongFolderFactory::openRecursive(const QString& path)
{
    auto directory = path;
    if (!directory.isEmpty() && !directory.endsWith('/')) {
        directory += '/';
    }
    getChartsRecursive.reset();
    getChartsRecursive.bind(1, directory.toStdString());
    return chartItems(makeCharts(
      getChartsRecursive.executeAndGetAll<charts::ChartData::DTO>()));
}
SongFolderFactory::SongFolderFactory(db::SqliteCppDb* dbArg, QObject* parent)
  : SongFolderFactory(dbArg, *dbArg, parent)
{
}
SongFolderFactory::SongFolderFactory(db::SqliteCppDb* dbArg,
                                     db::SqliteCppDb& searchReader,
                                     QObject* parent)
  : QObject(parent)
  , db(dbArg)
  , searchDb(&searchReader)
{
    searchPool.setMaxThreadCount(1);
}
auto
SongFolderFactory::folderSize(const QString& path) -> int
{
    auto pathStd = path.toStdString();
    getSize.reset();
    if (path.isEmpty()) {
        getSize.bind(1);
    } else {
        getSize.bind(1, pathStd);
    }
    return getSize.executeAndGet<int>().value();
}
QString
SongFolderFactory::parentFolder(const QString& path)
{

    auto pathStd = path.toStdString();
    getParentFolder.reset();
    getParentFolder.bind(1, pathStd);
    auto result = getParentFolder.executeAndGet<std::string>();
    if (!result.has_value() || result.value().empty()) {
        return "";
    }
    return QString::fromStdString(result.value());
}
QVariantList
SongFolderFactory::search(const QString& query)
{
    auto sw = spdlog::stopwatch{};
    auto folder = QVariantList{};
    auto queryStd = query.toStdString();
    try {
        searchCharts.reset();
        searchCharts.bind(1, queryStd);
        folder = chartItems(
          makeCharts(searchCharts.executeAndGetAll<charts::ChartData::DTO>()));
    } catch (const std::exception& e) {
        spdlog::error("{}", e.what());
    }
    spdlog::info("search took {} seconds", sw);
    return folder;
}

support::PendingReply*
SongFolderFactory::searchAsync(const QString& query)
{
    auto source = support::PendingReplySource<QVariantList>{ this };
    const auto stop = source.stopToken();
    searchPool.start([this, source, stop, query] {
        if (stop.stop_requested()) {
            return;
        }
        try {
            auto statement = searchDb->createStatement(searchSql);
            statement.bind(1, query.toStdString());
            auto results = makeCharts(
              statement.executeAndGetAll<charts::ChartData::DTO>(stop), stop);
            if (stop.stop_requested()) {
                return;
            }
            // Keep ownership until the GUI thread accepts the result. A queued
            // delivery discarded by cancellation or shutdown frees every chart.
            for (const auto& chart : results) {
                chart->moveToThread(thread());
            }
            QMetaObject::invokeMethod(
              this,
              [source, stop, results = std::move(results)]() mutable {
                  if (!stop.stop_requested()) {
                      (void)source.succeed(chartItems(std::move(results)));
                  }
              },
              Qt::QueuedConnection);
        } catch (const std::exception& e) {
            if (!stop.stop_requested()) {
                spdlog::error("Search failed: {}", e.what());
                QMetaObject::invokeMethod(
                  this,
                  [source] { (void)source.fail(); },
                  Qt::QueuedConnection);
            }
        }
    });
    return source.reply();
}
} // namespace library
