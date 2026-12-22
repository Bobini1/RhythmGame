#include "DdsHandler.h"

#include <OpenImageIO/imageio.h>

#include <QByteArray>
#include <QCache>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QIODevice>
#include <QTemporaryFile>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <mutex>
#include <vector>

namespace {

constexpr qint64 MaxImageBytes = 512LL * 1024 * 1024;

auto
qStringToOiioPath(const QString& path) -> std::string
{
    return QDir::toNativeSeparators(path).toUtf8().toStdString();
}

auto
deviceFileName(QIODevice* device) -> QString
{
    if (const auto* file = qobject_cast<QFile*>(device)) {
        return file->fileName();
    }
    return {};
}

auto
readOiioImage(const QString& path, QImage* image) -> bool
{
    if ((image == nullptr) || path.isEmpty()) {
        return false;
    }

    auto input = OIIO::ImageInput::open(qStringToOiioPath(path));
    if (!input) {
        return false;
    }

    const auto closeInput = [&input] {
        input->close();
        input.reset();
    };

    const auto& spec = input->spec();
    if (spec.width <= 0 || spec.height <= 0 || spec.nchannels <= 0 ||
        spec.width > std::numeric_limits<int>::max() ||
        spec.height > std::numeric_limits<int>::max()) {
        closeInput();
        return false;
    }

    const auto width = static_cast<int>(spec.width);
    const auto height = static_cast<int>(spec.height);
    const auto channels = static_cast<int>(spec.nchannels);
    const auto pixelCount = static_cast<qint64>(width) * height;
    if (pixelCount <= 0 || pixelCount > MaxImageBytes / 4 ||
        pixelCount > std::numeric_limits<qsizetype>::max() / channels) {
        closeInput();
        return false;
    }

    QImage result(width, height, QImage::Format_RGBA8888);
    if (result.isNull()) {
        closeInput();
        return false;
    }

    // RGBA scanlines are already tightly packed in the decoder's output format.
    if (channels == 4) {
        const bool ok = input->read_image(
          0, 0, 0, channels, OIIO::TypeDesc::UINT8, result.bits());
        closeInput();
        if (ok) {
            *image = std::move(result);
        }
        return ok;
    }

    std::vector<unsigned char> pixels(static_cast<std::size_t>(pixelCount) *
                                      static_cast<std::size_t>(channels));
    const bool readOk = input->read_image(
      0, 0, 0, channels, OIIO::TypeDesc::UINT8, pixels.data());
    closeInput();
    if (!readOk) {
        return false;
    }

    for (int y = 0; y < height; ++y) {
        auto* destination = result.scanLine(y);
        for (int x = 0; x < width; ++x) {
            const auto sourceIndex =
              (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
               static_cast<std::size_t>(x)) *
              static_cast<std::size_t>(channels);
            const auto* source = pixels.data() + sourceIndex;

            const auto r = source[0];
            const auto g = channels >= 3 ? source[1] : r;
            const auto b = channels >= 3 ? source[2] : r;
            const auto a =
              channels >= 4
                ? source[3]
                : (channels == 2 ? source[1] : static_cast<unsigned char>(255));

            const auto destinationIndex = x * 4;
            destination[destinationIndex + 0] = r;
            destination[destinationIndex + 1] = g;
            destination[destinationIndex + 2] = b;
            destination[destinationIndex + 3] = a;
        }
    }

    *image = result;
    return true;
}

auto
readFileImage(const QString& path, QImage* image) -> bool
{
    // Qt caches individual clips. Keep the underlying sheet across different
    // clip requests and screen lifetimes, without holding the lock during I/O.
    struct Sheet
    {
        QDateTime modified;
        QDateTime changed;
        qint64 size;
        QImage pixels;
    };
    static QCache<QString, Sheet> sheets(192LL * 1024 * 1024);
    static std::mutex mutex;
    const QFileInfo file(path);
    const auto key = file.absoluteFilePath();
    const auto modified = file.lastModified();
#ifdef Q_OS_WIN
    // On Windows Qt reports the last write time for metadata changes too.
    // Atomic replacements can preserve that time and the file size.
    const auto changed = file.birthTime();
#else
    const auto changed = file.metadataChangeTime();
#endif
    const auto size = file.size();
    if (!modified.isValid() || size <= 0) {
        return readOiioImage(path, image);
    }
    {
        const std::lock_guard lock(mutex);
        if (const auto* sheet = sheets.object(key);
            sheet != nullptr && sheet->modified == modified &&
            sheet->changed == changed && sheet->size == size) {
            *image = sheet->pixels;
            return true;
        }
    }
    if (!readOiioImage(path, image)) {
        return false;
    }
    const std::lock_guard lock(mutex);
    sheets.insert(
      key, new Sheet{ modified, changed, size, *image }, image->sizeInBytes());
    return true;
}

auto
readDeviceWithTemporaryFile(QIODevice* device, QImage* image) -> bool
{
    if (device == nullptr) {
        return false;
    }
    if (!device->isSequential() && !device->seek(0)) {
        return false;
    }

    QTemporaryFile temporaryFile(QDir::tempPath() +
                                 QStringLiteral("/RhythmGameDdsXXXXXX.dds"));
    if (!temporaryFile.open()) {
        return false;
    }

    const auto data = device->readAll();
    if (data.isEmpty() || temporaryFile.write(data) != data.size()) {
        return false;
    }

    temporaryFile.close();
    return readOiioImage(temporaryFile.fileName(), image);
}

} // namespace

bool
DdsHandler::canRead() const
{
    return canRead(device());
}

bool
DdsHandler::canRead(QIODevice* device)
{
    return (device != nullptr) && device->peek(4) == QByteArrayLiteral("DDS ");
}

bool
DdsHandler::read(QImage* image)
{
    if ((image == nullptr) || (device() == nullptr)) {
        return false;
    }

    QImage result;
    const auto fileName = deviceFileName(device());
    const bool readDirectly =
      !fileName.isEmpty() && readFileImage(fileName, &result);
    if (!readDirectly && !readDeviceWithTemporaryFile(device(), &result)) {
        return false;
    }

    if (clipRect.isValid()) {
        result = result.copy(clipRect);
    }
    if (scaledClipRect.isValid()) {
        result = result.copy(scaledClipRect);
    }
    *image = result;
    return !image->isNull();
}

QVariant
DdsHandler::option(const ImageOption option) const
{
    if (option == ClipRect) {
        return clipRect;
    }
    if (option == ScaledClipRect) {
        return scaledClipRect;
    }
    return {};
}

void
DdsHandler::setOption(const ImageOption option, const QVariant& value)
{
    if (option == ClipRect) {
        clipRect = value.toRect();
    } else if (option == ScaledClipRect) {
        scaledClipRect = value.toRect();
    }
}

bool
DdsHandler::supportsOption(const ImageOption option) const
{
    return option == ClipRect || option == ScaledClipRect;
}
