#include "LiveImages.h"

#include "DxaImageProvider.h"
#include "IniImageProvider.h"
#include "themes/AssetWatcher.h"
#include "support/QStringToPath.h"
#include "themes/lr2/Lr2FontCache.h"
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlAbstractUrlInterceptor>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QPointer>
#include <QRawFont>
#include <QQuickWindow>
#include <QQuickItem>
#include <QScopedValueRollback>
#include <QThread>
#include <QUrlQuery>
#include <QtConcurrentRun>
#include <algorithm>
#include <mutex>
#include <utility>

namespace qml::providers {
namespace {
auto
versioned(QUrl url, quint64 revision) -> QUrl
{
    QUrlQuery query(url);
    query.removeAllQueryItems("_rg");
    query.addQueryItem("_rg", QString::number(revision));
    url.setQuery(query);
    return url;
}

// One watch per asset, one cache revision per requested image or atlas crop.
using ImageId = QPair<QString, QString>;

struct ImageSource
{
    QString file;
    QString provider;
    QString frame{};
    auto key() const -> QString { return provider + "|" + file; }
    auto id() const -> ImageId { return { key(), frame }; }
};

auto
identify(const QUrl& url) -> ImageSource
{
    if (url.isLocalFile()) {
        return { url.toLocalFile(), {} };
    }
    if (url.scheme() != "image") {
        return {};
    }
    const auto host = url.host();
    auto path = url.path().mid(1);
    if (host == "ini") {
        path.truncate(std::max<qsizetype>(0, path.lastIndexOf('/')));
        return { path, host, IniImageProvider::frameKey(url.fileName()) };
    } else if (host == "dxa") {
        const auto end = path.lastIndexOf(".dxa/", Qt::CaseInsensitive);
        if (end < 0) {
            return {};
        }
        path.truncate(end + 4);
    } else if (host == "lr2font") {
        if (path.startsWith('/') && path.size() > 2 && path[2] == ':') {
            path.remove(0, 1);
        }
    } else if (host != "avatar") {
        return {};
    }
    return { path, host };
}

auto
canLoadAsset(const QSet<QString>& files) -> bool
{
    for (const auto& file : files) {
        if (!QFileInfo(file).isFile()) {
            continue;
        }
        const auto ext = QFileInfo(file).suffix().toLower();
        if (ext == "ttf" || ext == "ttc" || ext == "otf") {
            return QRawFont(file, 16).isValid();
        }
        if (ext == "avi" || ext == "mpg" || ext == "mp4" || ext == "wmv" ||
            ext == "mov" || ext == "mkv" || ext == "mpeg") {
            return true;
        }
        if (!QImage(file).isNull()) {
            return true;
        }
    }
    return false;
}

class LiveImages final
  : public QObject
  , public QQmlAbstractUrlInterceptor
{
    QQmlEngine& engine;
    QStringList roots;
    const QStringList avatars;
    // The QML loader can call intercept on a worker. Only the small URL
    // table is shared. File access and notifications happen outside the lock.
    std::mutex mutex;
    QHash<QString, QHash<QString, quint64>> revisions;
    QSet<ImageId> unindexed;
    struct Watch
    {
        ImageSource source;
        QSet<QString> files;
        quint64 request = 0;
        bool reloadPixels = false;
    };
    QHash<QString, Watch> watches;
    QMultiHash<QString, QString> keysByFile;
    QHash<ImageId, QList<QPointer<QObject>>> consumers;
    QUrl publishing;
    QHash<ImageId, quint64> pendingUpdates;

  public:
    LiveImages(QQmlEngine& target,
               const QStringList& themeRoots,
               QStringList avatarRoots)
      : QObject(&target)
      , engine(target)
      , avatars(std::move(avatarRoots))
    {
        for (const auto& root : themeRoots) {
            if (!root.isEmpty()) {
                roots.append(QDir(root).absolutePath() + "/");
            }
        }
        auto& fonts = themes::lr2::Lr2FontCache::instance();
        fonts.enableReload();
        connect(&fonts,
                &themes::lr2::Lr2FontCache::fontChanged,
                this,
                [this](const QString& path) {
                    const auto key = ImageSource{ path, "lr2font" }.key();
                    updateSources(key);
                });
        connect(&themes::AssetWatcher::instance(),
                &themes::AssetWatcher::changed,
                this,
                [this](const QSet<QString>& paths) {
                    QSet<QString> affected;
                    for (const auto& file : paths) {
                        const auto [first, last] = keysByFile.equal_range(file);
                        for (auto it = first; it != last; ++it) {
                            affected.insert(it.value());
                        }
                    }
                    for (const auto& key : std::as_const(affected)) {
                        refresh(key, watches[key], paths);
                    }
                });
    }

    auto intercept(const QUrl& url, DataType type) -> QUrl override
    {
        if (type != UrlString) {
            return url;
        }
        const auto source = identify(url);
        if (source.file.isEmpty()) {
            return url;
        }
        if (source.provider.isEmpty()) {
            if (std::ranges::none_of(roots, [&](const QString& root) {
                    return source.file.startsWith(root);
                })) {
                return url;
            }
            const auto ext = source.file.section('.', -1).toLower();
            if (ext == "qml" || ext == "js" || ext == "json" || ext == "ini" ||
                ext == "ogg" || ext == "mp3" || ext == "wav" || ext == "flac" ||
                ext == "qm" || ext == "csv" || ext == "lr2skin" ||
                source.file.endsWith('/')) {
                return url;
            }
        }
        const auto id = source.id();
        // Qt resolves URLs on load, including for cached images. Only a
        // new request for this asset can add a consumer to its index.
        const bool loading = !QThread::isMainThread() || url != publishing;
        quint64 revision = 0;
        {
            const std::lock_guard lock(mutex);
            if (loading) {
                unindexed.insert(id);
            }
            auto& images = revisions[id.first];
            if (images.isEmpty()) {
                QMetaObject::invokeMethod(
                  this,
                  [this, source] { track(source); },
                  Qt::QueuedConnection);
            }
            revision = images[id.second];
        }
        return revision != 0 ? versioned(url, revision) : url;
    }

  private:
    void track(const ImageSource& source)
    {
        // The font cache watches its own definition and texture pages.
        if (source.provider == "lr2font") {
            return;
        }
        auto& watch = watches[source.key()];
        watch.source = source;
        auto& files = watch.files;
        if (source.provider == "avatar") {
            for (const auto& root : avatars) {
                files.insert(QDir(root).filePath(source.file));
            }
        } else {
            files.insert(source.file);
            const QFileInfo file(source.file);
            if (source.provider == "ini") {
                files.insert(source.file + ".ini");
                files.insert(file.absoluteDir().filePath("folder.ini"));
            } else if (file.suffix().isEmpty()) {
                for (const auto& ext :
                     { "png", "jpg", "jpeg", "svg", "webp" }) {
                    files.insert(source.file + "." + ext);
                }
            }
        }
        for (const auto& file : std::as_const(files)) {
            keysByFile.insert(file, source.key());
            themes::AssetWatcher::instance().watch(this, file);
        }
    }

    template<typename T, typename Publish>
    void whenReady(const QString& key, QFuture<T> task, Publish publish)
    {
        const auto request = ++watches[key].request;
        task.then(
          this,
          [this, key, request, publish = std::move(publish)](QFuture<T> ready) {
              if (watches[key].request == request) {
                  publish(ready.takeResult());
              }
          });
    }

    void refresh(const QString& key, Watch& watch, const QSet<QString>& changed)
    {
        const auto& source = watch.source;
        const auto& file = source.file;
        if (source.provider == "ini") {
            auto* provider =
              qobject_cast<IniImageProvider*>(engine.imageProvider("ini"));
            if (provider == nullptr ||
                (!changed.contains(file) && !changed.contains(file + ".ini") &&
                 QFileInfo::exists(file + ".ini"))) {
                return;
            }
            // A newer INI edit may supersede an in-flight PNG replacement.
            // Reuse the old pixels only after a valid replacement was
            // published.
            watch.reloadPixels |= changed.contains(file);
            whenReady(
              key,
              provider->prepareReload(file, watch.reloadPixels),
              [this, key, provider = QPointer(provider), file](
                IniImageProvider::Sheet sheet) {
                  if (!provider || sheet.image.isNull()) {
                      qWarning()
                        << "Keeping previous sprite sheet after invalid edit"
                        << file;
                      return;
                  }
                  watches[key].reloadPixels = false;
                  updateSources(key, provider->publish(file, std::move(sheet)));
              });
            return;
        }
        if (source.provider == "dxa") {
            whenReady(key,
                      QtConcurrent::run([file] {
                          return support::extractDxaToMem(
                            support::qStringToPath(file));
                      }),
                      [this, key, file](support::DXArchive archive) {
                          auto* dxa = dynamic_cast<DxaImageProvider*>(
                            engine.imageProvider("dxa"));
                          if (!dxa || archive.empty()) {
                              return;
                          }
                          dxa->publish(file, std::move(archive));
                          updateSources(key);
                      });
            return;
        }
        whenReady(key,
                  QtConcurrent::run(canLoadAsset, watch.files),
                  [this, key](bool valid) {
                      if (valid) {
                          updateSources(key);
                      } else {
                          qWarning()
                            << "Keeping previous asset after invalid edit"
                            << key;
                      }
                  });
    }

    void updateSources(const QString& key,
                       const IniImageProvider::FrameChanges& changes = {})
    {
        const std::lock_guard lock(mutex);
        for (auto [frame, revision] : revisions[key].asKeyValueRange()) {
            if (!changes.affects(frame)) {
                continue;
            }
            if (pendingUpdates.isEmpty()) {
                QMetaObject::invokeMethod(
                  this, &LiveImages::applyUpdates, Qt::QueuedConnection);
            }
            pendingUpdates.insert({ key, frame }, ++revision);
        }
    }

    auto absoluteSource(QObject* item, const QUrl& original) const -> QUrl
    {
        if (!original.isRelative() || original.isEmpty()) {
            return original;
        }
        // resolvedUrl() would run our own interceptor and count a new load.
        auto* context = qmlContext(item);
        const auto base = context != nullptr ? context->baseUrl() : QUrl{};
        return (base.isEmpty() ? engine.baseUrl() : base).resolved(original);
    }

    void indexConsumers()
    {
        // The URL interceptor sees no owner. Discover ordinary Qt Quick
        // images lazily on the first edit, never during normal playback.
        consumers.clear();
        // Include hidden preloads and delegates whose visual and QObject
        // parents differ. A sourceChanged handler can destroy other items.
        QSet<QObject*> seen;
        QList<QObject*> pending;
        for (auto* window : QGuiApplication::allWindows()) {
            if (auto* quick = qobject_cast<QQuickWindow*>(window)) {
                pending.append(quick->contentItem());
            }
        }
        if (auto* app = qobject_cast<QQmlApplicationEngine*>(&engine)) {
            pending.append(app->rootObjects());
        }
        while (!pending.isEmpty()) {
            auto* item = pending.takeLast();
            if (item == nullptr || seen.contains(item)) {
                continue;
            }
            seen.insert(item);
            pending.append(item->children());
            if (auto* visual = qobject_cast<QQuickItem*>(item)) {
                for (auto* child : visual->childItems()) {
                    pending.append(child);
                }
            }
            const auto* meta = item->metaObject();
            if (meta->indexOfProperty("source") < 0 ||
                (meta->indexOfProperty("sourceSize") < 0 &&
                 meta->indexOfProperty("frameWidth") < 0 &&
                 !item->inherits("QQuickFontLoader"))) {
                continue;
            }
            if (qmlEngine(item) == &engine) {
                const auto url =
                  absoluteSource(item, item->property("source").toUrl());
                const auto source = identify(url);
                if (!source.file.isEmpty()) {
                    consumers[source.id()].append(item);
                }
            }
        }
    }

    void applyUpdates()
    {
        const auto batch = std::exchange(pendingUpdates, {});
        bool discover = false;
        {
            const std::lock_guard lock(mutex);
            for (auto it = batch.cbegin(); it != batch.cend(); ++it) {
                if (unindexed.contains(it.key())) {
                    unindexed.clear();
                    discover = true;
                    break;
                }
            }
        }
        if (discover) {
            indexConsumers();
        }
        for (const auto& [id, revision] : batch.asKeyValueRange()) {
            // A delegate may be destroyed or reused by a sourceChanged
            // handler, even while we are delivering this batch.
            const auto targets = consumers.value(id);
            for (const auto& item : targets) {
                if (!item) {
                    continue;
                }
                const auto original = item->property("source").toUrl();
                const auto url = absoluteSource(item, original);
                if (identify(url).id() != id) {
                    continue;
                }
                const QScopedValueRollback guard(publishing,
                                                 versioned(url, revision));
                // QObject::setProperty retains the author's QML binding.
                item->setProperty("source", versioned(original, revision));
            }
        }
    }
};
}

void
enableLiveImages(QQmlEngine& engine,
                 const QStringList& themeRoots,
                 const QStringList& avatarRoots)
{
    engine.addUrlInterceptor(new LiveImages(engine, themeRoots, avatarRoots));
}
} // namespace qml::providers
