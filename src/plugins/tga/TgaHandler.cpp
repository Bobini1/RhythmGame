//
// Created by PC on 13/12/2025.
//

#include "TgaHandler.h"
#include <SDL2/SDL_image.h>
#include <QIODevice>
#include <algorithm>
#include <cstring>

bool
TgaHandler::canRead() const
{
    return canRead(device());
}

bool
TgaHandler::canRead(QIODevice* device)
{
    if (device == nullptr) {
        return false;
    }
    QByteArray header = device->peek(18);
    if (header.size() < 18) {
        return false;
    }

    const auto byteAt = [&header](int index) {
        return static_cast<unsigned char>(header[index]);
    };
    const auto littleEndian16 = [&byteAt](int index) {
        return static_cast<quint16>(byteAt(index) | (byteAt(index + 1) << 8));
    };

    const auto colorMapType = byteAt(1);
    if (colorMapType > 1) {
        return false;
    }

    const auto imageType = byteAt(2);
    if (imageType != 1 && imageType != 2 && imageType != 3 && imageType != 9 &&
        imageType != 10 && imageType != 11) {
        return false;
    }

    const auto width = littleEndian16(12);
    const auto height = littleEndian16(14);
    const auto bitsPerPixel = byteAt(16);
    return width > 0 && height > 0 &&
           (bitsPerPixel == 8 || bitsPerPixel == 15 || bitsPerPixel == 16 ||
            bitsPerPixel == 24 || bitsPerPixel == 32);
}

bool
TgaHandler::read(QImage* image)
{
    if ((image == nullptr) || (device() == nullptr)) {
        return false;
    }

    QByteArray data = device()->readAll();

    SDL_RWops* rw =
      SDL_RWFromConstMem(data.constData(), static_cast<int>(data.size()));
    if (rw == nullptr) {
        return false;
    }

    SDL_Surface* surface = IMG_LoadTGA_RW(rw);
    SDL_RWclose(rw);

    if (surface == nullptr) {
        return false;
    }

    QImage::Format format{};
    Uint32 sdlFormat{};
    if (surface->format->BitsPerPixel == 32) {
        format = QImage::Format_RGBA8888;
        sdlFormat = SDL_PIXELFORMAT_RGBA32;
    } else if (surface->format->BitsPerPixel == 24) {
        format = QImage::Format_RGB888;
        sdlFormat = SDL_PIXELFORMAT_RGB24;
    } else {
        SDL_FreeSurface(surface);
        return false;
    }

    SDL_Surface* converted = SDL_ConvertSurfaceFormat(surface, sdlFormat, 0);
    SDL_FreeSurface(surface);
    if (converted == nullptr) {
        return false;
    }

    QImage result(converted->w, converted->h, format);
    if (result.isNull()) {
        SDL_FreeSurface(converted);
        return false;
    }

    const auto* sourcePixels =
      static_cast<const unsigned char*>(converted->pixels);
    for (int y = 0; y < converted->h; ++y) {
        const auto bytesToCopy = static_cast<std::size_t>(std::min<qsizetype>(
          result.bytesPerLine(), static_cast<qsizetype>(converted->pitch)));
        std::memcpy(result.scanLine(y),
                    sourcePixels +
                      static_cast<std::ptrdiff_t>(y) * converted->pitch,
                    bytesToCopy);
    }

    SDL_FreeSurface(converted);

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
TgaHandler::option(const ImageOption option) const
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
TgaHandler::setOption(const ImageOption option, const QVariant& value)
{
    if (option == ClipRect) {
        clipRect = value.toRect();
    } else if (option == ScaledClipRect) {
        scaledClipRect = value.toRect();
    }
}

bool
TgaHandler::supportsOption(const ImageOption option) const
{
    return option == ClipRect || option == ScaledClipRect;
}
