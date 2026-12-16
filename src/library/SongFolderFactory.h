//
// Created by bobini on 20.09.23.
//

#ifndef RHYTHMGAME_SONGFOLDERFACTORY_H
#define RHYTHMGAME_SONGFOLDERFACTORY_H

#include "db/SqliteCppDb.h"
#include "support/PendingReply.h"

#include <QObject>
#include <QThreadPool>

namespace library {

class SongFolderFactory : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool refreshing READ isRefreshing NOTIFY refreshStatusChanged)
    Q_PROPERTY(
      QString refreshError READ getRefreshError NOTIFY refreshStatusChanged)

    bool refreshing = false;
    QString refreshError;
    db::SqliteCppDb* db;
    db::SqliteCppDb* searchDb;
    db::SqliteCppDb::Statement getCharts = db->createStatement(
      "SELECT c.id, c.title, c.artist, c.subtitle, c.subartist, "
      "c.genre, c.stage_file, c.banner, c.back_bmp, c.rank, c.total, "
      "c.play_level, c.difficulty, c.is_random, c.random_sequence, "
      "c.normal_note_count, c.scratch_count, "
      "c.ln_count, c.bss_count, c.mine_count, c.length, c.initial_bpm, "
      "c.max_bpm, c.min_bpm, "
      "c.main_bpm, c.avg_bpm, c.peak_density, c.avg_density, c.end_density, "
      "c.path, c.directory, c.sha256, c.md5, c.keymode, c.game_version, "
      "h.bpms, h.histogram_data "
      "FROM charts c "
      "LEFT JOIN histogram_data h ON h.chart_id = c.id "
      "WHERE (?1 IS NULL AND c.directory IS NULL) OR "
      "c.directory = (SELECT id FROM parent_dir WHERE dir = ?1) OR "
      "c.id IN (SELECT chart_id FROM folder_charts WHERE directory = "
      "(SELECT id FROM parent_dir WHERE dir = ?1)) "
      "ORDER BY c.title, c.subtitle ASC");
    db::SqliteCppDb::Statement getChartsRecursive = db->createStatement(
      "SELECT c.id, c.title, c.artist, c.subtitle, c.subartist, "
      "c.genre, c.stage_file, c.banner, c.back_bmp, c.rank, c.total, "
      "c.play_level, c.difficulty, c.is_random, c.random_sequence, "
      "c.normal_note_count, c.scratch_count, "
      "c.ln_count, c.bss_count, c.mine_count, c.length, c.initial_bpm, "
      "c.max_bpm, c.min_bpm, "
      "c.main_bpm, c.avg_bpm, c.peak_density, c.avg_density, c.end_density, "
      "c.path, c.directory, c.sha256, c.md5, c.keymode, c.game_version, "
      "h.bpms, h.histogram_data "
      "FROM charts c "
      "LEFT JOIN histogram_data h ON h.chart_id = c.id "
      "WHERE ?1 = '' OR c.directory IN "
      "(SELECT id FROM parent_dir WHERE instr(dir, ?1) = 1) OR "
      "c.id IN (SELECT chart_id FROM folder_charts WHERE directory IN "
      "(SELECT id FROM parent_dir WHERE instr(dir, ?1) = 1)) "
      "ORDER BY c.title ASC");
    db::SqliteCppDb::Statement getChartsInChartDirectory = db->createStatement(
      "SELECT c.id, c.title, c.artist, c.subtitle, c.subartist, "
      "c.genre, c.stage_file, c.banner, c.back_bmp, c.rank, c.total, "
      "c.play_level, c.difficulty, c.is_random, c.random_sequence, "
      "c.normal_note_count, c.scratch_count, "
      "c.ln_count, c.bss_count, c.mine_count, c.length, c.initial_bpm, "
      "c.max_bpm, c.min_bpm, "
      "c.main_bpm, c.avg_bpm, c.peak_density, c.avg_density, c.end_density, "
      "c.path, c.directory, c.sha256, c.md5, c.keymode, c.game_version, "
      "h.bpms, h.histogram_data "
      "FROM charts c "
      "LEFT JOIN histogram_data h ON h.chart_id = c.id "
      "WHERE c.chart_directory IS ? "
      "ORDER BY c.title, c.subtitle ASC");
    db::SqliteCppDb::Statement getMd5 =
      db->createStatement("SELECT md5 FROM charts WHERE directory IS "
                          "(SELECT id FROM parent_dir WHERE dir IS ?)");
    db::SqliteCppDb::Statement getMd5Recursive = db->createStatement(
      "SELECT md5 FROM charts WHERE chart_directory LIKE ? || '%'");
    db::SqliteCppDb::Statement getFolders =
      db->createStatement("SELECT dir FROM parent_dir "
                          "WHERE parent_dir IS ? ORDER BY dir ASC");
    db::SqliteCppDb::Statement getFoldersRecursive =
      db->createStatement("SELECT dir FROM parent_dir "
                          "WHERE parent_dir LIKE ? || '%' ORDER BY dir ASC");
    db::SqliteCppDb::Statement getSize = db->createStatement(
      "SELECT (SELECT COUNT(*) FROM parent_dir WHERE parent_dir IS ?1) + "
      "(SELECT COUNT(*) FROM charts WHERE "
      "(?1 IS NULL AND directory IS NULL) OR "
      "directory = (SELECT id FROM parent_dir WHERE dir = ?1) OR "
      "id IN (SELECT chart_id FROM folder_charts WHERE directory = "
      "(SELECT id FROM parent_dir WHERE dir = ?1)))");
    static constexpr auto searchSql =
      "SELECT c.id, c.title, c.artist, c.subtitle, c.subartist, "
      "c.genre, c.stage_file, c.banner, c.back_bmp, c.rank, c.total, "
      "c.play_level, c.difficulty, c.is_random, c.random_sequence, "
      "c.normal_note_count, c.scratch_count, "
      "c.ln_count, c.bss_count, c.mine_count, c.length, c.initial_bpm, "
      "c.max_bpm, c.min_bpm, "
      "c.main_bpm, c.avg_bpm, c.peak_density, c.avg_density, c.end_density, "
      "c.path, c.directory, c.sha256, c.md5, c.keymode, c.game_version, "
      "h.bpms, h.histogram_data "
      "FROM charts_fts(?) "
      "JOIN charts c ON charts_fts.rowid = c.id "
      "LEFT JOIN histogram_data h ON h.chart_id = c.id "
      "ORDER BY c.title, c.subtitle ASC";
    db::SqliteCppDb::Statement searchCharts = db->createStatement(searchSql);
    db::SqliteCppDb::Statement getParentFolder =
      db->createStatement("SELECT parent_dir FROM parent_dir WHERE dir IS ?");
    QThreadPool searchPool;

  public:
    explicit SongFolderFactory(db::SqliteCppDb* dbArg,
                               QObject* parent = nullptr);
    SongFolderFactory(db::SqliteCppDb* dbArg,
                      db::SqliteCppDb& searchReader,
                      QObject* parent = nullptr);
    Q_INVOKABLE QVariantList open(const QString& path);
    Q_INVOKABLE QVariantList openChartDirectory(const QString& path);
    Q_INVOKABLE QVariantList openRecursive(const QString& path);
    Q_INVOKABLE int folderSize(const QString& path);
    Q_INVOKABLE QString parentFolder(const QString& path);
    Q_INVOKABLE QVariantList search(const QString& query);
    Q_INVOKABLE support::PendingReply* searchAsync(const QString& query);
    Q_INVOKABLE void refresh(bool force = false)
    {
        emit refreshRequested(force);
    }
    auto isRefreshing() const -> bool { return refreshing; }
    auto getRefreshError() const -> QString { return refreshError; }
    void setRefreshing(bool value);
    void setRefreshError(const QString& value);

  signals:
    void refreshRequested(bool force);
    void refreshStatusChanged();
    void contentsChanged();
};

} // namespace library

#endif // RHYTHMGAME_SONGFOLDERFACTORY_H
