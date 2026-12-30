#pragma once

#include <QCache>
#include <QFuture>
#include <QQuickImageProvider>
#include <QQmlEngine>
#include <QtQmlIntegration/qqmlintegration.h>
#include <mutex>

namespace qml::providers {

class IniImageProvider final : public QQuickImageProvider
{
    Q_OBJECT
  public:
    struct Sheet
    {
        QImage image;
        QHash<QString, QRect> frames;
        QVariantMap animation;
    };
    struct FrameChanges
    {
        bool pixelsChanged = true;
        QHash<QString, QRect> previous;
        QHash<QString, QRect> current;
        auto affects(const QString& name) const -> bool
        {
            return pixelsChanged || previous.value(name) != current.value(name);
        }
    };
    IniImageProvider();
    static auto frameKey(const QString& name) -> QString;
    auto prepareReload(const QString& path, bool reloadPixels)
      -> QFuture<Sheet>;
    auto publish(const QString& path, Sheet sheet) -> FrameChanges;
    auto animation(const QString& path) -> QVariantMap;
    auto requestPixmap(const QString& id,
                       QSize* size,
                       const QSize& requestedSize) -> QPixmap override;
  signals:
    void animationChanged(const QString& path, const QVariantMap& animation);

  private:
    static auto readSheet(const QString& path, bool refresh, QImage image = {})
      -> Sheet;
    auto load(const QString& path) -> Sheet;
    QCache<QString, Sheet> sheets{ 96LL * 1024 * 1024 };
    std::mutex sheetsMutex;
};

// Animation and crop data always come from the same accepted sheet.
class SpriteSheet : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(
      QString source READ source WRITE setSource NOTIFY sourceChanged FINAL)
    Q_PROPERTY(
      QVariantMap animation READ animation NOTIFY animationChanged FINAL)
  public:
    auto source() const -> QString { return path; }
    void setSource(const QString& value);
    auto animation() const -> QVariantMap { return metadata; }
  signals:
    void sourceChanged();
    void animationChanged();

  private:
    void setAnimation(const QVariantMap& next);
    QString path;
    QVariantMap metadata;
    QMetaObject::Connection connection;
};
} // namespace qml::providers
