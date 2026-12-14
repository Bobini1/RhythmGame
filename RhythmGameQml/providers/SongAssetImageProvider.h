#ifndef RHYTHMGAME_SONGASSETIMAGEPROVIDER_H
#define RHYTHMGAME_SONGASSETIMAGEPROVIDER_H

#include <QQuickAsyncImageProvider>
#include <QThreadPool>

namespace library {
class SongAssetStore;
} // namespace library
namespace qml::providers {

class SongAssetImageProvider final : public QQuickAsyncImageProvider
{
  public:
    explicit SongAssetImageProvider(library::SongAssetStore* initialStore);
    auto requestImageResponse(const QString& id, const QSize& requestedSize)
      -> QQuickImageResponse* override;

  private:
    library::SongAssetStore* store;
    QThreadPool threadPool;
};

} // namespace qml::providers

#endif // RHYTHMGAME_SONGASSETIMAGEPROVIDER_H
