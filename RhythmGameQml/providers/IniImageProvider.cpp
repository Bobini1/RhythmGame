//
// Created by bobini on 04.09.23.
//

#include <QSettings>
#include "IniImageProvider.h"

#include <QFileInfo>
#include <spdlog/spdlog.h>

namespace qml::providers {
auto
IniImageProvider::requestPixmap(const QString& id,
                                QSize* size,
                                const QSize& requestedSize) -> QPixmap
{
    const auto separator = id.lastIndexOf('/');
    const auto path = id.left(separator);
    const auto name = id.mid(separator + 1);
    auto ini = QFileInfo(path + ".ini");
    if (!ini.exists()) {
        ini.setFile(path.left(path.lastIndexOf('/')) + "/folder.ini");
        if (!ini.exists()) {
            spdlog::warn("Could not find the ini file for {}",
                         id.toStdString());
            return {};
        }
    }

    // Qt caches requested pixmaps. Keep the decoded sheet and its rectangle
    // table so requesting another frame needs only one crop.
    const auto imageModified = QFileInfo(path).lastModified();
    const auto iniModified = ini.lastModified();
    QImage image;
    QRect rect;
    {
        const std::lock_guard lock(sheetsMutex);
        if (const auto* sheet = sheets.object(path);
            sheet != nullptr && sheet->imageModified == imageModified &&
            sheet->iniModified == iniModified) {
            image = sheet->image;
            rect = sheet->frames.value(name);
        }
    }
    if (image.isNull()) {
        const QSettings settings(ini.filePath(), QSettings::IniFormat);
        QHash<QString, QRect> frames;
        for (const auto& key : settings.childKeys()) {
            const auto frame = settings.value(key).toRect();
            if (frame.isValid()) {
                frames.insert(key, frame);
            }
        }
        rect = frames.value(name);
        if (!frames.isEmpty() && image.load(path)) {
            const std::lock_guard lock(sheetsMutex);
            sheets.insert(
              path,
              new Sheet{ image, std::move(frames), imageModified, iniModified },
              image.sizeInBytes());
        }
    }
    if (!rect.isValid()) {
        // Preserve the platform-specific case matching used by QSettings.
        rect =
          QSettings(ini.filePath(), QSettings::IniFormat).value(name).toRect();
    }
    if (size != nullptr) {
        *size = rect.size();
    }
    if (!rect.isValid() || image.isNull()) {
        return {};
    }
    auto pixmap = QPixmap::fromImage(image.copy(rect));
    if (requestedSize.isValid()) {
        return pixmap.scaled(requestedSize);
    }
    return pixmap;
}
IniImageProvider::IniImageProvider()
  : QQuickImageProvider(Pixmap)
{
}
} // namespace qml::providers
