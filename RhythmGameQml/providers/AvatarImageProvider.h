//
// Created by PC on 15/09/2025.
//

#ifndef RHYTHMGAME_AVATARIMAGEPROVIDER_H
#define RHYTHMGAME_AVATARIMAGEPROVIDER_H
#include <QQuickImageProvider>
#include <filesystem>

namespace qml::providers {
class AvatarImageProvider final : public QQuickImageProvider
{
    std::vector<std::filesystem::path> assetsPaths;

  public:
    AvatarImageProvider(std::vector<std::filesystem::path> initialAssetsPaths);
    QPixmap requestPixmap(const QString& id,
                          QSize* size,
                          const QSize& requestedSize) override;
};
} // namespace qml::providers

#endif // RHYTHMGAME_AVATARIMAGEPROVIDER_H
