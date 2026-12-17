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
#include <brisk/core/Utilities.hpp>
#include <brisk/graphics/ImageFormats.hpp>
#define STBI_WRITE_NO_STDIO 1
#define STB_IMAGE_WRITE_STATIC 1
#define STB_IMAGE_WRITE_IMPLEMENTATION 1

#define STBI_NO_STDIO 1
#define STB_IMAGE_STATIC 1
#define STB_IMAGE_IMPLEMENTATION 1
#define STBI_NO_HDR 1

BRISK_GNU_ATTR_PRAGMA(GCC diagnostic push)
BRISK_GNU_ATTR_PRAGMA(GCC diagnostic ignored "-Wunused-function")
#include <stb_image.h>
#include <stb_image_write.h>
BRISK_GNU_ATTR_PRAGMA(GCC diagnostic pop)

#include <brisk/core/Stream.hpp>

namespace Brisk {

static void stbi_write(void* context, void* data, int size) {
    MemoryStream& result = *reinterpret_cast<MemoryStream*>(context);
    std::ignore          = result.write((const std::byte*)data, size);
}

expected<Bytes, ImageIoError> bmpEncode(Rc<Image> image) {
    if (image->pixelType() != PixelType::U8Gamma) {
        return unexpected(ImageIoError::InvalidFormat);
    }
    if (image->pixelFormat() == PixelFormat::Alpha)
        return unexpected(ImageIoError::InvalidFormat);
    auto r   = image->mapRead();
    int comp = pixelComponents(image->pixelFormat());
    PixelFormat canonical = componentsToFormat(comp);
    Bytes tmp;
    const void* pixels = r.data();
    if (image->pixelFormat() != canonical || r.byteStride() != r.width() * comp) {
        tmp.resize(r.memorySize());
        convertPixels(canonical, { reinterpret_cast<uint8_t*>(tmp.data()), r.width() * comp },
                      image->pixelFormat(), { reinterpret_cast<const uint8_t*>(r.data()), r.byteStride() },
                      image->size());
        pixels = tmp.data();
    }
    MemoryStream strm;
    int result = stbi_write_bmp_to_func(&stbi_write, &strm, image->width(), image->height(), comp, pixels);
    if (!result)
        return unexpected(ImageIoError::CodecError);
    return std::move(strm.data());
}

struct stbi_delete {
    void operator()(stbi_uc* ptr) {
        stbi_image_free(ptr);
    }
};

static expected<Rc<Image>, ImageIoError> stbiDecode(BytesView bytes, ImageFormat format,
                                                    bool premultiplyAlpha) {
    if (toPixelType(format) != PixelType::U8Gamma && toPixelType(format) != PixelType::Unknown) {
        return unexpected(ImageIoError::InvalidDestFormat);
    }
    PixelFormat pixelFormat = toPixelFormat(format);
    if (pixelFormat == PixelFormat::Alpha)
        return unexpected(ImageIoError::InvalidDestFormat);
    int width, height, comp;
    std::unique_ptr<stbi_uc, stbi_delete> mem(
        stbi_load_from_memory((const uint8_t*)bytes.data(), bytes.size(), &width, &height, &comp,
                              pixelFormat == PixelFormat::Unknown ? 0 : pixelComponents(pixelFormat)));
    if (!mem)
        return unexpected(ImageIoError::CodecError);

    // comp contains the original pixel format
    if (pixelFormat != PixelFormat::Unknown)
        comp = pixelComponents(pixelFormat);
    PixelFormat fmt = componentsToFormat(comp);
    if (fmt == PixelFormat::Unknown)
        return unexpected(ImageIoError::InvalidFormat);
    if (pixelFormat == PixelFormat::Unknown)
        pixelFormat = fmt;
    Rc<Image> image = rcnew Image(Size{ width, height }, imageFormat(PixelType::U8Gamma, pixelFormat));
    auto w          = image->mapWrite();
    convertPixels(pixelFormat, { reinterpret_cast<uint8_t*>(w.data()), w.byteStride() }, fmt,
                  { mem.get(), width * comp }, Size{ width, height });
    if (premultiplyAlpha)
        w.premultiplyAlpha();
    return image;
}

expected<Rc<Image>, ImageIoError> bmpDecode(BytesView bytes, ImageFormat format, bool premultiplyAlpha) {
    return stbiDecode(bytes, format, premultiplyAlpha);
}

} // namespace Brisk
