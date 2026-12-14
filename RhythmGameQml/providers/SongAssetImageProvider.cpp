#include "SongAssetImageProvider.h"

#include "library/SongAssetStore.h"

#include <QBuffer>
#include <QImageReader>
#include <QQuickImageResponse>
#include <QQuickTextureFactory>
#include <QRunnable>
#include <QThreadPool>

#include <atomic>
#include <mutex>

namespace qml::providers {
namespace {

class SongAssetImageResponse final
  : public QQuickImageResponse
  , public QRunnable
{
  public:
    SongAssetImageResponse(library::SongAssetStore* initialStore,
                           QString idArg,
                           QSize initialRequestedSize)
      : store(initialStore)
      , id(std::move(idArg))
      , requestedSize(initialRequestedSize)
    {
        setAutoDelete(false);
    }

    void run() override
    {
        try {
            if (!cancelled.load()) {
                auto contents =
                  store->read(library::SongAssetStore::pathFromUrl(
                                QStringLiteral("image://song-assets/") + id),
                              &cancelled);
                if (!cancelled.load()) {
                    auto buffer = QBuffer{ &contents };
                    if (!buffer.open(QIODevice::ReadOnly)) {
                        throw std::runtime_error(
                          "Could not open archived image buffer");
                    }
                    auto reader = QImageReader{ &buffer };
                    reader.setAutoTransform(true);
                    if (requestedSize.isValid()) {
                        reader.setScaledSize(requestedSize);
                    }
                    auto loaded = reader.read();
                    std::scoped_lock lock{ mutex };
                    if (loaded.isNull()) {
                        error = reader.errorString();
                    } else {
                        image = std::move(loaded);
                    }
                }
            }
        } catch (const std::exception& exception) {
            if (!cancelled.load()) {
                std::scoped_lock lock{ mutex };
                error = QString::fromUtf8(exception.what());
            }
        }
        emit finished();
    }

    auto textureFactory() const -> QQuickTextureFactory* override
    {
        std::scoped_lock lock{ mutex };
        return image.isNull()
                 ? nullptr
                 : QQuickTextureFactory::textureFactoryForImage(image);
    }

    auto errorString() const -> QString override
    {
        std::scoped_lock lock{ mutex };
        return error;
    }

    void cancel() override { cancelled.store(true); }

  private:
    library::SongAssetStore* store;
    QString id;
    QSize requestedSize;
    mutable std::mutex mutex;
    QImage image;
    QString error;
    std::atomic_bool cancelled = false;
};

} // namespace

SongAssetImageProvider::SongAssetImageProvider(
  library::SongAssetStore* initialStore)
  : store(initialStore)
{
    threadPool.setMaxThreadCount(1);
}

auto
SongAssetImageProvider::requestImageResponse(const QString& id,
                                             const QSize& requestedSize)
  -> QQuickImageResponse*
{
    auto* response = new SongAssetImageResponse{ store, id, requestedSize };
    threadPool.start(response);
    return response;
}

} // namespace qml::providers
