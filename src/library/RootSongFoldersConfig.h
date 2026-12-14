//
// Created by bobini on 18.09.23.
//

#ifndef RHYTHMGAME_ROOTSONGFOLDERSCONFIG_H
#define RHYTHMGAME_ROOTSONGFOLDERSCONFIG_H

#include "db/SqliteCppDb.h"
#include "library/SongDbScanner.h"

#include <qfuture.h>
#include <QAbstractListModel>
#include <QFutureWatcher>
#include <QThreadPool>
#include <QTimer>
#include <deque>
#include <mutex>

namespace library {
class RootSongFolder final
  : public QObject
  , public QEnableSharedFromThis<RootSongFolder>
{
    Q_OBJECT
  public:
    enum Status
    {
        NotScanned,
        InProgress,
        Scanned,
    };

  private:
    Q_PROPERTY(QString name READ getName CONSTANT)
    Q_PROPERTY(Status status READ getStatus NOTIFY statusChanged)
    QString name;
    Status status;

  public:
    RootSongFolder(QString initialName, Status initialStatus);
    auto getName() const -> QString;
    auto getStatus() const -> Status;
    void updateStatus(Status newStatus);

  signals:
    void statusChanged();
};

class ScanningQueue;
class RootSongFolders final : public QAbstractListModel
{
    Q_OBJECT
    std::vector<QSharedPointer<RootSongFolder>> folders;
    db::SqliteCppDb* db;
    db::SqliteCppDb::Statement getRootFolders =
      db->createStatement("SELECT path, status FROM root_dir");
    db::SqliteCppDb::Statement removeRootDir =
      db->createStatement("DELETE FROM root_dir WHERE path = :path");
    db::SqliteCppDb::Statement addRootDir =
      db->createStatement("INSERT INTO root_dir (path) VALUES (:path)");
    ScanningQueue* scanningQueue{};

  public:
    auto rowCount(const QModelIndex& parent = QModelIndex()) const
      -> int override;
    auto data(const QModelIndex& index = QModelIndex(),
              int role = Qt::DisplayRole) const -> QVariant override;
    explicit RootSongFolders(db::SqliteCppDb* dbArg,
                             ScanningQueue* initialScanningQueue,
                             QObject* parent = nullptr);
    Q_INVOKABLE bool add(const QString& folder);
    Q_INVOKABLE void remove(int index);
    Q_INVOKABLE QVariant at(int index) const;

    auto containing(const QString& path) const -> RootSongFolder*;

  signals:
    void chartSetMutationCommitted();
};

class ScanningQueue final : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString currentScannedFolder READ getCurrentScannedFolder NOTIFY
                 currentScannedFolderChanged)
    QString currentScannedFolder;
    std::deque<QSharedPointer<RootSongFolder>> scanItems;
    QThreadPool threadPool;
    QFuture<RootSongFolder::Status> scanFuture;
    QFutureWatcher<RootSongFolder::Status> scanFutureWatcher;
    std::atomic_bool stop{ false };
    std::mutex progressMutex;
    QString pendingScannedFolder;
    QTimer progressTimer;

    db::SqliteCppDb* db;
    library::SongDbScanner scanner;
    db::SqliteCppDb::Statement updateStatus =
      db->createStatement("UPDATE root_dir SET status = :status WHERE path = "
                          ":dir");

    void scanImpl(const QString& which);
    void saveStatus(const QString& folder, RootSongFolder::Status status);
    void setCurrentScannedFolder(QString folder);
    void performTask();

  public:
    void clear(const QString& which);
    ~ScanningQueue() override;
    auto rowCount(const QModelIndex& parent = QModelIndex()) const
      -> int override;
    auto data(const QModelIndex& index = QModelIndex(),
              int role = Qt::DisplayRole) const -> QVariant override;
    explicit ScanningQueue(db::SqliteCppDb* dbArg,
                           library::SongDbScanner initialScanner,
                           QObject* parent = nullptr);
    Q_INVOKABLE void remove(int index);
    Q_INVOKABLE QVariant at(int index) const;
    Q_INVOKABLE bool scan(RootSongFolder* which);
    auto getCurrentScannedFolder() const -> QString;

  signals:
    void currentScannedFolderChanged();
    void queueDrained();
};

class RootSongFoldersConfig final : public QObject
{
    Q_OBJECT

    Q_PROPERTY(RootSongFolders* folders READ getFolders CONSTANT)
    Q_PROPERTY(ScanningQueue* scanningQueue READ getScanningQueue CONSTANT)
    Q_PROPERTY(bool backbeatSupported READ backbeatSupported CONSTANT)
    RootSongFolders* folders;
    ScanningQueue* scanningQueue;

  public:
    explicit RootSongFoldersConfig(RootSongFolders* initialFolders,
                                   ScanningQueue* initialScanningQueue,
                                   QObject* parent = nullptr);
    auto getFolders() const -> RootSongFolders*;
    auto getScanningQueue() const -> ScanningQueue*;
    static auto backbeatSupported() -> bool;
    /** Requests a scan of the configured root containing a local path or URL.
     */
    Q_INVOKABLE bool rescan(const QString& path);
};

} // namespace library

#endif // RHYTHMGAME_ROOTSONGFOLDERSCONFIG_H
