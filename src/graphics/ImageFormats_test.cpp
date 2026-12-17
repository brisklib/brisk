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
#include <brisk/graphics/ImageFormats.hpp>

#include "Catch2Utils.hpp"
#include "VisualTests.hpp"

namespace Brisk {

static void testImageCodec(std::string sample, Rc<Image> reference, ImageCodec codec, std::string ext) {
    INFO("sample=" << sample);
    INFO("codec=" << fmt::to_string(codec));
    INFO("format=" << fmt::to_string(reference->format()));

    fs::path fileName = fs::path(PROJECT_SOURCE_DIR) / "src" / "testdata" / (sample + "." + ext);
    auto bytes        = readBytes(fileName);
    REQUIRE(!!bytes);

    auto img = imageDecode(codec, *bytes, reference->format());
    REQUIRE(img.has_value());

    CHECK(imagePSNR(*img, reference) > 40);

    auto bytes2 = imageEncode(codec, reference, 99, ColorSubsampling::S444);
    REQUIRE(bytes2.has_value());

    auto img2   = imageDecode(codec, *bytes2, reference->format());
    REQUIRE(img2.has_value());
    CHECK(imagePSNR(*img2, reference) > 40);
}

template <PixelFormat Format>
static void testImageSample(std::string sample, Size size) {
    auto raw = readBytes(fs::path(PROJECT_SOURCE_DIR) / "src" / "testdata" / (sample + ".raw"));
    REQUIRE(!!raw);
    Image reference(raw->data(), size, size.width * pixelComponents(Format),
                    imageFormat(PixelType::U8Gamma, Format));

    // SECTION("bmp") {
    //     testImageCodec(sample, reference, ImageCodec::BMP, "bmp");
    // }
    SECTION("png") {
        testImageCodec(sample, notManaged(&reference), ImageCodec::PNG, "png");
    }
    if constexpr (Format != PixelFormat::RGBA) {
        SECTION("jpg") {
            testImageCodec(sample, notManaged(&reference), ImageCodec::JPEG, "jpg");
        }
    }
}

TEST_CASE("ImageFormats(RGB)") {
    testImageSample<PixelFormat::RGB>("16616460-rgb", { 320, 213 });
}

TEST_CASE("ImageFormats(RGBA)") {
    testImageSample<PixelFormat::RGBA>("16616460-rgba", { 320, 213 });
}

TEST_CASE("ImageFormats(Greyscale)") {
    testImageSample<PixelFormat::Greyscale>("16616460-mono", { 320, 213 });
}
TEST_CASE("BMP encoding handles packed and padded RGB rows") {
    std::array<std::byte, 12> packed{ std::byte{ 10 }, std::byte{ 20 }, std::byte{ 30 },
                                            std::byte{ 40 }, std::byte{ 50 }, std::byte{ 60 },
                                            std::byte{ 70 }, std::byte{ 80 }, std::byte{ 90 },
                                            std::byte{ 100 }, std::byte{ 110 }, std::byte{ 120 } };
    std::array<std::byte, 16> rows{};
    std::copy_n(packed.begin(), 6, rows.begin());
    std::copy_n(packed.begin() + 6, 6, rows.begin() + 8);
    auto packedImage = rcnew Image(packed.data(), Size{ 2, 2 }, 6, ImageFormat::RGB_U8Gamma);
    auto paddedImage = rcnew Image(rows.data(), Size{ 2, 2 }, 8, ImageFormat::RGB_U8Gamma);
    auto packedBmp = bmpEncode(packedImage);
    auto paddedBmp = bmpEncode(paddedImage);
    REQUIRE(packedBmp.has_value());
    REQUIRE(paddedBmp.has_value());
    CHECK(*packedBmp == *paddedBmp);
}

TEST_CASE("Image codec format handling") {
    auto image = rcnew Image(Size{ 1, 1 }, ImageFormat::BGRA_U8Gamma);
    {
        auto w = image->mapWrite();
        w.line(0)[0] = std::byte{ 30 };
        w.line(0)[1] = std::byte{ 20 };
        w.line(0)[2] = std::byte{ 10 };
        w.line(0)[3] = std::byte{ 255 };
    }
    auto bmp = bmpEncode(image);
    REQUIRE(bmp.has_value());
    auto decoded = bmpDecode(*bmp, ImageFormat::ARGB_U8Gamma, false);
    REQUIRE(decoded.has_value());
    CHECK((*decoded)->format() == ImageFormat::ARGB_U8Gamma);
    auto r = (*decoded)->mapRead();
    CHECK(r.line(0)[0] == std::byte{ 255 });
    CHECK(r.line(0)[1] == std::byte{ 10 });
    CHECK(r.line(0)[2] == std::byte{ 20 });
    CHECK(r.line(0)[3] == std::byte{ 30 });

    auto alpha = rcnew Image(Size{ 1, 1 }, ImageFormat::Alpha_U8Gamma);
    CHECK_FALSE(bmpEncode(alpha).has_value());
    CHECK_FALSE(pngEncode(alpha).has_value());
    CHECK_FALSE(jpegEncode(alpha, {}, {}).has_value());
    CHECK_FALSE(pngDecode(*bmp, ImageFormat::Alpha_U8Gamma, false).has_value());
    CHECK_FALSE(imageDecode(static_cast<ImageCodec>(-1), *bmp, ImageFormat::Unknown, false).has_value());
    const std::array<std::byte, 4> signature{ std::byte{ 0x89 }, std::byte{ 0x50 },
                                             std::byte{ 0x4e }, std::byte{ 0x47 } };
    CHECK(guessImageCodec(signature) == ImageCodec::PNG);
}
} // namespace Brisk
