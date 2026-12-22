//
// Created by PC on 15/09/2025.
//

#include "AvatarImageProvider.h"
#include "support/PathToQString.h"
#include "support/QStringToPath.h"
namespace qml::providers {
AvatarImageProvider::AvatarImageProvider(
  std::vector<std::filesystem::path> initialAssetsPaths)
  : QQuickImageProvider(Pixmap)
  , assetsPaths(std::move(initialAssetsPaths))
{
}
auto
AvatarImageProvider::requestPixmap(const QString& id,
                                   QSize* size,
                                   const QSize& requestedSize) -> QPixmap
{
    const auto name = support::qStringToPath(
      QUrl::fromPercentEncoding(id.section('?', 0, 0).toUtf8()));
    for (const auto& folder : assetsPaths) {
        const auto path = folder / "avatars" / name;
        // The pixmap file cache can reuse equally sized saves within a second.
        auto pixmap = QPixmap::fromImage(QImage(support::pathToQString(path)));
        if (pixmap.isNull()) {
            continue;
        }
        if (size != nullptr) {
            *size = pixmap.size();
        }
        if (requestedSize.isValid()) {
            return pixmap.scaled(
              requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        return pixmap;
    }
    return {};
}
} // namespace qml::providers
