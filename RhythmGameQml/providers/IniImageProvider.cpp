#include "IniImageProvider.h"

#include <QDir>
#include <QSettings>
#include <QTemporaryFile>
#include <QFileInfo>
#include <QtConcurrentRun>
#include <utility>

namespace qml::providers {
auto
IniImageProvider::frameKey(const QString& name) -> QString
{
#ifdef Q_OS_WIN
    return name.toCaseFolded();
#else
    return name;
#endif
}

IniImageProvider::IniImageProvider()
  : QQuickImageProvider(Pixmap)
{
}

auto
IniImageProvider::readSheet(const QString& path, bool refresh, QImage image)
  -> Sheet
{
    const auto sidecar = path + ".ini";
    const bool hasOverride = QFileInfo::exists(sidecar);
    const auto layout =
      hasOverride ? sidecar
                  : QFileInfo(path).absoluteDir().filePath("folder.ini");
    Sheet sheet;
    // A replacement may have the old size and timestamp. QSettings then
    // reuses the old data even after sync(). Give changed bytes a fresh key.
    QTemporaryFile snapshot;
    if (refresh) {
        QFile input(layout);
        if (!input.open(QIODevice::ReadOnly) || !snapshot.open() ||
            snapshot.write(input.readAll()) != input.size()) {
            return {};
        }
        snapshot.close();
    }
    QSettings settings(refresh ? snapshot.fileName() : layout,
                       QSettings::IniFormat);
    for (const auto& key : settings.childKeys()) {
        const auto rect = settings.value(key).toRect();
        if (rect.isValid()) {
            sheet.frames.insert(frameKey(key), rect);
        } else if (refresh) {
            return {};
        }
    }
    if (hasOverride) {
        settings.beginGroup("Animation");
        for (const auto& key : settings.childKeys()) {
            sheet.animation.insert(key, settings.value(key));
        }
        if (refresh && !sheet.animation.isEmpty() &&
            (sheet.animation.value("frames").toInt() <= 0 ||
             sheet.animation.value("cycle").toInt() <= 0)) {
            return {};
        }
    }
    if (sheet.frames.isEmpty() || settings.status() != QSettings::NoError ||
        (image.isNull() && !image.load(path))) {
        return {};
    }
    if (refresh) {
        for (const auto& rect : std::as_const(sheet.frames)) {
            if (!image.rect().contains(rect)) {
                return {};
            }
        }
    }
    sheet.image = std::move(image);
    return sheet;
}

auto
IniImageProvider::prepareReload(const QString& path, bool reloadPixels)
  -> QFuture<Sheet>
{
    QImage image;
    if (!reloadPixels) {
        const std::lock_guard lock(sheetsMutex);
        if (const auto* cached = sheets.object(path)) {
            image = cached->image;
        }
    }
    return QtConcurrent::run(
      [path, image] { return readSheet(path, true, image); });
}

auto
IniImageProvider::publish(const QString& path, Sheet sheet) -> FrameChanges
{
    const auto bytes = sheet.image.sizeInBytes();
    const auto animation = sheet.animation;
    FrameChanges changes;
    bool refreshTiming = true;
    {
        const std::lock_guard lock(sheetsMutex);
        if (const auto* old = sheets.object(path)) {
            if (old->image.cacheKey() == sheet.image.cacheKey()) {
                // Both maps are implicitly shared. Only compare rectangles
                // for frames that the engine actually requested.
                changes = { false, old->frames, sheet.frames };
            }
            refreshTiming = old->animation != animation;
        }
        sheets.insert(path, new Sheet(std::move(sheet)), bytes);
    }
    if (refreshTiming) {
        emit animationChanged(path, animation);
    }
    return changes;
}

auto
IniImageProvider::load(const QString& path) -> Sheet
{
    {
        const std::lock_guard lock(sheetsMutex);
        if (const auto* sheet = sheets.object(path)) {
            return *sheet;
        }
    }
    auto sheet = readSheet(path, false);
    const std::lock_guard lock(sheetsMutex);
    // A concurrent request or reload may already have published a sheet.
    if (const auto* cached = sheets.object(path)) {
        return *cached;
    }
    if (!sheet.image.isNull()) {
        sheets.insert(path, new Sheet(sheet), sheet.image.sizeInBytes());
    }
    return sheet;
}

auto
IniImageProvider::animation(const QString& path) -> QVariantMap
{
    return load(path).animation;
}

auto
IniImageProvider::requestPixmap(const QString& id,
                                QSize* size,
                                const QSize& requestedSize) -> QPixmap
{
    const auto raw = id.section('?', 0, 0);
    const auto separator = raw.lastIndexOf('/');
    const auto path = QUrl::fromPercentEncoding(raw.left(separator).toUtf8());
    const auto name =
      QUrl::fromPercentEncoding(raw.mid(separator + 1).toUtf8());
    const auto sheet = load(path);
    const auto rect = sheet.frames.value(frameKey(name));
    if (size != nullptr) {
        *size = rect.size();
    }
    if (!rect.isValid() || sheet.image.isNull()) {
        return {};
    }
    auto pixmap = QPixmap::fromImage(sheet.image.copy(rect));
    return requestedSize.isValid() ? pixmap.scaled(requestedSize) : pixmap;
}

void
SpriteSheet::setSource(const QString& value)
{
    if (path == value) {
        return;
    }
    path = value;
    disconnect(connection);
    auto* engine = qmlEngine(this);
    auto* provider =
      engine != nullptr
        ? qobject_cast<IniImageProvider*>(engine->imageProvider("ini"))
        : nullptr;
    if (provider != nullptr) {
        connection =
          connect(provider,
                  &IniImageProvider::animationChanged,
                  this,
                  [this](const QString& name, const QVariantMap& animation) {
                      if (name == path) {
                          setAnimation(animation);
                      }
                  });
        setAnimation(provider->animation(path));
    } else {
        setAnimation({});
    }
    emit sourceChanged();
}

void
SpriteSheet::setAnimation(const QVariantMap& next)
{
    if (next != metadata) {
        metadata = next;
        emit animationChanged();
    }
}
} // namespace qml::providers
