/*
 * Brisk
 *
 * Cross-platform application framework
 * --------------------------------------------------------------
 *
 * Copyright (C) 2025 Brisk Developers
 *
 * This file is part of the Brisk library.
 *
 * Brisk is dual-licensed under the GNU General Public License, version 2 (GPL-2.0+),
 * and a commercial license. You may use, modify, and distribute this software under
 * the terms of the GPL-2.0+ license if you comply with its conditions.
 *
 * You should have received a copy of the GNU General Public License along with this program.
 * If not, see <http://www.gnu.org/licenses/>.
 *
 * If you do not wish to be bound by the GPL-2.0+ license, you must purchase a commercial
 * license. For commercial licensing options, please visit: https://brisklib.com
 */
#include <png.h>

#include <brisk/core/Utilities.hpp>
#include <brisk/graphics/ImageFormats.hpp>

namespace Brisk {

static PixelFormat fromPNGFormat(png_uint_32 fmt) {
    return staticMap(fmt,                                        //
                     PNG_FORMAT_RGB, PixelFormat::RGB,           //
                     PNG_FORMAT_RGBA, PixelFormat::RGBA,         //
                     PNG_FORMAT_ARGB, PixelFormat::ARGB,         //
                     PNG_FORMAT_BGR, PixelFormat::BGR,           //
                     PNG_FORMAT_BGRA, PixelFormat::BGRA,         //
                     PNG_FORMAT_ABGR, PixelFormat::ABGR,         //
                     PNG_FORMAT_GA, PixelFormat::GreyscaleAlpha, //
                     PNG_FORMAT_AG, PixelFormat::Unknown,        //
                     PixelFormat::Greyscale);
}

static png_uint_32 toPNGFormat(PixelFormat fmt) {
    return staticMap(fmt,                                        //
                     PixelFormat::RGB, PNG_FORMAT_RGB,           //
                     PixelFormat::RGBA, PNG_FORMAT_RGBA,         //
                     PixelFormat::ARGB, PNG_FORMAT_ARGB,         //
                     PixelFormat::BGR, PNG_FORMAT_BGR,           //
                     PixelFormat::BGRA, PNG_FORMAT_BGRA,         //
                     PixelFormat::ABGR, PNG_FORMAT_ABGR,         //
                     PixelFormat::GreyscaleAlpha, PNG_FORMAT_GA, //
                     PNG_FORMAT_GRAY);
}

expected<Bytes, ImageIoError> pngEncode(Rc<Image> image) {
    if (image->pixelType() != PixelType::U8Gamma || image->pixelFormat() == PixelFormat::Alpha) {
        return unexpected(ImageIoError::InvalidFormat);
    }
    // All png pixel formats are supported except PNG_FORMAT_AG
    png_image pngimage;
    memset(&pngimage, 0, sizeof(pngimage));
    pngimage.version = PNG_IMAGE_VERSION;
    pngimage.width   = image->width();
    pngimage.height  = image->height();
    pngimage.format  = toPNGFormat(image->pixelFormat());
    Bytes b(PNG_IMAGE_PNG_SIZE_MAX(pngimage), 0_b);
    png_alloc_size_t pngbytes = b.size();

    SCOPE_EXIT {
        png_image_free(&pngimage);
    };

    auto r = image->mapRead();
    if (png_image_write_to_memory(&pngimage, b.data(), &pngbytes, 0, r.data(), r.byteStride(), nullptr)) {
        b.resize(pngbytes);
        return b;
    } else {
        return unexpected(ImageIoError::CodecError);
    }
}

expected<Rc<Image>, ImageIoError> pngDecode(BytesView bytes, ImageFormat format, bool premultiplyAlpha) {
    if (toPixelType(format) != PixelType::U8Gamma && toPixelType(format) != PixelType::Unknown) {
        return unexpected(ImageIoError::InvalidDestFormat);
    }
    PixelFormat pixelFormat = toPixelFormat(format);
    png_image pngimage;
    memset(&pngimage, 0, sizeof(pngimage));
    pngimage.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&pngimage, bytes.data(), bytes.size())) {
        return unexpected(ImageIoError::CodecError);
    }
    SCOPE_EXIT {
        png_image_free(&pngimage);
    };
    if (pixelFormat == PixelFormat::Alpha)
        return unexpected(ImageIoError::InvalidDestFormat);
    if (pixelFormat == PixelFormat::Unknown) {
        pngimage.format &= ~(PNG_FORMAT_FLAG_COLORMAP | PNG_FORMAT_FLAG_LINEAR);
        pixelFormat = fromPNGFormat(pngimage.format);
        if (pixelFormat == PixelFormat::Unknown)
            return unexpected(ImageIoError::InvalidFormat);
    } else {
        pngimage.format = toPNGFormat(pixelFormat);
    }
    Rc<Image> image =
        rcnew Image(Size(pngimage.width, pngimage.height), imageFormat(PixelType::U8Gamma, pixelFormat));
    auto w = image->mapWrite();
    if (!png_image_finish_read(&pngimage, nullptr, w.data(), w.byteStride(), nullptr)) {
        return unexpected(ImageIoError::CodecError);
    }
    if (premultiplyAlpha)
        w.premultiplyAlpha();
    return image;
}

} // namespace Brisk
