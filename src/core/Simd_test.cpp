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

#include <array>
#include <cmath>

#include <brisk/core/Simd.hpp>

#include "Catch2Utils.hpp"

namespace Brisk {

namespace {

template <typename T, size_t N>
void checkLanes(const Simd<T, N>& value, const std::array<T, N>& expected) {
    for (size_t i = 0; i < N; ++i) {
        INFO("lane " << i);
        CHECK(value[i] == expected[i]);
    }
}

// Scalar reference for element-wise clamp, min and max.
template <typename T, size_t N>
std::array<T, N> scalarClamp(std::array<T, N> x, std::array<T, N> lo, std::array<T, N> hi) {
    std::array<T, N> result{};
    for (size_t i = 0; i < N; ++i)
        result[i] = std::clamp(x[i], lo[i], hi[i]);
    return result;
}

BRISK_NOINLINE Simd<float, 4> convertCorners(Simd<int, 4> corners) {
    return rescale<float, 1, 1>(corners);
}

BRISK_NOINLINE Simd<float, 2> subtractPairs(Simd<float, 2> high, Simd<float, 2> low) {
    return high - low;
}

BRISK_NOINLINE float readPairLane(const Simd<float, 2>& value, size_t lane) {
    return value[lane];
}

BRISK_NOINLINE Simd<float, 2> subtractExtracted(const std::array<float, 4>& values) {
    const Simd<float, 4> corners = Simd<float, 4>::read(values.data());
    return corners.high() - corners.low();
}

BRISK_NOINLINE Simd<float, 2> subtractCompound(const std::array<float, 4>& values) {
    const Simd<float, 4> corners = Simd<float, 4>::read(values.data());
    Simd<float, 2> result = corners.high();
    result -= corners.low();
    return result;
}

BRISK_NOINLINE Simd<float, 2> subtractScalarLanes(const std::array<float, 4>& values) {
    return Simd<float, 2>{ values[2] - values[0], values[3] - values[1] };
}

BRISK_NOINLINE Simd<float, 2> addExtracted(const std::array<float, 4>& values) {
    const Simd<float, 4> corners = Simd<float, 4>::read(values.data());
    return corners.high() + corners.low();
}

template <typename T, size_t N>
BRISK_NOINLINE std::array<T, N> roundArray(const std::array<T, N>& input) {
    std::array<T, N> output{};
    for (size_t i = 0; i < N; ++i)
        output[i] = std::round(input[i]);
    return output;
}

BRISK_NOINLINE Simd<float, 2> roundPair(Simd<float, 2> input) {
    return round(input);
}

BRISK_NOINLINE std::array<float, 2> roundPairWithoutVectorization(const std::array<float, 2>& input) {
    std::array<float, 2> output{};
#if defined(_MSC_VER) && !defined(__clang__)
#pragma loop(no_vector)
#endif
    for (size_t i = 0; i < input.size(); ++i)
        output[i] = std::round(input[i]);
    return output;
}

BRISK_NOINLINE float roundScalar(float value) {
    return std::round(value);
}

BRISK_NOINLINE std::array<float, 2> roundPairWithScalarCalls(const std::array<float, 2>& input) {
    std::array<float, 2> output{};
    for (size_t i = 0; i < input.size(); ++i)
        output[i] = roundScalar(input[i]);
    return output;
}

BRISK_NOINLINE std::array<float, 2> roundPairWithoutLoop(const std::array<float, 2>& input) {
    return { std::round(input[0]), std::round(input[1]) };
}

} // namespace

TEST_CASE("Simd construction and element access") {
    Simd<double, 3> broadcast(2.5);
    checkLanes(broadcast, std::array<double, 3>{ 2.5, 2.5, 2.5 });

    Simd<double, 3> zero;
    checkLanes(zero, std::array<double, 3>{ 0., 0., 0. });

    Simd<double, 3> v{ 1., 2., 3. };
    CHECK(v.front() == 1.);
    CHECK(v.back() == 3.);
    v[1] = 5.;
    checkLanes(v, std::array<double, 3>{ 1., 5., 3. });

    Simd<double, 3> converted(Simd<float, 3>{ 1.f, 2.f, 3.f });
    checkLanes(converted, std::array<double, 3>{ 1., 2., 3. });
}

TEST_CASE("Simd read and write round trip") {
    const std::array<double, 4> source{ -1., 0.5, 2., 8. };
    Simd<double, 4> v = Simd<double, 4>::read(source.data());
    checkLanes(v, source);

    std::array<double, 4> out{};
    v.write(out.data());
    CHECK(out == source);
}

TEST_CASE("Simd firstn, lastn and concat") {
    Simd<double, 4> v{ 1., 2., 3., 4. };
    checkLanes(v.firstn<2>(), std::array<double, 2>{ 1., 2. });
    checkLanes(v.lastn<2>(), std::array<double, 2>{ 3., 4. });

    Simd<double, 3> a{ 1., 2., 3. };
    Simd<double, 2> b{ 4., 5. };
    checkLanes(concat(a, b), std::array<double, 5>{ 1., 2., 3., 4., 5. });

    constexpr auto oneOne = concat(Simd<int, 1>{ 1 }, Simd<int, 1>{ 2 });
    constexpr auto twoTwo = concat(Simd<int, 2>{ 1, 2 }, Simd<int, 2>{ 3, 4 });
    constexpr auto threeOne = concat(Simd<int, 3>{ 1, 2, 3 }, Simd<int, 1>{ 4 });
    static_assert(oneOne[0] == 1 && oneOne[1] == 2);
    static_assert(twoTwo[0] == 1 && twoTwo[1] == 2 && twoTwo[2] == 3 && twoTwo[3] == 4);
    static_assert(threeOne[0] == 1 && threeOne[1] == 2 && threeOne[2] == 3 && threeOne[3] == 4);

    checkLanes(concat(Simd<int, 1>{ 1 }, Simd<int, 3>{ 2, 3, 4 }), std::array<int, 4>{ 1, 2, 3, 4 });
    checkLanes(concat(Simd<int, 1>{ 1 }, Simd<int, 1>{ 2 }, Simd<int, 1>{ 3 }),
               std::array<int, 3>{ 1, 2, 3 });
}

TEST_CASE("Simd clamp for Simd<double, 3>") {
    Simd<double, 3> x{ -1., 0.5, 2. };
    Simd<double, 3> lo{ 0., 0., 0. };
    Simd<double, 3> hi{ 1., 1., 1. };
    checkLanes(clamp(x, lo, hi), std::array<double, 3>{ 0., 0.5, 1. });

    // Values already inside the range stay unchanged.
    Simd<double, 3> inside{ 0.1, 0.2, 0.3 };
    checkLanes(clamp(inside, lo, hi), std::array<double, 3>{ 0.1, 0.2, 0.3 });
}

TEST_CASE("Simd clamp for Simd<double, 4>") {
    Simd<double, 4> x{ -5., 0.25, 7., 3. };
    Simd<double, 4> lo{ 0., 0., 0., 0. };
    Simd<double, 4> hi{ 4., 4., 4., 4. };
    checkLanes(clamp(x, lo, hi), std::array<double, 4>{ 0., 0.25, 4., 3. });
}

TEST_CASE("Simd clamp for Simd<float, 4>") {
    Simd<float, 4> x{ -2.f, 0.5f, 9.f, 1.f };
    Simd<float, 4> lo{ 0.f, 0.f, 0.f, 0.f };
    Simd<float, 4> hi{ 1.f, 1.f, 1.f, 1.f };
    checkLanes(clamp(x, lo, hi), std::array<float, 4>{ 0.f, 0.5f, 1.f, 1.f });
}

TEST_CASE("Simd clamp matches scalar reference over a grid") {
    int mismatches = 0;
    for (double a = -2.0; a <= 2.0; a += 0.25) {
        for (double b = -2.0; b <= 2.0; b += 0.5) {
            for (double c = -2.0; c <= 2.0; c += 0.75) {
                std::array<double, 3> x{ a, b, c };
                std::array<double, 3> lo{ 0., -0.5, 0.25 };
                std::array<double, 3> hi{ 1., 0.5, 0.75 };
                Simd<double, 3> result = clamp(Simd<double, 3>(x[0], x[1], x[2]),
                                               Simd<double, 3>(lo[0], lo[1], lo[2]),
                                               Simd<double, 3>(hi[0], hi[1], hi[2]));
                auto expected = scalarClamp(x, lo, hi);
                for (size_t i = 0; i < 3; ++i)
                    mismatches += (result[i] != expected[i]);
            }
        }
    }
    CHECK(mismatches == 0);
}

TEST_CASE("Simd min and max") {
    Simd<double, 3> a{ -1., 0.5, 2. };
    Simd<double, 3> b{ 0., 0.25, 3. };
    checkLanes(min(a, b), std::array<double, 3>{ -1., 0.25, 2. });
    checkLanes(max(a, b), std::array<double, 3>{ 0., 0.5, 3. });

    Simd<double, 4> c{ 1., -2., 3., -4. };
    Simd<double, 4> d{ -1., 2., -3., 4. };
    checkLanes(min(c, d), std::array<double, 4>{ -1., -2., -3., -4. });
    checkLanes(max(c, d), std::array<double, 4>{ 1., 2., 3., 4. });
}

TEST_CASE("Simd arithmetic and comparisons") {
    Simd<double, 3> a{ 1., 2., 3. };
    Simd<double, 3> b{ 4., 5., 6. };
    checkLanes(a + b, std::array<double, 3>{ 5., 7., 9. });
    checkLanes(b - a, std::array<double, 3>{ 3., 3., 3. });
    checkLanes(a * Simd<double, 3>(2.), std::array<double, 3>{ 2., 4., 6. });
    checkLanes(-a, std::array<double, 3>{ -1., -2., -3. });

    CHECK(horizontalAll(lt(a, b)));
    CHECK(!horizontalAll(gt(a, b)));
    CHECK(horizontalAny(ge(a, Simd<double, 3>(2.))));
}

TEST_CASE("Simd select and blend") {
    Simd<double, 3> a{ 1., 2., 3. };
    Simd<double, 3> b{ 4., 5., 6. };
    checkLanes(select(SimdMask<3>{ true, false, true }, a, b), std::array<double, 3>{ 1., 5., 3. });
    checkLanes(blend<1, 0, 1>(a, b), std::array<double, 3>{ 4., 2., 6. });
}

TEST_CASE("Simd math functions") {
    checkLanes(abs(Simd<double, 3>{ -1., 2., -3. }), std::array<double, 3>{ 1., 2., 3. });
    checkLanes(floor(Simd<double, 3>{ 1.5, -1.5, 2. }), std::array<double, 3>{ 1., -2., 2. });
    checkLanes(ceil(Simd<double, 3>{ 1.5, -1.5, 2. }), std::array<double, 3>{ 2., -1., 2. });
    checkLanes(trunc(Simd<double, 3>{ 1.5, -1.5, 2. }), std::array<double, 3>{ 1., -1., 2. });
    checkLanes(round(Simd<double, 3>{ 1.4, -1.6, 2.5 }), std::array<double, 3>{ 1., -2., 3. });
    checkLanes(mix(0.5f, Simd<double, 3>{ 0., 2., 4. }, Simd<double, 3>{ 2., 4., 8. }),
               std::array<double, 3>{ 1., 3., 6. });
}

TEST_CASE("Simd horizontal reductions") {
    Simd<double, 3> a{ 3., 1., 2. };
    CHECK(horizontalMin(a) == 1.);
    CHECK(horizontalMax(a) == 3.);
    CHECK(horizontalSum(a) == 6.);
    CHECK(dot(Simd<double, 3>{ 1., 2., 3. }, Simd<double, 3>{ 4., 5., 6. }) == 32.);
    CHECK(length(Simd<double, 3>{ 3., 4., 0. }) == 5.);
}

TEST_CASE("Simd horizontalMin and horizontalMax") {
    CHECK(horizontalMin(Simd<double, 3>{ -5., -1., -3. }) == -5.);
    CHECK(horizontalMax(Simd<double, 3>{ -5., -1., -3. }) == -1.);

    CHECK(horizontalMin(Simd<double, 4>{ 7., -2., 4., 0. }) == -2.);
    CHECK(horizontalMax(Simd<double, 4>{ 7., -2., 4., 0. }) == 7.);

    CHECK(horizontalMin(Simd<float, 2>{ 3.f, 3.f }) == 3.f);
    CHECK(horizontalMax(Simd<float, 2>{ 3.f, 3.f }) == 3.f);

    // The extreme value may be in any lane, including the last one.
    CHECK(horizontalMin(Simd<double, 3>{ 2., 2., -9. }) == -9.);
    CHECK(horizontalMax(Simd<double, 3>{ 2., 2., 9. }) == 9.);

    CHECK(horizontalMin(Simd<int32_t, 4>{ 4, -7, 2, 8 }) == -7);
    CHECK(horizontalMax(Simd<int32_t, 4>{ 4, -7, 2, 8 }) == 8);

    CHECK(horizontalMin(Simd<double, 1>{ 4. }) == 4.);
    CHECK(horizontalMax(Simd<double, 1>{ 4. }) == 4.);
}

TEST_CASE("Simd rectangle geometry operations", "[widget-geometry]") {
    constexpr Simd<float, 2> constantDifference = Simd<float, 2>{ 110.f, 60.f } -
                                                   Simd<float, 2>{ 10.f, 20.f };
    STATIC_REQUIRE(constantDifference[0] == 100.f);
    STATIC_REQUIRE(constantDifference[1] == 40.f);

    const int offset = GENERATE(-20, 0, 37);
    const float alignment = GENERATE(0.f, 0.25f, 0.5f, 1.f);
    CAPTURE(offset, alignment);

    const Simd<int, 4> corners{ offset + 10, 20, offset + 110, 60 };
    const Simd<float, 4> converted = rescale<float, 1, 1>(corners);
    checkLanes(converted, std::array<float, 4>{ float(offset + 10), 20.f, float(offset + 110), 60.f });
    checkLanes(converted.low(), std::array<float, 2>{ float(offset + 10), 20.f });
    checkLanes(converted.high(), std::array<float, 2>{ float(offset + 110), 60.f });

    const Simd<float, 2> size = converted.high() - converted.low();
    checkLanes(size, std::array<float, 2>{ 100.f, 40.f });
    CHECK(horizontalMin(size) == 40.f);
    CHECK(horizontalMax(size) == 100.f);

    const Simd<float, 2> inner{ 15.f, 15.f };
    const Simd<float, 2> gap = size - inner;
    checkLanes(gap, std::array<float, 2>{ 85.f, 25.f });
    const Simd<float, 2> position = converted.low() + gap * Simd<float, 2>{ alignment, 0.5f };
    const float x = float(offset + 10) + 85.f * alignment;
    checkLanes(position, std::array<float, 2>{ x, 32.5f });
    checkLanes(concat(position, position + inner), std::array<float, 4>{ x, 32.5f, x + 15.f, 47.5f });
}

TEST_CASE("Simd knob center and radius operations", "[widget-geometry]") {
    const float offset = GENERATE(-30.f, 0.f, 25.f);
    CAPTURE(offset);
    const Simd<float, 4> corners{ offset + 12.f, 22.f, offset + 92.f, 82.f };
    const Simd<float, 2> size = corners.high() - corners.low();
    checkLanes(size, std::array<float, 2>{ 80.f, 60.f });
    CHECK(horizontalMin(size) == 60.f);
    const Simd<float, 2> center = round((corners.low() + corners.high()) * 0.5f);
    checkLanes(center, std::array<float, 2>{ offset + 52.f, 52.f });
    const Simd<float, 2> extent{ 60.f, 60.f };
    const Simd<float, 2> origin = center + (-extent) * Simd<float, 2>{ 0.5f, 0.5f };
    checkLanes(concat(origin, origin + extent),
               std::array<float, 4>{ offset + 22.f, 22.f, offset + 82.f, 82.f });
}

TEST_CASE("Simd converted rectangle subtraction probes", "[widget-geometry]") {
    const int offset = GENERATE(-20, 0, 37);
    const int construction = GENERATE(0, 1, 2);
    CAPTURE(offset, construction);
    const Simd<int, 4> integers{ offset + 10, 20, offset + 110, 60 };

    Simd<float, 4> corners;
    if (construction == 0) {
        corners = rescale<float, 1, 1>(integers);
    } else if (construction == 1) {
        corners = convertCorners(integers);
    } else {
        corners = Simd<float, 4>{ float(offset + 10), 20.f, float(offset + 110), 60.f };
    }

    INFO("corners and extracted lanes");
    checkLanes(corners, std::array<float, 4>{ float(offset + 10), 20.f, float(offset + 110), 60.f });
    const Simd<float, 2> high = corners.high();
    const Simd<float, 2> low = corners.low();
    checkLanes(high, std::array<float, 2>{ float(offset + 110), 60.f });
    checkLanes(low, std::array<float, 2>{ float(offset + 10), 20.f });

    SECTION("inline extraction and subtraction") {
        checkLanes(corners.high() - corners.low(), std::array<float, 2>{ 100.f, 40.f });
    }
    SECTION("materialized pairs and subtraction") {
        checkLanes(high - low, std::array<float, 2>{ 100.f, 40.f });
    }
    SECTION("compound subtraction of materialized pairs") {
        Simd<float, 2> result = high;
        result -= low;
        checkLanes(result, std::array<float, 2>{ 100.f, 40.f });
    }
    SECTION("scalar subtraction packed into a pair") {
        const Simd<float, 2> result{ high[0] - low[0], high[1] - low[1] };
        checkLanes(result, std::array<float, 2>{ 100.f, 40.f });
    }
    SECTION("direct checks of pair subtraction") {
        const Simd<float, 2> result = high - low;
        CHECK(result[0] == 100.f);
        CHECK(result[1] == 40.f);
    }
    SECTION("named subtraction result passed to lane checker") {
        const Simd<float, 2> result = high - low;
        checkLanes(result, std::array<float, 2>{ 100.f, 40.f });
    }
    SECTION("temporary subtraction result read across a call boundary") {
        CHECK(readPairLane(high - low, 0) == 100.f);
        CHECK(readPairLane(high - low, 1) == 40.f);
    }
    SECTION("named subtraction result read across a call boundary") {
        const Simd<float, 2> result = high - low;
        CHECK(readPairLane(result, 0) == 100.f);
        CHECK(readPairLane(result, 1) == 40.f);
    }
    SECTION("addition of a negated pair") {
        checkLanes(high + (-low), std::array<float, 2>{ 100.f, 40.f });
    }
    SECTION("addition of materialized pairs") {
        checkLanes(high + low, std::array<float, 2>{ float(2 * offset + 120), 80.f });
    }
    SECTION("multiplication of materialized pairs") {
        checkLanes(high * low,
                   std::array<float, 2>{ float((offset + 110) * (offset + 10)), 1200.f });
    }
    SECTION("non-inlined subtraction") {
        checkLanes(subtractPairs(high, low), std::array<float, 2>{ 100.f, 40.f });
    }
    SECTION("scalar subtraction of extracted lanes") {
        CHECK(high[0] - low[0] == 100.f);
        CHECK(high[1] - low[1] == 40.f);
    }
    SECTION("reversed pair subtraction") {
        checkLanes(low - high, std::array<float, 2>{ -100.f, -40.f });
    }
}

TEST_CASE("Simd rounding at half coordinates", "[widget-geometry]") {
    const int index = GENERATE(0, 1, 2, 3, 4, 5, 6, 7);
    const float inputs[] = { -60.5f, -2.5f, -1.5f, -0.5f, 0.5f, 1.5f, 2.5f, 60.5f };
    const float expected[] = { -61.f, -3.f, -2.f, -1.f, 1.f, 2.f, 3.f, 61.f };
    const float input = inputs[index];
    CAPTURE(input);
    CHECK(std::round(input) == expected[index]);
    const Simd<float, 2> rounded = round(Simd<float, 2>{ input, -input });
    CHECK(rounded[0] == expected[index]);
    CHECK(rounded[1] == -expected[index]);
    const Simd<float, 4> rounded4 = round(Simd<float, 4>{ input, -input, input, -input });
    CHECK(rounded4[0] == expected[index]);
    CHECK(rounded4[1] == -expected[index]);
    CHECK(rounded4[2] == expected[index]);
    CHECK(rounded4[3] == -expected[index]);
}

TEST_CASE("Simd rectangle subtraction in isolated functions", "[widget-geometry]") {
    const int offset = GENERATE(-20, 0, 37);
    CAPTURE(offset);
    const std::array<float, 4> values{ float(offset + 10), 20.f, float(offset + 110), 60.f };

    SECTION("operator minus after extraction") {
        checkLanes(subtractExtracted(values), std::array<float, 2>{ 100.f, 40.f });
    }
    SECTION("compound minus after extraction") {
        checkLanes(subtractCompound(values), std::array<float, 2>{ 100.f, 40.f });
    }
    SECTION("scalar subtraction packed into a pair") {
        checkLanes(subtractScalarLanes(values), std::array<float, 2>{ 100.f, 40.f });
    }
    SECTION("operator plus after extraction") {
        checkLanes(addExtracted(values), std::array<float, 2>{ float(2 * offset + 120), 80.f });
    }
}

TEST_CASE("Round loops compared with scalar rounding", "[widget-geometry][.compiler-probe]") {
    const int index = GENERATE(0, 1, 2, 3, 4, 5, 6, 7);
    const float inputs[] = { -60.5f, -2.5f, -0.5f, 0.5f, 2.5f, 60.5f, 1.25f, -1.25f };
    const float expected[] = { -61.f, -3.f, -1.f, 1.f, 3.f, 61.f, 1.f, -1.f };
    const float value = inputs[index];
    const float result = expected[index];
    CAPTURE(value);
    CHECK(std::round(value) == result);

    SECTION("one float in an array") {
        const auto rounded = roundArray(std::array<float, 1>{ value });
        CHECK(rounded[0] == result);
    }
    SECTION("two floats in an array") {
        const auto rounded = roundArray(std::array<float, 2>{ value, -value });
        CHECK(rounded[0] == result);
        CHECK(rounded[1] == -result);
    }
    SECTION("four floats in an array") {
        const auto rounded = roundArray(std::array<float, 4>{ value, -value, value, -value });
        CHECK(rounded[0] == result);
        CHECK(rounded[1] == -result);
        CHECK(rounded[2] == result);
        CHECK(rounded[3] == -result);
    }
    SECTION("two doubles in an array") {
        const auto rounded = roundArray(std::array<double, 2>{ double(value), -double(value) });
        CHECK(rounded[0] == double(result));
        CHECK(rounded[1] == -double(result));
    }
    SECTION("two floats in a non-inlined Simd round") {
        checkLanes(roundPair(Simd<float, 2>{ value, -value }), std::array<float, 2>{ result, -result });
    }
    SECTION("two floats in a loop without MSVC vectorization") {
        const auto rounded = roundPairWithoutVectorization({ value, -value });
        CHECK(rounded[0] == result);
        CHECK(rounded[1] == -result);
    }
    SECTION("two floats rounded by non-inlined scalar calls") {
        const auto rounded = roundPairWithScalarCalls({ value, -value });
        CHECK(rounded[0] == result);
        CHECK(rounded[1] == -result);
    }
    SECTION("two floats rounded without a loop") {
        const auto rounded = roundPairWithoutLoop({ value, -value });
        CHECK(rounded[0] == result);
        CHECK(rounded[1] == -result);
    }
}

TEST_CASE("Clamped Simd stored in an aggregate") {
    // Mirrors Trichromatic, which stores a Simd<double, 3> as a member and is returned by value.
    struct Holder {
        Simd<double, 3> value;
        int tag = 0;
    };
    auto makeHolder = [](Simd<double, 3> input) {
        Holder h;
        h.value = clamp(input, Simd<double, 3>(0.), Simd<double, 3>(1.));
        h.tag   = 1;
        return h;
    };
    Holder h = makeHolder(Simd<double, 3>{ -0.5, 0.25, 2. });
    checkLanes(h.value, std::array<double, 3>{ 0., 0.25, 1. });
    CHECK(h.tag == 1);
}

} // namespace Brisk
