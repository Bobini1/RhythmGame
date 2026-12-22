#pragma once

#include <QDateTime>
#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QHash>
#include <QSet>
#include <QTimer>
#include <optional>

namespace themes {

// Shared on the application thread. Owners may replace their dependency set
// after a load. Watches disappear with the last consumer.
class AssetWatcher final : public QObject
{
    Q_OBJECT
  public:
    static auto instance() -> AssetWatcher&;
    void watch(QObject* owner, const QString& path);
    void replace(QObject* owner, const QSet<QString>& paths);
    void clear(QObject* owner);

  signals:
    // Absolute paths of changed files and directories whose entries changed.
    void changed(const QSet<QString>& paths);

  private:
    explicit AssetWatcher(QObject* parent);
    struct Asset
    {
        // Emit each spelling expected by a consumer, even when the OS
        // only sends one notification for several aliases.
        QHash<QString, int> names;
        QString parent;
#ifdef Q_OS_WIN
        QDateTime created;
#endif
        std::optional<QSet<QString>> entries;
    };
    void updateWatch(const QString& name, Asset& asset);
    void release(const QSet<QString>& paths);
    void releaseParent(const QString& parent);
    void removeUnused(const QString& path);
    void flush();

    QFileSystemWatcher watcher;
    QTimer debounce;
    QElapsedTimer batchAge;
    QHash<QObject*, QSet<QString>> dependencies;
    QHash<QString, Asset> assets;
    QHash<QString, int> parentUses;
    QSet<QString> pending;
    QSet<QString> armed;
};
} // namespace themes
