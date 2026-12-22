#include "DxaImageProvider.h"

#include "support/QStringToPath.h"
#include "support/dxa.h"

#include <QBuffer>
#include <QImageReader>

namespace qml::providers {
void
DxaImageProvider::loadArchive(const std::filesystem::path& path)
{
    if (loadedArchives.find(path) != loadedArchives.end()) {
        return;
    }
    auto archive = support::extractDxaToMem(path);
    if (!archive.empty()) {
        loadedArchives[path] = std::move(archive);
    }
}

DxaImageProvider::DxaImageProvider()
  : QQuickImageProvider(Pixmap)
{
}

void
DxaImageProvider::publish(const QString& path, support::DXArchive archive)
{
    const std::lock_guard lock(archiveMutex);
    loadedArchives.insert_or_assign(support::qStringToPath(path),
                                    std::move(archive));
}

QPixmap
DxaImageProvider::requestPixmap(const QString& raw,
                                QSize* size,
                                const QSize& requestedSize)
{
    std::lock_guard lock(archiveMutex);

    const auto id = QUrl::fromPercentEncoding(raw.section('?', 0, 0).toUtf8());
    auto separatorIndex = id.lastIndexOf(".dxa/", Qt::CaseInsensitive);
    if (separatorIndex == -1) {
        return {};
    }

    auto archiveName = support::qStringToPath(id.left(separatorIndex + 4));
    auto filePath = support::qStringToPath(id.mid(separatorIndex + 5));

    loadArchive(archiveName);
    auto archiveIt = loadedArchives.find(archiveName);
    if (archiveIt == loadedArchives.end()) {
        return {};
    }

    const auto& archive = archiveIt->second;

    // Look up file in archive
    auto it = archive.find(support::normalizeDxaPath(filePath));
    if (it == archive.end()) {
        return {};
    }

    const auto& segment = it->second;

    QByteArray imageData(reinterpret_cast<const char*>(segment.data.get()),
                         static_cast<qsizetype>(segment.size));
    QBuffer buffer(&imageData);
    if (!buffer.open(QIODevice::ReadOnly)) {
        return {};
    }

    QImageReader reader(&buffer);
    QImage image = reader.read();

    if (image.isNull()) {
        return {};
    }

    if (size != nullptr) {
        *size = image.size();
    }

    QPixmap pixmap = QPixmap::fromImage(image);
    if (requestedSize.isValid() && requestedSize != pixmap.size()) {
        pixmap = pixmap.scaled(
          requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    return pixmap;
}

} // namespace qml::providers
