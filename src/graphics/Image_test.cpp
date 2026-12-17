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
#include <limits>

#include <catch2/catch_all.hpp>

#include <brisk/core/Io.hpp>
#include <brisk/graphics/Image.hpp>
#include <brisk/graphics/ImageTransform.hpp>

#include "Catch2Utils.hpp"

namespace Brisk {
TEST_CASE("Image") {
    Image image(Size{ 16, 9 }, ImageFormat::Greyscale_U8Gamma);

    REQUIRE(image.size() == Size{ 16, 9 });

    {
        auto w   = image.mapWrite<ImageFormat::Unknown_U8Gamma>();
        w(0, 0)  = 255;
        w(15, 8) = 1;
    }
    {
        auto r = image.mapRead<ImageFormat::Greyscale_U8Gamma>();
        CHECK(r(0, 0) == PixelGreyscale8{ 255 });
        CHECK(r(15, 8) == PixelGreyscale8{ 1 });
    }

    Image image2(Size{ 16, 9 }, ImageFormat::Greyscale_U8Gamma);
    image2.clear(Color(100));
    {
        auto r = image2.mapRead<ImageFormat::Greyscale_U8Gamma>();
        CHECK(r(0, 0) == PixelGreyscale8{ 100 });
        CHECK(r(15, 8) == PixelGreyscale8{ 100 });
    }

    image2.copyFrom(notManaged(&image));
    {
        auto r = image2.mapRead<ImageFormat::Greyscale_U8Gamma>();
        CHECK(r(0, 0) == PixelGreyscale8{ 255 });
        CHECK(r(15, 8) == PixelGreyscale8{ 1 });
    }
    {
        auto w = image2.mapWrite<ImageFormat::Greyscale_U8Gamma>();
        for (int y = 0; y < w.height(); ++y) {
            for (int x = 0; x < w.width(); ++x) {
                w(x, y) = static_cast<uint8_t>(255.f * x * y / (w.width() - 1) / (w.height() - 1));
            }
        }
    }

    CHECK(Image::create(Size{ std::numeric_limits<int32_t>::max(), std::numeric_limits<int32_t>::max() }) ==
          nullptr);
}
TEST_CASE("Image pixel conversion ARGB") {
    const uint8_t src[] = { 10, 20, 30, 40, 11, 21, 31, 41, 12, 22, 32, 42,
                            13, 23, 33, 43, 14, 24, 34, 44 };
    uint8_t argb[20]{};
    uint8_t roundtrip[20]{};
    convertPixels(PixelFormat::ARGB, { argb, 20 }, PixelFormat::RGBA, { src, 20 }, { 5, 1 });
    for (int i = 0; i < 5; ++i) {
        CHECK(argb[4 * i] == src[4 * i + 3]);
        CHECK(argb[4 * i + 1] == src[4 * i]);
        CHECK(argb[4 * i + 2] == src[4 * i + 1]);
        CHECK(argb[4 * i + 3] == src[4 * i + 2]);
    }
    convertPixels(PixelFormat::RGBA, { roundtrip, 20 }, PixelFormat::ARGB, { argb, 20 }, { 5, 1 });
    CHECK(std::equal(std::begin(src), std::end(src), std::begin(roundtrip)));
}

TEST_CASE("Image resize straight alpha") {
    auto src = rcnew Image(Size{ 2, 1 }, ImageFormat::RGBA_U8);
    {
        auto w = src->mapWrite();
        const uint8_t values[] = { 255, 0, 0, 255, 0, 0, 255, 0 };
        std::memcpy(w.data(), values, sizeof(values));
    }
    auto dst = imageResize(src, { 1, 1 }, ResizingFilter::Box, AlphaMode::Straight);
    auto r = dst->mapRead();
    const auto* p = reinterpret_cast<const uint8_t*>(r.data());
    CHECK(p[0] >= 250);
    CHECK(p[2] <= 5);
    CHECK(p[3] >= 126);
    CHECK(p[3] <= 129);
}
TEST_CASE("Image resize defaults to premultiplied alpha") {
    auto src = rcnew Image(Size{ 2, 1 }, ImageFormat::RGBA_U8);
    {
        auto w = src->mapWrite();
        const uint8_t values[] = { 255, 0, 0, 255, 0, 0, 0, 0 };
        std::memcpy(w.data(), values, sizeof(values));
    }
    auto dst = imageResize(src, { 1, 1 }, ResizingFilter::Box);
    auto r = dst->mapRead();
    const auto* p = reinterpret_cast<const uint8_t*>(r.data());
    CHECK(p[0] >= 126);
    CHECK(p[0] <= 129);
    CHECK(p[3] >= 126);
    CHECK(p[3] <= 129);
}
} // namespace Brisk
