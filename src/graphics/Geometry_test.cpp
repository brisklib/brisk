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

#include <brisk/graphics/Geometry.hpp>

#include "Catch2Utils.hpp"

namespace Brisk {
TEST_CASE("Rectangle") {
    CHECK(Rectangle{ 0, 5, 5, 6 }.contains(Point{ 4, 5 }));

    CHECK(!Rectangle{ Point{ 2, 5 }, Size{ 5, 6 } }.empty());
    CHECK(Rectangle{ Point{ 2, 5 }, Size{ 0, 6 } }.empty());
    CHECK(Rectangle{ Point{ 2, 5 }, Size{ 5, 0 } }.empty());
    CHECK(Rectangle{ Point{ 2, 5 }, Size{ -1, 6 } }.empty());
    CHECK(Rectangle{ Point{ 2, 5 }, Size{ 5, -1 } }.empty());

    CHECK(Rectangle{ 2, 5, 4, 10 }.union_(Rectangle{ 2, 5, 4, 10 }) == Rectangle{ 2, 5, 4, 10 });
    CHECK(Rectangle{ 2, 5, 4, 10 }.union_(Rectangle{ 3, 5, 4, 10 }) == Rectangle{ 2, 5, 4, 10 });
}

TEST_CASE("Rectangle sides and center") {
    const RectangleF r{ 10.f, 20.f, 50.f, 70.f }; // 40 x 50
    CHECK(r.width() == 40.f);
    CHECK(r.height() == 50.f);
    CHECK(r.shortestSide() == 40.f);
    CHECK(r.longestSide() == 50.f);
    CHECK(r.center() == PointF(30.f, 45.f));
}

TEST_CASE("Rectangle withPadding") {
    const RectangleF r{ 0.f, 0.f, 100.f, 40.f };
    CHECK(r.withPadding(2.f) == RectangleF{ 2.f, 2.f, 98.f, 38.f });
    CHECK(r.withPadding(-1.f) == RectangleF{ -1.f, -1.f, 101.f, 41.f });
    CHECK(r.withPadding(5.f, 3.f) == RectangleF{ 5.f, 3.f, 95.f, 37.f });
    CHECK(r.withPadding(1.f, 2.f, 3.f, 4.f) == RectangleF{ 1.f, 2.f, 97.f, 36.f });
    // Padding is applied symmetrically, so a rectangle padded by -p and then by p is unchanged.
    CHECK(r.withPadding(-0.5f).withPadding(0.5f) == r);
}

TEST_CASE("Rectangle alignedRect") {
    const RectangleF outer{ 0.f, 0.f, 100.f, 50.f };
    const SizeF inner{ 24.f, 14.f };

    // Left edge, vertically centered.
    CHECK(outer.alignedRect(inner, PointF(0.f, 0.5f)) == RectangleF{ 0.f, 18.f, 24.f, 32.f });
    // Right edge, vertically centered.
    CHECK(outer.alignedRect(inner, PointF(1.f, 0.5f)) == RectangleF{ 76.f, 18.f, 100.f, 32.f });
    // Both axes centered.
    CHECK(outer.alignedRect(inner, PointF(0.5f, 0.5f)) == RectangleF{ 38.f, 18.f, 62.f, 32.f });
    // Width/height overload gives the same result.
    CHECK(outer.alignedRect(24.f, 14.f, 1.f, 0.5f) == outer.alignedRect(inner, PointF(1.f, 0.5f)));
}

TEST_CASE("Rectangle alignedRect with a switch-like interpolated value") {
    // Mirrors switchPainter: a square knob slides across the padded track.
    const RectangleF track{ 0.f, 0.f, 24.f, 14.f };
    const RectangleF padded = track.withPadding(2.f); // 20 x 10
    const float h           = padded.height();
    CHECK(padded.alignedRect(h, h, 0.f, 0.5f) == RectangleF{ 2.f, 2.f, 12.f, 12.f });
    CHECK(padded.alignedRect(h, h, 1.f, 0.5f) == RectangleF{ 12.f, 2.f, 22.f, 12.f });
    CHECK(padded.alignedRect(h, h, 0.5f, 0.5f) == RectangleF{ 7.f, 2.f, 17.f, 12.f });
}

TEST_CASE("Slider and knob geometry at runtime", "[widget-geometry]") {
    const int offset = GENERATE(-20, 0, 37);
    const float alignment = GENERATE(0.f, 0.25f, 0.5f, 1.f);
    CAPTURE(offset, alignment);

    const Rectangle input{ offset + 10, 20, offset + 110, 60 };
    const RectangleF rect = input;
    const RectangleF horizontal = rect.alignedRect(15.f, 15.f, alignment, 0.5f);
    const RectangleF vertical = rect.alignedRect(15.f, 15.f, 0.5f, 1.f - alignment);
    const float x = float(offset + 10) + 85.f * alignment;
    const float y = 20.f + 25.f * (1.f - alignment);
    CHECK(horizontal.x1 == x);
    CHECK(horizontal.y1 == 32.5f);
    CHECK(horizontal.x2 == x + 15.f);
    CHECK(horizontal.y2 == 47.5f);
    CHECK(vertical.x1 == float(offset) + 52.5f);
    CHECK(vertical.y1 == y);
    CHECK(vertical.x2 == float(offset) + 67.5f);
    CHECK(vertical.y2 == y + 15.f);

    const PointF center = rect.center().round();
    const float radius = rect.shortestSide() * 0.5f;
    CHECK(center.x == float(offset + 60));
    CHECK(center.y == 40.f);
    CHECK(radius == 20.f);
    const RectangleF arc = center.alignedRect(Size(radius * 2), PointF(0.5f, 0.5f));
    CHECK(arc.x1 == float(offset + 40));
    CHECK(arc.y1 == 20.f);
    CHECK(arc.x2 == float(offset + 80));
    CHECK(arc.y2 == 60.f);
}

using Catch::Approx;

TEST_CASE("Polar") {
    CHECK(Approx(PolarF(PointF(10.f, 0.f)).angle).margin(0.002f) == 0.0f);
    CHECK(Approx(PolarF(PointF(10.f, 0.f)).radius).margin(0.002f) == 10.0f);
}
} // namespace Brisk
