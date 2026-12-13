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
#include <catch2/catch_all.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

#include <brisk/core/Reflection.hpp>
#include <brisk/graphics/ColorSpace.hpp>

#include "Catch2Utils.hpp"
#include "VisualTests.hpp"

namespace Brisk {

constexpr Range<Simd<double, 3>, true> colorRange(ColorSpace Space) {
    if (Space == ColorSpace::CIEXYZ)
        return {
            Simd<double, 3>{ (0), (0), (0) },
            Simd<double, 3>{ (100), (100), (100) },
        };
    else if (Space == ColorSpace::CIELAB || Space == ColorSpace::OKLAB)
        return {
            Simd<double, 3>{ (0), (-200), (-200) },
            Simd<double, 3>{ (100), (200), (200) },
        };
    else if (Space == ColorSpace::CIELCH || Space == ColorSpace::OKLCH)
        return {
            Simd<double, 3>{ (0), (0), (0) },
            Simd<double, 3>{ (100), (100), (360) },
        };
    else // sRGB, DisplayP3, LMS
        return {
            Simd<double, 3>{ (0), (0), (0) }, //
            Simd<double, 3>{ (1), (1), (1) },
        };
}
} // namespace Brisk

namespace Catch {
namespace Matchers {

class ColorWithinMatcher final : public MatcherBase<Brisk::Trichromatic> {
public:
    ColorWithinMatcher(const Brisk::Trichromatic& target) : m_target(target) {}

    bool match(const Brisk::Trichromatic& matchee) const override {
        BRISK_ASSERT(matchee.colorSpace == m_target.colorSpace);
        auto range                     = Brisk::colorRange(matchee.colorSpace);
        Brisk::Simd<double, 3> target  = m_target.value;
        Brisk::Simd<double, 3> absdiff = Brisk::abs(matchee.value - target);
        return Brisk::horizontalAll(Brisk::lt(absdiff, range.max * 0.002));
    }

    std::string describe() const override {
        return "is approx. equal to " + ::Catch::Detail::stringify(m_target);
    }

private:
    Brisk::Trichromatic m_target;
    double m_margin;
};

} // namespace Matchers
} // namespace Catch

namespace Brisk {

static void checkColor(Trichromatic color1, Trichromatic color2) {
    {
        INFO("From " << fmt::to_string(color1.colorSpace));
        INFO("To " << fmt::to_string(color2.colorSpace));
        CHECK_THAT((color1.convert(color2.colorSpace)), Catch::Matchers::ColorWithinMatcher(color2));
    }
    {
        INFO("From " << fmt::to_string(color2.colorSpace));
        INFO("To " << fmt::to_string(color1.colorSpace));
        CHECK_THAT((color2.convert(color1.colorSpace)), Catch::Matchers::ColorWithinMatcher(color1));
    }
}

TEST_CASE("ColorSpaces") {
    checkColor(Trichromatic{ 100., 100., 100., ColorSpace::CIEXYZ },
               Trichromatic{ 1.0851, 0.9769, 0.9587, ColorSpace::sRGBGamma });
    checkColor(Trichromatic{ 100., 100., 100., ColorSpace::CIEXYZ },
               Trichromatic{ 1.2048, 0.9484, 0.9087, ColorSpace::sRGBLinear });
    checkColor(illuminant(Illuminant::D65), Trichromatic{ 1.0, 1.0, 1.0, ColorSpace::sRGBGamma });
    checkColor(illuminant(Illuminant::D65), Trichromatic{ 1.0, 1.0, 1.0, ColorSpace::sRGBLinear });

    checkColor(Trichromatic{ 100., 100., 100., ColorSpace::CIEXYZ },
               Trichromatic{ 100.000, 8.539, 5.594, ColorSpace::CIELAB });
    checkColor(Trichromatic{ 100., 100., 100., ColorSpace::CIEXYZ },
               Trichromatic{ 100.000, 10.208, 33.230, ColorSpace::CIELCH });
    checkColor(illuminant(Illuminant::D65), Trichromatic{ 100.000, 0.0, 0.0, ColorSpace::CIELAB });
    checkColor(illuminant(Illuminant::D65), Trichromatic{ 100.000, 0.0, 0.0, ColorSpace::CIELCH });

    checkColor(Trichromatic{ 100.000, 8.539, 5.594, ColorSpace::CIELAB },
               Trichromatic{ 100.000, 10.208, 33.230, ColorSpace::CIELCH });

    checkColor(Trichromatic{ 100., 100., 100., ColorSpace::CIEXYZ },
               Trichromatic{ 1.0519, 0.9984, 0.9464, ColorSpace::LMS });
    checkColor(illuminant(Illuminant::D65), Trichromatic{ 1.0, 1.0, 1.0, ColorSpace::LMS });

    checkColor(Trichromatic{ 100., 100., 100., ColorSpace::CIEXYZ },
               Trichromatic{ 100.32, 2.67, 1.47, ColorSpace::OKLAB });
    checkColor(illuminant(Illuminant::D65), Trichromatic{ 100.0, 0.0, 0.0, ColorSpace::OKLAB });
    checkColor(Trichromatic{ 100., 0., 0., ColorSpace::CIEXYZ },
               Trichromatic{ 45.0, 123.6, -1.902, ColorSpace::OKLAB });
    checkColor(Trichromatic{ 0.000, 100.000, 0.000, ColorSpace::CIEXYZ },
               Trichromatic{ 92.18, -67.11, 26.33, ColorSpace::OKLAB });
    checkColor(Trichromatic{ 0.000, 0.000, 100.000, ColorSpace::CIEXYZ },
               Trichromatic{ 15.26, -141.5, -44.89, ColorSpace::OKLAB });

    checkColor(illuminant(Illuminant::D65), Trichromatic{ 100., 0., 263.368, ColorSpace::OKLCH });

    checkColor(illuminant(Illuminant::D65), Trichromatic{ 1., 1., 1., ColorSpace::DisplayP3Linear });

    checkColor(Trichromatic{ 1., 0., 0., ColorSpace::DisplayP3Linear },
               Trichromatic{ 48.657, 22.897, 0., ColorSpace::CIEXYZ });
    checkColor(Trichromatic{ 0., 1., 0., ColorSpace::DisplayP3Linear },
               Trichromatic{ 26.567, 69.174, 4.511, ColorSpace::CIEXYZ });
    checkColor(Trichromatic{ 0., 0., 1., ColorSpace::DisplayP3Linear },
               Trichromatic{ 19.822, 7.929, 104.394, ColorSpace::CIEXYZ });

    checkColor(Trichromatic{ 1., 0., 0., ColorSpace::sRGBLinear },
               Trichromatic{ 53.23324, 104.57511, 40.000282, ColorSpace::CIELCH });
    checkColor(Trichromatic{ 0., 1., 0., ColorSpace::sRGBLinear },
               Trichromatic{ 87.73715, 119.7777, 136.01593, ColorSpace::CIELCH });
    checkColor(Trichromatic{ 0., 0., 1., ColorSpace::sRGBLinear },
               Trichromatic{ 32.30301, 133.8152, 306.2873, ColorSpace::CIELCH });

    checkColor(Trichromatic{ 1., 0., 0., ColorSpace::sRGBLinear },
               Trichromatic{ 62.79259, 25.768465, 29.223183, ColorSpace::OKLCH });
    checkColor(Trichromatic{ 0., 1., 0., ColorSpace::sRGBLinear },
               Trichromatic{ 86.64519, 29.48074, 142.51117, ColorSpace::OKLCH });
    checkColor(Trichromatic{ 0., 0., 1., ColorSpace::sRGBLinear },
               Trichromatic{ 45.203295, 31.32954, 264.07294, ColorSpace::OKLCH });

    CHECK_THAT((Trichromatic{ 38.49, 26.4, 270., ColorSpace::OKLCH }.convert(ColorSpace::sRGBGamma,
                                                                             ColorConversionMode::None)),
               Catch::Matchers::ColorWithinMatcher(
                   Trichromatic{ 0.14073244, -0.06990181, 0.8018577, ColorSpace::sRGBGamma }));
    CHECK_THAT((Trichromatic{ 38.49, 26.4, 270., ColorSpace::OKLCH }.convert(ColorSpace::sRGBGamma,
                                                                             ColorConversionMode::Clamp)),
               Catch::Matchers::ColorWithinMatcher(
                   Trichromatic{ 0.14073244, 0., 0.8018577, ColorSpace::sRGBGamma }));
    CHECK_THAT((Trichromatic{ 38.49, 26.4, 270., ColorSpace::OKLCH }.convert(ColorSpace::sRGBGamma,
                                                                             ColorConversionMode::Nearest)),
               Catch::Matchers::ColorWithinMatcher(
                   Trichromatic{ 0.13672051, 0., 0.7782618, ColorSpace::sRGBGamma }));

    CHECK_THAT((Trichromatic{ 67.42, 39.1, 73.97, ColorSpace::OKLCH }.convert(ColorSpace::sRGBGamma,
                                                                              ColorConversionMode::Nearest)),
               Catch::Matchers::ColorWithinMatcher(
                   Trichromatic{ 0.79200876, 0.52818274, 0., ColorSpace::sRGBGamma }));
}

static void debugPrint(const char* label, const Trichromatic& c) {
    std::fprintf(stderr, "[color-debug] %-28s space=%s v=(%.17g, %.17g, %.17g) inGamut=%d nan=%d\n", label,
                 fmt::to_string(c.colorSpace).c_str(), c[0], c[1], c[2], int(c.inGamut()),
                 int(std::isnan(c[0]) || std::isnan(c[1]) || std::isnan(c[2])));
    std::fflush(stderr);
}

TEST_CASE("ColorConversionClampKeepsSignedAndCircularComponents") {
    // Signed Lab-like axes must not be clamped to zero.
    CHECK_THAT((Trichromatic{ 50., -20., 30., ColorSpace::OKLAB }.convert(ColorSpace::OKLAB,
                                                                          ColorConversionMode::Clamp)),
               Catch::Matchers::ColorWithinMatcher(Trichromatic{ 50., -20., 30., ColorSpace::OKLAB }));
    CHECK_THAT((Trichromatic{ 50., -20., -30., ColorSpace::CIELAB }.convert(ColorSpace::CIELAB,
                                                                            ColorConversionMode::Clamp)),
               Catch::Matchers::ColorWithinMatcher(Trichromatic{ 50., -20., -30., ColorSpace::CIELAB }));
    // Chroma cannot be negative; hue wraps into [0, 360).
    CHECK_THAT((Trichromatic{ 50., -5., 30., ColorSpace::OKLCH }.convert(ColorSpace::OKLCH,
                                                                         ColorConversionMode::Clamp)),
               Catch::Matchers::ColorWithinMatcher(Trichromatic{ 50., 0., 30., ColorSpace::OKLCH }));
    CHECK_THAT((Trichromatic{ 50., 20., -30., ColorSpace::OKLCH }.convert(ColorSpace::OKLCH,
                                                                          ColorConversionMode::Clamp)),
               Catch::Matchers::ColorWithinMatcher(Trichromatic{ 50., 20., 330., ColorSpace::OKLCH }));
}

TEST_CASE("ColorConversionDebug") {
    const Trichromatic input{ 38.49, 26.4, 270., ColorSpace::OKLCH };

    debugPrint("input (OKLCH)", input);
    Trichromatic raw = input.convert(ColorSpace::sRGBGamma);
    debugPrint("convert sRGBGamma (raw)", raw);
    debugPrint("convert None mode", input.convert(ColorSpace::sRGBGamma, ColorConversionMode::None));
    debugPrint("convert Clamp mode", input.convert(ColorSpace::sRGBGamma, ColorConversionMode::Clamp));
    debugPrint("convert Nearest mode", input.convert(ColorSpace::sRGBGamma, ColorConversionMode::Nearest));
    debugPrint("raw.clamped()", raw.clamped());
    debugPrint("raw.nearestValid()", raw.nearestValid());

    // Scalar reference for clamping the raw components, to compare with the Simd<double,3> path.
    std::array<double, 3> scalarClamped{ std::clamp(raw[0], 0.0, 1.0), std::clamp(raw[1], 0.0, 1.0),
                                         std::clamp(raw[2], 0.0, 1.0) };
    std::fprintf(stderr, "[color-debug] scalar clamp ref        v=(%.17g, %.17g, %.17g)\n", scalarClamped[0],
                 scalarClamped[1], scalarClamped[2]);
    CHECK(raw.clamped()[0] == scalarClamped[0]);
    CHECK(raw.clamped()[1] == scalarClamped[1]);
    CHECK(raw.clamped()[2] == scalarClamped[2]);

    // Trace the bisection performed by nearestValid().
    Trichromatic lch = raw.convert(ColorSpace::OKLCH);
    debugPrint("raw -> OKLCH", lch);
    double lowest = 0, highest = lch[1];
    for (int i = 0; i < 12; ++i) {
        double middle = (lowest + highest) * 0.5;
        Trichromatic candidate{ lch[0], middle, lch[2], ColorSpace::OKLCH };
        Trichromatic result = candidate.convert(ColorSpace::sRGBGamma);
        bool inGamut        = result.inGamut();
        std::fprintf(stderr, "[color-debug] bisect #%02d chroma=%.17g inGamut=%d v=(%.17g, %.17g, %.17g)\n", i,
                     middle, int(inGamut), result[0], result[1], result[2]);
        if (inGamut)
            lowest = middle;
        else
            highest = middle;
    }

    // Clamp and nearest results must stay in range and must not collapse to black when the input is
    // not black.
    for (ColorConversionMode mode : { ColorConversionMode::Clamp, ColorConversionMode::Nearest }) {
        Trichromatic out = input.convert(ColorSpace::sRGBGamma, mode);
        CHECK(out.inGamut());
        CHECK(!(out[0] == 0. && out[1] == 0. && out[2] == 0.));
    }
}

TEST_CASE("ColorConversionClampMatchesScalar") {
    // Compare Simd<double,3> clamping against a scalar reference over a grid of OKLCH colors.
    int mismatches = 0;
    int nonBlack   = 0;
    int total      = 0;
    for (double L = 0; L <= 100; L += 12.5) {
        for (double C = 0; C <= 60; C += 6) {
            for (double H = 0; H < 360; H += 30) {
                Trichromatic src{ L, C, H, ColorSpace::OKLCH };
                Trichromatic raw = src.convert(ColorSpace::sRGBGamma);
                Trichromatic clamped = raw.clamped();
                std::array<double, 3> ref{ std::clamp(raw[0], 0.0, 1.0), std::clamp(raw[1], 0.0, 1.0),
                                           std::clamp(raw[2], 0.0, 1.0) };
                ++total;
                if (ref[0] != 0. || ref[1] != 0. || ref[2] != 0.)
                    ++nonBlack;
                if (clamped[0] != ref[0] || clamped[1] != ref[1] || clamped[2] != ref[2]) {
                    ++mismatches;
                    std::fprintf(stderr,
                                 "[color-debug] MISMATCH OKLCH(L=%g C=%g H=%g) raw=(%.17g, %.17g, %.17g) "
                                 "simd=(%.17g, %.17g, %.17g) scalar=(%.17g, %.17g, %.17g)\n",
                                 L, C, H, raw[0], raw[1], raw[2], clamped[0], clamped[1], clamped[2], ref[0],
                                 ref[1], ref[2]);
                }
            }
        }
    }
    std::fprintf(stderr, "[color-debug] clamp grid: total=%d nonBlack=%d mismatches=%d\n", total, nonBlack,
                 mismatches);
    CHECK(mismatches == 0);
}

TEST_CASE("Colorspace Gradients") {

    visualTest("oklch-gradient-nearest", { 512, 512 }, [&](Rc<Image> image) {
        auto wr = image->mapWrite<ImageFormat::RGBA_U8Gamma>();
        for (size_t y = 0; y < wr.height(); ++y) {
            auto line = wr.line(y);
            for (size_t x = 0; x < wr.width(); ++x) {
                ColorF color(Trichromatic{ 100. * (1. - double(y) / (wr.height() - 1)), 10.,
                                           360. * (double(x) / (wr.width() - 1) - 0.5), ColorSpace::OKLCH },
                             1.0, ColorConversionMode::Nearest);
                colorToPixel(line[x], color);
            }
        }
    });
    visualTest("cielab-gradient-nearest", { 512, 512 }, [&](Rc<Image> image) {
        auto wr = image->mapWrite<ImageFormat::RGBA_U8Gamma>();
        for (size_t y = 0; y < wr.height(); ++y) {
            auto line = wr.line(y);
            for (size_t x = 0; x < wr.width(); ++x) {
                ColorF color(Trichromatic{ 50., 200. * (double(x) / (wr.width() - 1) - 0.5),
                                           200. * (double(y) / (wr.height() - 1) - 0.5), ColorSpace::CIELAB },
                             1.0, ColorConversionMode::Nearest);
                colorToPixel(line[x], color);
            }
        }
    });
    visualTest("cielab-gradient-clamp", { 512, 512 }, [&](Rc<Image> image) {
        auto wr = image->mapWrite<ImageFormat::RGBA_U8Gamma>();
        for (size_t y = 0; y < wr.height(); ++y) {
            auto line = wr.line(y);
            for (size_t x = 0; x < wr.width(); ++x) {
                ColorF color(Trichromatic{ 50., 200. * (double(x) / (wr.width() - 1) - 0.5),
                                           200. * (double(y) / (wr.height() - 1) - 0.5), ColorSpace::CIELAB },
                             1.0, ColorConversionMode::Clamp);
                colorToPixel(line[x], color);
            }
        }
    });
    visualTest("lms-radient0", { 512, 512 }, [&](Rc<Image> image) {
        auto wr = image->mapWrite<ImageFormat::RGBA_U8Gamma>();
        for (size_t y = 0; y < wr.height(); ++y) {
            auto line = wr.line(y);
            for (size_t x = 0; x < wr.width(); ++x) {
                ColorF color = Trichromatic{ 0., double(x) / (wr.width() - 1), double(y) / (wr.height() - 1),
                                             ColorSpace::LMS }
                                   .convert(ColorSpace::sRGBLinear, ColorConversionMode::Nearest);
                colorToPixel(line[x], color);
            }
        }
    });
    visualTest("lms-radient1", { 512, 512 }, [&](Rc<Image> image) {
        auto wr = image->mapWrite<ImageFormat::RGBA_U8Gamma>();
        for (size_t y = 0; y < wr.height(); ++y) {
            auto line = wr.line(y);
            for (size_t x = 0; x < wr.width(); ++x) {
                ColorF color = Trichromatic{ 1., double(x) / (wr.width() - 1), double(y) / (wr.height() - 1),
                                             ColorSpace::LMS }
                                   .convert(ColorSpace::sRGBLinear, ColorConversionMode::Nearest);
                colorToPixel(line[x], color);
            }
        }
    });
}

} // namespace Brisk
