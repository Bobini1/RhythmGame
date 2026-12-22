#include "AssetWatcher.h"

#include <QCoreApplication>
#include <QDir>
#include <QPointer>
#include <QThread>
#include <utility>

namespace themes {
namespace {
auto
watchKey(const QString& path) -> QString
{
    auto name = QDir::cleanPath(QDir::fromNativeSeparators(path));
#ifdef Q_OS_WIN
    name = name.toLower();
#endif
    return name;
}

auto
existingParent(const QFileInfo& info) -> QString
{
    auto path = info.absolutePath();
    while (!QFileInfo::exists(path)) {
        const auto next = QFileInfo(path).absolutePath();
        if (next == path) {
            break;
        }
        path = next;
    }
    return watchKey(path);
}

auto
entries(const QString& path) -> QSet<QString>
{
    const auto names = QDir(path).entryList(
      QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot, QDir::Unsorted);
    return { names.cbegin(), names.cend() };
}
}

auto
AssetWatcher::instance() -> AssetWatcher&
{
    Q_ASSERT(QThread::isMainThread());
    static QPointer<AssetWatcher> current;
    if (!current) {
        current = new AssetWatcher(QCoreApplication::instance());
    }
    return *current;
}

AssetWatcher::AssetWatcher(QObject* parent)
  : QObject(parent)
{
    debounce.setInterval(150);
    debounce.setSingleShot(true);
    const auto schedule = [this](const QString& path) {
        pending.insert(watchKey(path));
        // Coalesce editor saves, but keep delivering other changes while
        // a writer is continuously active.
        if (!debounce.isActive()) {
            batchAge.start();
        }
        if (batchAge.elapsed() < 500) {
            debounce.start();
        }
    };
    connect(&watcher, &QFileSystemWatcher::fileChanged, this, schedule);
    connect(&watcher, &QFileSystemWatcher::directoryChanged, this, schedule);
    connect(&debounce, &QTimer::timeout, this, &AssetWatcher::flush);
}

void
AssetWatcher::watch(QObject* owner, const QString& path)
{
    if (path.isEmpty()) {
        return;
    }
    const auto name = watchKey(path);
    if (!QDir::isAbsolutePath(name) || name.startsWith(':')) {
        return;
    }
    auto& paths = dependencies[owner];
    if (paths.contains(path)) {
        return;
    }
    if (paths.isEmpty()) {
        connect(owner,
                &QObject::destroyed,
                this,
                &AssetWatcher::clear,
                Qt::UniqueConnection);
    }
    paths.insert(path);
    auto& asset = assets[name];
    const bool first = asset.names.isEmpty();
    ++asset.names[path];
    if (first) {
        const QFileInfo info(name);
        if (info.isDir()) {
            asset.entries = entries(name);
        }
#ifdef Q_OS_WIN
        asset.created = info.birthTime();
#endif
        updateWatch(name, asset);
    }
}

void
AssetWatcher::updateWatch(const QString& name, Asset& asset)
{
    // A replacement may drop a file watch. Its nearest existing parent
    // also catches new overrides and missing directories being created.
    if (armed.contains(name) && armed.contains(asset.parent)) {
        return;
    }
    const auto parent = existingParent(QFileInfo(name));
    if (asset.parent != parent) {
        if (!asset.parent.isEmpty()) {
            releaseParent(asset.parent);
        }
        asset.parent = parent;
        ++parentUses[parent];
    }
    for (const auto& candidate : { name, parent }) {
        if (!armed.contains(candidate) && QFileInfo::exists(candidate)) {
            if (watcher.addPath(candidate)) {
                armed.insert(candidate);
            } else {
                qWarning() << "Cannot watch asset" << candidate;
            }
        }
    }
}

void
AssetWatcher::clear(QObject* owner)
{
    release(dependencies.take(owner));
}

void
AssetWatcher::release(const QSet<QString>& paths)
{
    for (const auto& path : paths) {
        const auto key = watchKey(path);
        auto it = assets.find(key);
        if (--it->names[path] == 0) {
            it->names.remove(path);
        }
        if (it->names.isEmpty()) {
            const auto parent = it->parent;
            assets.erase(it);
            removeUnused(key);
            releaseParent(parent);
        }
    }
}

void
AssetWatcher::releaseParent(const QString& parent)
{
    if (--parentUses[parent] == 0) {
        parentUses.remove(parent);
        removeUnused(parent);
    }
}

void
AssetWatcher::removeUnused(const QString& path)
{
    if (!assets.contains(path) && !parentUses.contains(path) &&
        armed.remove(path)) {
        watcher.removePath(path);
    }
}

void
AssetWatcher::replace(QObject* owner, const QSet<QString>& paths)
{
    const auto old = dependencies.value(owner);
    if (old == paths) {
        return;
    }
    if (paths.isEmpty()) {
        clear(owner);
        return;
    }
    const auto removed = old - paths;
    if (!removed.isEmpty()) {
        dependencies[owner].subtract(removed);
        release(removed);
    }
    for (const auto& path : paths - old) {
        watch(owner, path);
    }
}

void
AssetWatcher::flush()
{
    const auto events = std::exchange(pending, {});
    QSet<QString> changedPaths;
    const auto before = armed;
    const auto files = watcher.files();
    const auto dirs = watcher.directories();
    armed = QSet<QString>(files.cbegin(), files.cend());
    armed.unite(QSet<QString>(dirs.cbegin(), dirs.cend()));
    for (auto [path, asset] : assets.asKeyValueRange()) {
        // An unrelated save need not stat every absent override or sound.
        if (!events.contains(path) && !events.contains(asset.parent) &&
            armed.contains(path) == before.contains(path) &&
            armed.contains(asset.parent)) {
            continue;
        }
        updateWatch(path, asset);
        const bool present = armed.contains(path);
        bool fileChanged =
          present != before.contains(path) || events.contains(path);
        const QFileInfo info(path);
#ifdef Q_OS_WIN
        // Windows may report only the parent when an editor replaces a file
        // with one of the same size and modification time.
        const auto created = present ? info.birthTime() : QDateTime{};
        fileChanged |= std::exchange(asset.created, created) != created;
#endif
        if (!fileChanged) {
            continue;
        }
        // Directory watches also report saves within an existing file.
        // Refresh selectors only when the set of names actually changes.
        if (present && info.isDir()) {
            auto now = entries(path);
            if (asset.entries == now) {
                continue;
            }
            asset.entries = std::move(now);
        } else {
            asset.entries.reset();
        }
        for (auto it = asset.names.cbegin(); it != asset.names.cend(); ++it) {
            changedPaths.insert(it.key());
        }
    }
    if (!changedPaths.isEmpty()) {
        emit changed(changedPaths);
    }
}
} // namespace themes
