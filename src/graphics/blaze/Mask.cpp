#include "Mask.h"

#include <optional>

#include "Blaze.h"

namespace Blaze {

namespace {

std::optional<Threads> threads;

struct StridedData {
    uint8_t* data;
    uint32_t stride;
    uint32_t width;
    uint32_t height;
};

void rasterize(StridedData mask, const IntRect& rasterBounds, const IntRect& pathBounds, const PathTag* tags,
               const FloatPoint* points, const int tagCount, const int pointCount, const FillRule fillRule) {

    Matrix translate = Matrix::CreateTranslation(-float(rasterBounds.MinX), -float(rasterBounds.MinY));
    IntRect translatedBounds = pathBounds;
    translatedBounds.MinX -= rasterBounds.MinX;
    translatedBounds.MinY -= rasterBounds.MinY;
    translatedBounds.MaxX -= rasterBounds.MinX;
    translatedBounds.MaxY -= rasterBounds.MinY;
    Geometry g(translatedBounds, tags, points, translate, tagCount, pointCount, 0xffffffffu, fillRule);

    if (!threads) {
        threads.emplace();
    }

    Rasterizer<TileDescriptor_8x8>::Rasterize(
        g, { rasterBounds.MaxX - rasterBounds.MinX, rasterBounds.MaxY - rasterBounds.MinY }, *threads,
        [](int xpos, int xend, int y, int32_t alpha, void* user, const Geometry* geometry) {
            const StridedData* stridedData = reinterpret_cast<const StridedData*>(user);
            if (y < 0 || uint32_t(y) >= stridedData->height)
                return;

            const int start = Max(xpos, 0);
            const int end   = Min(xend, int(stridedData->width));
            if (start >= end)
                return;

            uint8_t* row = stridedData->data + size_t(y) * stridedData->stride + start;
            int len      = end - start;
            memset(row, alpha, len);
        },
        &mask);
    threads->ResetFrameMemory();
}
} // namespace
} // namespace Blaze

namespace Brisk::Internal {
DenseMask rasterizePath(const Path& path, FillRule fillRule, Rectangle clip) {
    Rectangle pathBounds   = path.boundingBoxApprox().roundOutward();
    Rectangle rasterBounds = pathBounds;
    if (clip != noClipRect) {
        rasterBounds = rasterBounds.intersection(clip);
    }
    rasterBounds = rasterBounds.intersection({ 0, 0, 16'384, 16'384 });
    if (rasterBounds.empty() || rasterBounds.size().longestSide() >= 16'384)
        return DenseMask{};
    DenseMask result(rasterBounds);

    Blaze::rasterize(
        Blaze::StridedData{ result.line(0), uint32_t(result.stride), uint32_t(rasterBounds.width()),
                            uint32_t(rasterBounds.height()) },
        Blaze::IntRect(rasterBounds.x1, rasterBounds.y1, rasterBounds.width(), rasterBounds.height()),
        Blaze::IntRect(pathBounds.x1, pathBounds.y1, pathBounds.width(), pathBounds.height()),
        reinterpret_cast<const Blaze::PathTag*>(path.elements().data()),
        reinterpret_cast<const Blaze::FloatPoint*>(path.points().data()), int(path.elements().size()),
        int(path.points().size()),
        fillRule == FillRule::Winding ? Blaze::FillRule::NonZero : Blaze::FillRule::EvenOdd);

    return result;
}

} // namespace Brisk::Internal
