//
// Created by PC on 15/09/2025.
//

#include "AvatarImageProvider.h"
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
    for (const auto& folder : assetsPaths) {
        auto path = folder / "avatars" / id.toStdString();
        QPixmap pixmap(QString::fromStdString(path.string()));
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