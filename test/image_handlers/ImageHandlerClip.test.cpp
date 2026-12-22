#include "plugins/cim/CimHandler.h"
#include "plugins/dds/DdsHandler.h"
#include "plugins/tga/TgaHandler.h"

#include <catch2/catch_test_macros.hpp>

#include <QBuffer>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QRect>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QThread>

namespace {

template<typename Handler>
QImage
readFixture(const QByteArray& fixture,
            const QImageIOHandler::ImageOption option,
            const QRect& clipRect = {})
{
    QBuffer buffer;
    buffer.setData(fixture);
    if (!buffer.open(QIODevice::ReadOnly)) {
        return {};
    }

    Handler handler;
    handler.setDevice(&buffer);
    if (clipRect.isValid()) {
        handler.setOption(option, clipRect);
    }

    QImage image;
    if (!handler.read(&image)) {
        return {};
    }
    return image;
}

template<typename Handler>
void
checkClipOptions(const QByteArray& fixture)
{
    const QImage full =
      readFixture<Handler>(fixture, QImageIOHandler::ClipRect);
    REQUIRE(full.size() == QSize(4, 4));

    const QRect clipRect(2, 0, 2, 2);
    const QImage clipped =
      readFixture<Handler>(fixture, QImageIOHandler::ClipRect, clipRect);
    const QImage scaledClipped =
      readFixture<Handler>(fixture, QImageIOHandler::ScaledClipRect, clipRect);

    REQUIRE(clipped.size() == clipRect.size());
    CHECK(clipped == full.copy(clipRect));
    REQUIRE(scaledClipped.size() == clipRect.size());
    CHECK(scaledClipped == full.copy(clipRect));
}

} // namespace

TEST_CASE("DDS decoder honors source clip rectangles", "[image][dds][lr2]")
{
    const auto fixture = QByteArray::fromBase64(
      "RERTIHwAAAAHEAoABAAAAAQAAAAQAAAAAAAAAAMAAABJTUFHRU1BR0lDSwAAAAAAAAAA"
      "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAACAAAAAEAAAARFhUNQAAAAAAAAAAAAAAAAAA"
      "AAAAAAAACBBAAAAAAAAAAAAAAAAAAAAAAAAABf//////////APj19QoKAAU/8AMAAADb"
      "viS5raKqqgAFBwAAAAAA+98KUquqqqo=");
    checkClipOptions<DdsHandler>(fixture);

    SECTION(
      "cached file reads share the unclipped sheet and detect replacement")
    {
        QTemporaryDir directory;
        QFile file(directory.filePath("sheet.dds"));
        REQUIRE(file.open(QIODevice::WriteOnly));
        REQUIRE(file.write(fixture) == fixture.size());
        file.close();
        const auto read = [&](QRect rect) {
            REQUIRE(file.open(QIODevice::ReadOnly));
            DdsHandler handler;
            handler.setDevice(&file);
            handler.setOption(QImageIOHandler::ClipRect, rect);
            QImage image;
            const auto ok = handler.read(&image);
            file.close();
            return ok ? image : QImage{};
        };
        const auto full =
          readFixture<DdsHandler>(fixture, QImageIOHandler::ClipRect);
        const QRect clip(1, 0, 2, 2);
        CHECK(read(clip) == full.copy(clip));
        CHECK(read({}) == full);
        // Change the first DXT5 block's two color endpoints. Vary the size
        // too, so this also works on filesystems with coarse timestamps.
        auto replacement = fixture;
        replacement.replace(136, 4, QByteArray(4, '\0'));
        replacement.append('\0');
        const auto expected =
          readFixture<DdsHandler>(replacement, QImageIOHandler::ClipRect);
        REQUIRE_FALSE(expected.isNull());
        REQUIRE(expected != full);
        REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        REQUIRE(file.write(replacement) == replacement.size());
        file.close();
        CHECK(read({}) == expected);

#ifdef Q_OS_WIN
        // Some editors preserve both the size and last-write time. Give the
        // replacement a distinct creation time on Windows.
        const auto modified = QFileInfo(file).lastModified();
        QThread::msleep(20);
        QSaveFile restored(file.fileName());
        REQUIRE(restored.open(QIODevice::WriteOnly));
        REQUIRE(restored.write(fixture + '\0') == replacement.size());
        REQUIRE(restored.flush());
        REQUIRE(
          restored.setFileTime(modified, QFileDevice::FileModificationTime));
        REQUIRE(restored.commit());
        CHECK(read(clip) == full.copy(clip));
        CHECK(read({}) == full);
#endif
    }
}

TEST_CASE("TGA decoder honors source clip rectangles", "[image][tga][lr2]")
{
    checkClipOptions<TgaHandler>(QByteArray::fromBase64(
      "AAACAAAAAAAAAAAABAAEACAoAAD//wAA//8A/wD/AP8A/wAA//8AAP//AP8A/wD/AP//"
      "AAD//wAA/////////////wAA//8AAP///////////w=="));
}

TEST_CASE("CIM decoder honors source clip rectangles", "[image][cim][lr2]")
{
    checkClipOptions<CimHandler>(
      QByteArray::fromBase64("eJxjYGBgYYDi/wwM/0EYBtH5UC4coPMBZ1wn5Q=="));
}
