#include "ThemeHotReload.h"

#include "AssetWatcher.h"
#include <QFileInfo>
#include <QQmlAbstractUrlInterceptor>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QSet>
#include <private/qqmlcomponent_p.h>
#include <private/qqmlcontextdata_p.h>
#include <private/qqmlmetatype_p.h>
#include <private/qqmlpreviewobjectpatch_p.h>
#include <private/qqmlscriptdata_p.h>
#include <private/qqmltypeloader_p.h>
#include <private/qv4engine_p.h>
#include <private/qv4mm_p.h>
#include <private/qv4object_p.h>
#include <private/qv4scopedvalue_p.h>
#include <algorithm>
#include <memory>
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

void
replaceScriptReferences(QV4::ExecutionEngine& js,
                        const QSet<QString>& documents,
                        const QQmlRefPointer<QQmlScriptData>& script)
{
    // Qt reads this list when it creates a component, including one cached
    // by Qt.createComponent(). Leave ordinary scripts in live instances alone.
    const auto update = [&](const auto& consumer) {
        for (auto& dependency : consumer->dependentScripts) {
            if (dependency->url == script->url) {
                dependency = script;
            }
        }
    };
    const auto units = js.compilationUnits();
    for (const auto& path : documents) {
        if (!path.endsWith(".qml", Qt::CaseInsensitive)) {
            continue;
        }
        const auto document = QUrl::fromLocalFile(path);
        // A lazy delegate can be compiled before its first instantiation.
        const auto cached = QQmlMetaType::obtainCompilationUnit(document);
        if (cached) {
            update(cached);
        } else if (js.typeLoader()->isTypeLoaded(
                     QQmlMetaType::normalizedUrl(document))) {
            // A failed first import can leave an error in the loader with
            // no compilation unit to patch. Let the next open retry it.
            js.typeLoader()->removeFromCache(document);
        }
        // Earlier versions can still back live contexts after a QML edit.
        const auto [first, last] = units.equal_range(document);
        for (auto it = first; it != last; ++it) {
            const auto& base = (*it)->baseCompilationUnit();
            if (base != cached) {
                update(base);
            }
        }
    }
}

// An existing QML context keeps its evaluated imports independently of
// the component factory. Only shared libraries have one value per engine.
void
replaceSharedImport(const QQmlRefPointer<QQmlContextData>& context,
                    const QQmlRefPointer<QQmlScriptData>& script,
                    const QV4::Value& value)
{
    for (auto child = context->childContexts(); child;
         child = child->nextChild()) {
        replaceSharedImport(child, script, value);
    }
    if (!context->isValid() || context->isJSContext()) {
        return;
    }
    const auto unit = context->typeCompilationUnit();
    if (!unit) {
        return;
    }
    const auto& scripts = *unit->dependentScriptsPtr();
    for (qsizetype i = 0; i < scripts.size(); ++i) {
        if (scripts.at(i) != script) {
            continue;
        }
        QV4::Scope scope(unit->engine);
        QV4::ScopedObject imports(scope, context->importedScripts());
        if (imports != nullptr) {
            imports->put(static_cast<uint>(i), value);
        }
    }
}

auto
reloadScript(QQmlEngine& engine,
             const QUrl& url,
             const QSet<QString>& documents)
  -> QQmlRefPointer<QV4::ExecutableCompilationUnit>
{
    auto* js = engine.handle();
    js->typeLoader()->removeFromCache(url);

    // Let QML compile the script and resolve its own imports. Creating this
    // object evaluates a library once, without borrowing a screen's scope.
    QQmlComponent importer(&engine);
    importer.setData("import QtQml\nimport \"" + url.toEncoded() +
                       "\" as Updated\nQtObject {}",
                     {});
    if (!importer.isReady()) {
        qWarning().noquote()
          << "Cannot reload" << url.toLocalFile() << importer.errorString();
        return {};
    }
    const auto unit = QQmlComponentPrivate::get(&importer)->compilationUnit();
    const auto& scripts = *unit->dependentScriptsPtr();
    if (scripts.size() != 1 || scripts.first()->url != url) {
        return {};
    }
    const auto& script = scripts.first();
    std::unique_ptr<QObject> instance;
    QQmlRefPointer<QV4::ExecutableCompilationUnit> library;
    if (script->compilationUnit()->isSharedLibrary()) {
        // An exception at the top level is reported through warnings even
        // when create() succeeds with a partially initialized library.
        bool failed = false;
        const auto report = [&](const QList<QQmlError>& errors) {
            for (const auto& error : errors) {
                if (error.url() == url) {
                    failed = true;
                }
            }
        };
        const auto warnings =
          QObject::connect(&engine, &QQmlEngine::warnings, &importer, report);
        instance.reset(importer.create());
        QObject::disconnect(warnings);
        library = js->compilationUnitForUrl(url);
        if (failed || !instance || !library ||
            library->baseCompilationUnit() != script->compilationUnit()) {
            return {};
        }
    }

    replaceScriptReferences(*js, documents, script);
    if (library) {
        QV4::Scope scope(js);
        QV4::ScopedValue value(scope, library->value());
        if (!value->isEmpty()) {
            replaceSharedImport(
              QQmlContextData::get(engine.rootContext()), script, *value);
        }
    }
    return library;
}

class ThemeWatcher final
  : public QObject
  , public QQmlAbstractUrlInterceptor
{
    QQmlEngine& engine;
    const QList<QUrl> roots;
    QSet<QString> documents;

  public:
    ThemeWatcher(QQmlEngine& target, QList<QUrl> themeRoots)
      : QObject(&target)
      , engine(target)
      , roots(std::move(themeRoots))
    {
        connect(&themes::AssetWatcher::instance(),
                &themes::AssetWatcher::changed,
                this,
                &ThemeWatcher::filesChanged);
        QV4::ExecutionEngine::setPreviewing(true);
    }

    ~ThemeWatcher() override { QV4::ExecutionEngine::setPreviewing(false); }

    void filesChanged(const QSet<QString>& changed)
    {
        QQmlRefPointer<QV4::ExecutableCompilationUnit> library;
        QList<QUrl> qml;
        for (const auto& path : changed) {
            if (!documents.contains(path) || !QFileInfo::exists(path)) {
                continue;
            }
            const auto url = QUrl::fromLocalFile(path);
            if (path.endsWith(".js", Qt::CaseInsensitive)) {
                if (auto updated = reloadScript(engine, url, documents)) {
                    library = std::move(updated);
                }
            } else {
                qml.append(url);
            }
        }
        // refreshBindings visits the whole engine. Once per batch is enough,
        // and no functions in the QML documents need to be remapped.
        if (library) {
            QQmlPreview::refreshBindings(library, library);
        }
        for (const auto& url : qml) {
            reload(engine, url);
        }
    }

    auto intercept(const QUrl& url, DataType type) -> QUrl override
    {
        const bool script = type == JavaScriptFile &&
                            url.path().endsWith(".js", Qt::CaseInsensitive);
        if ((type == QmlFile || script) && url.isLocalFile() &&
            std::ranges::any_of(
              roots, [&](const QUrl& root) { return root.isParentOf(url); })) {
            // The QML loader can call this on a worker thread.
            QMetaObject::invokeMethod(
              this,
              [this, path = url.toLocalFile()] {
                  if (!documents.contains(path)) {
                      documents.insert(path);
                      themes::AssetWatcher::instance().watch(this, path);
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
