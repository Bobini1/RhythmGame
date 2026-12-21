#include "ThemeHotReload.h"

#include <QFileSystemWatcher>
#include <QQmlAbstractUrlInterceptor>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QSet>
#include <QTimer>
#include <private/qqmlcomponent_p.h>
#include <private/qqmlmetatype_p.h>
#include <private/qqmlpreviewobjectpatch_p.h>
#include <private/qqmltypeloader_p.h>
#include <private/qv4engine_p.h>
#include <private/qv4mm_p.h>
#include <algorithm>
#include <utility>

namespace {
// Qt 6.12's QQmlInPlacePreviewHandler performs these steps via the debugger.
// We have one engine and only reload local documents on its own thread.
void
reload(QQmlEngine& engine, const QUrl& url)
{
    auto* js = engine.handle();
    auto* loader = js->typeLoader();
    if (!loader->isTypeLoaded(QQmlMetaType::normalizedUrl(url))) {
        return;
    }

    // Retain the current unit while the loader compiles its replacement.
    const auto previous = js->compilationUnitForUrl(url);
    while (const auto cached = QQmlMetaType::obtainCompilationUnit(url)) {
        QQmlMetaType::deepClearCompositeType(cached);
    }
    loader->removeFromCache(url);

    QQmlComponent component(&engine, url, QQmlComponent::PreferSynchronous);
    if (!component.isReady()) {
        qWarning().noquote()
          << "Cannot reload" << url.toLocalFile() << component.errorString();
        return;
    }
    if (!previous) {
        return;
    }

    const auto replacement =
      QQmlComponentPrivate::get(&component)->compilationUnit();
    auto objects = js->memoryManager->findObjectsForCompilationUnits(
      { previous->baseCompilationUnit() });
    const auto result = QQmlPreview::applyDiff(objects, previous, replacement);
    if (result == QQmlPreview::PatchResult::Failed) {
        qWarning() << "Restart to apply this theme change:"
                   << url.toLocalFile();
        return;
    }

    QQmlPreview::redirectResolvedTypeReferences(
      js, previous->baseCompilationUnit(), replacement->baseCompilationUnit());
    if (result == QQmlPreview::PatchResult::PatchedInPlace) {
        QQmlPreview::refreshBindings(previous, replacement);
    } else {
        // Rebuilt objects have new bindings. Retire only the old expressions.
        QQmlPreview::refreshBindings(previous);
    }
    qInfo() << "Reloaded" << url.toLocalFile();
}

class ThemeWatcher final
  : public QObject
  , public QQmlAbstractUrlInterceptor
{
    QQmlEngine& engine;
    const QList<QUrl> roots;
    QFileSystemWatcher watcher;
    QTimer debounce;
    QSet<QString> pending;

  public:
    ThemeWatcher(QQmlEngine& target, QList<QUrl> themeRoots)
      : QObject(&target)
      , engine(target)
      , roots(std::move(themeRoots))
    {
        debounce.setSingleShot(true);
        debounce.setInterval(150);
        connect(&watcher,
                &QFileSystemWatcher::fileChanged,
                this,
                [this](const QString& path) {
                    pending.insert(path);
                    debounce.start();
                });
        connect(&debounce, &QTimer::timeout, this, [this] {
            for (const auto& path : std::exchange(pending, {})) {
                // Editors often save by replacing the file, losing its watch.
                if (!watcher.files().contains(path) && !watcher.addPath(path)) {
                    qWarning() << "Cannot watch theme file" << path;
                    continue;
                }
                reload(engine, QUrl::fromLocalFile(path));
            }
        });
        QV4::ExecutionEngine::setPreviewing(true);
    }

    ~ThemeWatcher() override { QV4::ExecutionEngine::setPreviewing(false); }

    auto intercept(const QUrl& url, DataType type) -> QUrl override
    {
        if (type == QmlFile && url.isLocalFile() &&
            std::ranges::any_of(
              roots, [&](const QUrl& root) { return root.isParentOf(url); })) {
            // The QML loader can call this on a worker thread.
            QMetaObject::invokeMethod(
              this,
              [this, path = url.toLocalFile()] {
                  if (!watcher.files().contains(path)) {
                      watcher.addPath(path);
                  }
              },
              Qt::QueuedConnection);
        }
        return url;
    }
};
} // namespace

void
themes::enableHotReload(QQmlEngine& engine, QList<QUrl> themeRoots)
{
    engine.addUrlInterceptor(new ThemeWatcher(engine, std::move(themeRoots)));
}
