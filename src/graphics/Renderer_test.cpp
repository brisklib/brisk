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

#include <brisk/core/Reflection.hpp>
#include <brisk/core/Text.hpp>
#include <brisk/core/Time.hpp>
#include <brisk/core/Utilities.hpp>
#include <brisk/graphics/Canvas.hpp>
#include <brisk/graphics/Color.hpp>
#include <brisk/graphics/Geometry.hpp>
#include <brisk/graphics/Image.hpp>
#include <brisk/graphics/NativeWindowHandle.hpp>
#include <brisk/graphics/Palette.hpp>
#include <brisk/graphics/RenderState.hpp>
#include <brisk/graphics/Renderer.hpp>

#include "Catch2Utils.hpp"
#include "VisualTests.hpp"
#include "brisk/core/Log.hpp"
#ifdef BRISK_WEBGPU
#include <brisk/graphics/WebGpu.hpp>
#endif

namespace Brisk {

static void registerTestFonts() {
    REQUIRE(fonts
                ->addFontFromFile(fs::path(PROJECT_SOURCE_DIR) / "resources" / "fonts" / "Lato-Medium.ttf",
                                  "Lato")
                .has_value());
    REQUIRE(
        fonts
            ->addFontFromFile(fs::path(PROJECT_SOURCE_DIR) / "resources" / "fonts" / "Lato-Heavy.ttf", "Lato")
            .has_value());
    REQUIRE(
        fonts
            ->addFontFromFile(fs::path(PROJECT_SOURCE_DIR) / "resources" / "fonts" / "Lato-Light.ttf", "Lato")
            .has_value());
    REQUIRE(fonts
                ->addFontFromFile(fs::path(PROJECT_SOURCE_DIR) / "resources" / "fonts" / "Lato-Medium.ttf",
                                  "LatoMedium")
                .has_value());
    REQUIRE(
        fonts
            ->addFontFromFile(fs::path(PROJECT_SOURCE_DIR) / "resources" / "fonts" / "NotoColorEmoji-SVG.otf",
                              "Noto Emoji")
            .has_value());
}

namespace {

class PipelineTestDevice final : public RenderDevice {
public:
    RenderDeviceInfo info() const final { return {}; }
    RendererBackend backend() const noexcept final { return defaultBackend; }
    bool valid() const noexcept final { return true; }
    void onDeviceLost(DeviceLostCallback) final {}
    expected<Rc<WindowRenderTarget>, GpuError> createWindowTarget(
        const NativeWindow*, PixelType, DepthStencilType, int) final {
        return unexpected(GpuError::UnsupportedFormat);
    }
    expected<Rc<ImageRenderTarget>, GpuError> createImageTarget(Size, PixelType, DepthStencilType, int) final {
        return unexpected(GpuError::UnsupportedFormat);
    }
    Rc<RenderEncoder> createEncoder() final { return nullptr; }
    RenderResources& resources() final { return m_resources; }
    RenderLimits limits() const final { return { 1024, 1024, 1 }; }
    expected<void, GpuError> createImageBackend(Rc<Image>) final {
        return unexpected(GpuError::UnsupportedFormat);
    }

private:
    RenderResources m_resources;
};

class PipelineTestTarget final : public RenderTarget {
public:
    Size size() const final { return { 10, 10 }; }
    RenderTargetType type() const noexcept final { return RenderTargetType::Image; }
    bool valid() const noexcept final { return true; }
};

class PipelineTestEncoder final : public RenderEncoder {
public:
    explicit PipelineTestEncoder(PipelineTestDevice& device) : m_device(device) {}
    RenderDevice* device() const final { return &m_device; }
    bool valid() const noexcept final { return true; }
    VisualSettings visualSettings() const final { return {}; }
    void setVisualSettings(const VisualSettings&) final {}
    status<GpuError> begin(Rc<RenderTarget> target, std::optional<ColorF>) final {
        if (failBegin) {
            current = nullptr;
            return unexpected(GpuError::OutOfMemory);
        }
        current = std::move(target);
        return {};
    }
    void batch(std::span<const RenderState>, std::span<const uint32_t>) final { ++batches; }
    void end() final { ++ends; current = nullptr; }
    void wait() final {}
    Rc<RenderTarget> currentTarget() const final { return current; }
    void beginFrame(uint64_t) final {}
    void endFrame(DurationCallback) final {}

    bool failBegin = false;
    int batches = 0;
    int ends = 0;
    Rc<RenderTarget> current;

private:
    PipelineTestDevice& m_device;
};

} // namespace

TEST_CASE("Render pipeline handles failed encoder begin") {
    PipelineTestDevice device;
    auto encoder = std::make_shared<PipelineTestEncoder>(device);
    auto target = std::make_shared<PipelineTestTarget>();
    encoder->failBegin = true;
    {
        RenderPipeline pipeline(encoder, target);
        pipeline.command(RenderStateEx(ShaderType::Rectangle, nullptr));
        REQUIRE_FALSE(pipeline.flush());
    }
    CHECK(encoder->batches == 0);
    CHECK(encoder->ends == 0);
    CHECK(device.resources().currentCommand == 0);

    encoder->failBegin = false;
    {
        RenderPipeline pipeline(encoder, target);
        pipeline.command(RenderStateEx(ShaderType::Rectangle, nullptr));
        CHECK(pipeline.flush());
    }
    CHECK(encoder->batches == 1);
    CHECK(encoder->ends == 1);
}

TEST_CASE("Render pipeline discards pending commands if encoder is no longer active") {
    PipelineTestDevice device;
    auto encoder = std::make_shared<PipelineTestEncoder>(device);
    auto target = std::make_shared<PipelineTestTarget>();
    {
        RenderPipeline pipeline(encoder, target);
        pipeline.command(RenderStateEx(ShaderType::Rectangle, nullptr));
        encoder->end();
        encoder->failBegin = true;
        REQUIRE_FALSE(encoder->begin(target, std::nullopt));
        REQUIRE_FALSE(pipeline.flush());
        pipeline.command(RenderStateEx(ShaderType::Rectangle, nullptr));
    }
    CHECK(encoder->batches == 0);
    CHECK(encoder->ends == 1);
    CHECK(device.resources().firstCommand == device.resources().currentCommand);
}

TEST_CASE("Renderer Info", "[gpu]") {
    expected<Rc<RenderDevice>, RenderDeviceError> device_ = getRenderDevice();
    REQUIRE(device_.has_value());
    Rc<RenderDevice> device = *device_;
    RenderDeviceInfo info   = device->info();
#ifdef BRISK_DEBUG_GPU
    fmt::print("#########################################################\n");
    fmt::print("{}\n", info);
    fmt::print("#########################################################\n");
#endif
    freeRenderDevice();
}

TEST_CASE("Renderer devices", "[gpu]") {
    expected<Rc<RenderDevice>, RenderDeviceError> d;
#ifdef BRISK_D3D11
    d = createRenderDevice(RendererBackend::D3d11, RendererDeviceSelection::HighPerformance);
    REQUIRE(d.has_value());
    fmt::print("[D3d11] HighPerformance: {}\n", (*d)->info().device);
    d = createRenderDevice(RendererBackend::D3d11, RendererDeviceSelection::LowPower);
    REQUIRE(d.has_value());
    fmt::print("[D3d11] LowPower: {}\n", (*d)->info().device);
    d = createRenderDevice(RendererBackend::D3d11, RendererDeviceSelection::Default);
    REQUIRE(d.has_value());
    fmt::print("[D3d11] Default: {}\n", (*d)->info().device);
#endif

#ifdef BRISK_WEBGPU
    d = createRenderDevice(RendererBackend::WebGpu, RendererDeviceSelection::HighPerformance);
    REQUIRE(d.has_value());
    fmt::print("[WebGpu] HighPerformance: {}\n", (*d)->info().device);
    d = createRenderDevice(RendererBackend::WebGpu, RendererDeviceSelection::LowPower);
    REQUIRE(d.has_value());
    fmt::print("[WebGpu] LowPower: {}\n", (*d)->info().device);
    d = createRenderDevice(RendererBackend::WebGpu, RendererDeviceSelection::Default);
    REQUIRE(d.has_value());
    fmt::print("[WebGpu] Default: {}\n", (*d)->info().device);
#endif
}

TEST_CASE("Renderer - fonts") {
    registerTestFonts();

    constexpr int S = 2;
    Font font{ "Lato", 27.f * S };
    font.hinting = FontHinting::Disable;

    renderTest(
        "rr-fonts", { 1200 * S, 600 * S },
        [&](RenderContext& context) {
            Canvas canvas(context);

            Rectangle rect;
            ColorF c;
            canvas.setFont(font);
            for (int i = 0; i < 10; ++i) {
                c    = ColorOf<float, ColorGamma::sRGB>(i / 9.f);
                rect = Rectangle{ 0, i * 60 * S, 600 * S, (i + 1) * 60 * S };
                canvas.setFillColor(c);
                canvas.fillRect(rect);
                canvas.setFillColor(Palette::white);
                canvas.fillText("The quick brown fox jumps over the lazy dog", rect, PointF(0.5f, 0.5f));
                c    = ColorOf<float, ColorGamma::sRGB>(1.f - i / 9.f);
                rect = Rectangle{ 600 * S, i * 60 * S, 1200 * S, (i + 1) * 60 * S };
                canvas.setFillColor(c);
                canvas.fillRect(rect);
                canvas.setFillColor(Palette::black);
                canvas.fillText("The quick brown fox jumps over the lazy dog", rect, PointF(0.5f, 0.5f));
            }
        },
        true, ColorF{ 1.f, 1.f });
}

TEST_CASE("Html text") {
    registerTestFonts();

    renderTest("html-text", Size{ 300, 150 }, [](RenderContext& context) {
        Canvas canvas(context);
        canvas.setFillColor(Palette::white);
        canvas.fillRect({ 0, 0, 300, 150 });
        canvas.setFillColor(Palette::black);
        canvas.setFont(Font{ "Lato", 25.f });
        canvas.fillText(
            TextWithOptions("The <b>quick</b> <font color=\"brown\">brown</font> <u>fox<br/>jumps</u> over "
                            "the <small>lazy</small> dog",
                            TextOptions::Html),
            Rectangle{ 30, 30, 270, 120 });
    }, true);
}

TEST_CASE("Renderer", "[gpu]") {
    const Rectangle frameBounds = Rectangle{ 0, 0, 480, 320 };
    RectangleF rect             = frameBounds.withPadding(10);
    float radius                = frameBounds.shortestSide() * 0.2f;
    float strokeWidth           = frameBounds.shortestSide() * 0.05f;

    SECTION("Canvas") {
        renderTest(
            "rr", frameBounds.size(),
            [&](RenderContext& context) {
                Canvas canvas(context, CanvasFlags::None);
                Path path;
                path.addRoundRect(rect, radius);
                canvas.setStrokeWidth(strokeWidth);
                canvas.setStrokeColor(Palette::black);
                Gradient grad(GradientType::Linear, frameBounds.at(0.1f, 0.1f), frameBounds.at(0.9f, 0.9f));
                grad.addStop(0.f, Palette::Standard::green);
                grad.addStop(1.f, Palette::Standard::red);
                canvas.setFillPaint(grad);
                canvas.fillPath(path);
                canvas.strokePath(path);
            },
            false, ColorF{ 0.5f, 0.5f, 0.5f, 1.f });
    }
}

TEST_CASE("Atlas overflow", "[gpu]") {
    constexpr Size size{ 2048, 2048 };
    renderTest("overflow-lines", size, [&](RenderContext& context) {
        Canvas canvas(context, CanvasFlags::None);
        canvas.setFillColor(Palette::white);
        canvas.fillRect(RectangleF(PointF{}, size));
        for (int i = 0; i < 200; ++i) {
            Path path;
            canvas.setFillColor(Palette::Standard::index(i));
            path.addRect(RectangleF(0.f, 2 * i, size.width, 2 * i + 1));
            path.addRect(RectangleF(2 * i, 0.f, 2 * i + 1, size.height));
            canvas.fillPath(path);
        }
    });
}

template <typename Fn>
static void blendingTest(std::string s, Size size, Fn&& fn) {
    linearColor = false;
    SECTION("sRGB") {
        renderTest(s + "_sRGB", size, fn, false, Palette::transparent, 0.06f);
    }
    linearColor = true;
    SECTION("Linear") {
        renderTest(s + "_Linear", size, fn, false, Palette::transparent, 0.06f);
    }
    linearColor = false;
}

TEST_CASE("Blending", "[gpu]") {
    constexpr Size canvasSize{ 1200, 1200 };
    constexpr int rowHeight = 100;
    blendingTest("blending1", canvasSize, [&](RenderContext& context) {
        Canvas canvas(context);
        auto bands = [&canvas BRISK_IF_GCC(, canvasSize)](int index, int count, Color background,
                                                          Color foreground) {
            canvas.setFillColor(background);
            canvas.fillRect(RectangleF(Point(0, index * rowHeight), Size(canvasSize.width, rowHeight)));
            for (int i = 0; i <= count; ++i) {
                canvas.setFillColor(foreground.multiplyAlpha(static_cast<float>(i) / count));
                canvas.fillRect(RectangleF(i * canvasSize.width / (count + 1), index * rowHeight,
                                           (i + 1) * canvasSize.width / (count + 1),
                                           (index + 1) * rowHeight));
            }
        };
        auto gradient = [&canvas BRISK_IF_GCC(, canvasSize)](int index, Color background, Color start,
                                                             Color end) {
            canvas.setFillColor(background);
            canvas.fillRect(RectangleF(Point(0, index * rowHeight), Size(canvasSize.width, rowHeight)));
            canvas.setFillPaint(LinearGradient(Point{ 0, 0 }, Point{ canvasSize.width, 0 }, start, end));
            canvas.fillRect(RectangleF(Point(0, index * rowHeight), Size(canvasSize.width, rowHeight)));
        };
        bands(0, 10, Palette::black, Palette::white);
        bands(1, 50, Palette::black, Palette::white);
        gradient(2, Palette::black, Palette::transparent, Palette::white);
        gradient(3, Palette::black, Palette::black, Palette::white);
        bands(4, 10, Palette::red, Palette::green);
        bands(5, 50, Palette::red, Palette::green);
        gradient(6, Palette::red, Palette::transparent, Palette::green);
        gradient(7, Palette::red, Palette::red, Palette::green);
        bands(8, 10, Palette::cyan, Palette::red);
        bands(9, 50, Palette::cyan, Palette::red);
        gradient(10, Palette::cyan, Palette::transparent, Palette::red);
        gradient(11, Palette::cyan, Palette::cyan, Palette::red);
    });
}

TEST_CASE("Gradients", "[gpu]") {
    constexpr Size canvasSize{ 1000, 100 };
    blendingTest("gradients1", canvasSize, [&](RenderContext& context) {
        Canvas canvas(context);
        Gradient grad{ GradientType::Linear, PointF{ 0, 0 }, PointF{ 1000, 0 } };
        grad.addStop(0.000f, Palette::black);
        grad.addStop(0.333f, Palette::white);
        grad.addStop(0.667f, Palette::black);
        grad.addStop(1.000f, Palette::white);
        canvas.setFillPaint(std::move(grad));
        canvas.fillRect(RectangleF{ 0, 0, 1000.f, 50.f });
        grad = Gradient{ GradientType::Linear, PointF{ 0, 0 }, PointF{ 1000, 0 } };
        grad.addStop(0.000f, Palette::red);
        grad.addStop(0.333f, Palette::green);
        grad.addStop(0.667f, Palette::red);
        grad.addStop(1.000f, Palette::green);
        canvas.setFillPaint(std::move(grad));
        canvas.fillRect(RectangleF{ 0, 50.f, 1000.f, 100.f });
    });
}

TEST_CASE("TextureFill", "[gpu]") {
    constexpr Size canvasSize{ 400, 400 };
    blendingTest("texturefill", canvasSize, [&](RenderContext& context) {
        Rc<Image> checkerboard = rcnew Image({ 20, 20 }, ImageFormat::RGBA);
        {
            auto wr = checkerboard->mapWrite<ImageFormat::RGBA>();
            wr.forPixels([](int32_t x, int32_t y, PixelRGBA8& pix) {
                Color c = x < 10 != y < 10 ? 0x592d07_rgb : 0xf0bf7f_rgb;
                colorToPixel(pix, c);
            });
        }

        Canvas canvas(context);
        canvas.setFillPaint(Texture{ checkerboard });
        canvas.fillRect(RectangleF{ 0, 0, 400, 200 });
        canvas.setFillPaint(Texture{ checkerboard, Matrix::rotation(45.f) });
        canvas.fillRect(RectangleF{ 0, 200, 400, 400 });
    });
}

TEST_CASE("Canvas::drawImage", "[gpu]") {
    renderTest("rotate-texture", Size{ 300, 300 }, [](RenderContext& context) {
        Canvas canvas(context);
        auto bytes = readBytes(fs::path(PROJECT_SOURCE_DIR) / "src/testdata/16616460-rgba.png");
        REQUIRE(bytes.has_value());
        auto image = pngDecode(*bytes, ImageFormat::RGBA, true);
        REQUIRE(image.has_value());
        canvas.drawImage({ 100, 100, 200, 200 }, *image, Matrix{}.rotate(15, 50.f, 50.f));
    });
    renderTest("rotate-texture-rect", Size{ 300, 300 }, [](RenderContext& context) {
        Canvas canvas(context);
        auto bytes = readBytes(fs::path(PROJECT_SOURCE_DIR) / "src/testdata/16616460-rgba.png");
        REQUIRE(bytes.has_value());
        auto image = pngDecode(*bytes, ImageFormat::RGBA, true);
        REQUIRE(image.has_value());
        canvas.setTransform(Matrix{}.rotate(15, 150.f, 150.f));
        canvas.drawImage({ 100, 100, 200, 200 }, *image);
    });
    renderTest("rotate-rect", Size{ 300, 300 }, [](RenderContext& context) {
        Canvas canvas(context);
        canvas.setTransform(Matrix{}.rotate(15, 150.f, 150.f));
        canvas.setFillColor(Palette::Standard::green);
        canvas.fillRect({ 100, 100, 200, 200 });
    });
}

TEST_CASE("Emoji") {
    registerTestFonts();

    const Size size{ 1200, 200 };
    renderTest("emoji-only", size, [&](RenderContext& context) {
        Canvas canvas(context);
        Rectangle rect({}, size);
        canvas.setFont({ "Noto Emoji", 60.f });
        canvas.setFillColor(Palette::black);
        canvas.fillText("🐢👑🌟🧿📸🚨🏡🕊️🏆😻✌️🍀🎨🌴🍜", rect, PointF(0.5f, 0.5f));
    }, false);

    renderTest(
        "emoji-text", size,
        [&](RenderContext& context) {
            Canvas canvas(context);
            Rectangle rect({}, size);
            canvas.setFont({ "Lato,Noto Emoji", 72.f });
            canvas.setFillColor(Palette::black);
            canvas.fillText("Crown: 👑, Star: 🌟 Camera: 📸", rect, PointF(0.5f, 0.5f));
        },
        true, ColorF(0.5f));
}

TEST_CASE("GlobalScissor") {
    renderTest("setGlobalScissor0", Size{ 256, 256 }, [&](RenderContext& context) {
        Canvas canvas(context);
        Rectangle rect({}, Size{ 256, 256 });
        canvas.setFillPaint(LinearGradient({ 0, 0 }, { 256, 256 }, Palette::cyan, Palette::magenta));
        canvas.fillRect(rect);
    });
    renderTest("setGlobalScissor1", Size{ 256, 256 }, [&](RenderContext& context) {
        Canvas canvas(context);
        Rectangle rect({}, Size{ 256, 256 });
        context.setGlobalScissor(Rectangle{ 10, 20, 100, 200 });
        canvas.setFillPaint(LinearGradient({ 0, 0 }, { 256, 256 }, Palette::cyan, Palette::magenta));
        canvas.fillRect(rect);
    });
    renderTest("setGlobalScissor2", Size{ 256, 256 }, [&](RenderContext& context) {
        Canvas canvas(context);
        Rectangle rect({}, Size{ 256, 256 });
        canvas.transform(Matrix().rotate(45, 128, 128));
        context.setGlobalScissor(Rectangle{ 10, 20, 100, 200 });
        canvas.setFillPaint(LinearGradient({ 0, 0 }, { 256, 256 }, Palette::cyan, Palette::magenta));
        canvas.fillRect(rect);
    });
}

TEST_CASE("ClipRect") {
    renderTest("setClipRect1", Size{ 256, 256 }, [&](RenderContext& context) {
        Canvas canvas(context);
        Rectangle rect({}, Size{ 256, 256 });
        canvas.setClipRect(Rectangle{ 10, 20, 100, 200 });
        canvas.setFillPaint(LinearGradient({ 0, 0 }, { 256, 256 }, Palette::cyan, Palette::magenta));
        canvas.fillRect(rect);
    });
    renderTest("setClipRect2", Size{ 256, 256 }, [&](RenderContext& context) {
        Canvas canvas(context);
        Rectangle rect({}, Size{ 256, 256 });
        canvas.transform(Matrix().rotate(45, 128, 128));
        canvas.setClipRect(Rectangle{ 10, 20, 100, 200 });
        canvas.setFillPaint(LinearGradient({ 0, 0 }, { 256, 256 }, Palette::cyan, Palette::magenta));
        canvas.fillRect(rect);
    });
}

TEST_CASE("ClipPath") {
    renderTest("setClipPath1", Size{ 256, 256 }, [&](RenderContext& context) {
        Canvas canvas(context);
        Rectangle rect({}, Size{ 256, 256 });
        Path clipPath;
        clipPath.addPolygon(8, 100.f, 0.f, 0.f, 128.f, 128.f);
        canvas.setClipPath(clipPath);
        canvas.setFillPaint(LinearGradient({ 0, 0 }, { 256, 256 }, Palette::cyan, Palette::magenta));
        canvas.fillRect(rect);
    });
    renderTest("setClipPath2", Size{ 256, 256 }, [&](RenderContext& context) {
        Canvas canvas(context);
        Path clipPath;
        clipPath.addPolygon(8, 100.f, 0.f, 0.f, 128.f, 128.f);
        canvas.setClipPath(clipPath);
        canvas.setFillPaint(LinearGradient({ 0, 0 }, { 256, 256 }, Palette::cyan, Palette::magenta));
        Rectangle rect({ 64 - 24, 64 - 24 }, Size{ 128 + 48, 128 + 48 });
        canvas.fillRect(rect);
    });
    renderTest("setClipPath3", Size{ 256, 256 }, [&](RenderContext& context) {
        Canvas canvas(context);
        Path clipPath;
        canvas.transform(Matrix().rotate(30, 128, 128));
        clipPath.addPolygon(8, 100.f, 0.f, 0.f, 128.f, 128.f);
        canvas.setClipPath(clipPath);
        canvas.setFillPaint(LinearGradient({ 0, 0 }, { 256, 256 }, Palette::cyan, Palette::magenta));
        Rectangle rect({ 64 - 24, 64 - 24 }, Size{ 128 + 48, 128 + 48 });
        canvas.fillRect(rect);
    });
}

TEST_CASE("Multi-pass render") {
    renderTest<true, true>(
        "MultiPass1", Size{ 256, 256 }, [&](Rc<RenderEncoder> encoder, Rc<ImageRenderTarget> target) {
            {
                RenderPipeline pipeline(encoder, target, Palette::transparent);
                Canvas canvas(pipeline);
                Rectangle rect({}, Size{ 256, 256 });
                canvas.setFillPaint(LinearGradient({ 0, 0 }, { 0, 256 }, Palette::red, Palette::transparent));
                canvas.fillRect(rect);
            }
            {
                RenderPipeline pipeline(encoder, target, std::nullopt);
                Canvas canvas(pipeline);
                Rectangle rect({}, Size{ 256, 256 });
                canvas.setFillPaint(
                    LinearGradient({ 0, 0 }, { 256, 0 }, Palette::blue, Palette::transparent));
                canvas.fillRect(rect);
            }
        });
}

TEST_CASE("Shadow") {
    renderTest(
        "shadows", Size{ 1536, 256 },
        [&](RenderContext& context) {
            Canvas canvas(context);
            for (int i = 0; i < 6; ++i) {
                RectangleF box{ 256.f * i, 0, 256.f * i + 256, 256 };
                context.setGlobalScissor(box);
                float shadowSize = 2 << i;
                canvas.setFillColor(Palette::black);
                canvas.blurRect(box.withPadding(64.f), shadowSize);
            }
        },
        false, Palette::white);

    renderTest(
        "shadows-rounded", Size{ 1536, 256 },
        [&](RenderContext& context) {
            Canvas canvas(context);
            for (int i = 0; i < 6; ++i) {
                RectangleF box{ 256.f * i, 0, 256.f * i + 256, 256 };
                context.setGlobalScissor(box);
                float boxRadius = 2 << i;
                canvas.setFillColor(Palette::black);
                canvas.blurRect(box.withPadding(64.f), 16.f, boxRadius);
            }
        },
        false, Palette::white);
    renderTest(
        "shadows-rounded2", Size{ 1536, 256 },
        [&](RenderContext& context) {
            Canvas canvas(context);
            for (int i = 0; i < 6; ++i) {
                RectangleF box{ 256.f * i, 0, 256.f * i + 256, 256 };
                context.setGlobalScissor(box);
                float shadowSize = 1 << i;
                canvas.setFillColor(Palette::black);
                canvas.blurRect(box.withPadding(64.f), shadowSize, { 0.f, 32.f, 8.f, 0.f });
            }
        },
        false, Palette::white);
}

TEST_CASE("Canvas opacity") {
    renderTest("canvas-opacity", Size{ 256, 192 }, [&](RenderContext& context) {
        Canvas canvas(context);
        canvas.setOpacity(0.5f);
        canvas.setFillColor(Palette::black);
        canvas.fillRect({ 0, 0, 256, 64 });
        Gradient gradient(GradientType::Linear);
        gradient.setStartPoint({ 0, 0 });
        gradient.setEndPoint({ 256, 0 });
        gradient.addStop(0.f, Palette::green);
        gradient.addStop(1.f, Palette::red);
        canvas.setFillPaint(gradient);
        canvas.fillRect({ 0, 64, 256, 128 });
        Rc<Image> image = rcnew Image(Size{ 4, 4 });
        {
            auto wr = image->mapWrite();
            wr.clear(Palette::blue);
        }
        canvas.setFillPaint(Texture{ std::move(image), {}, SamplerMode::Clamp });
        canvas.fillRect({ 0, 128, 256, 192 });
    });
}

enum class TestMode {
    Fill   = 1,
    Stroke = 2,
    Draw   = 3,
};
template <>
inline constexpr std::initializer_list<NameValuePair<TestMode>> defaultNames<TestMode>{
    { "fill", TestMode::Fill },
    { "stroke", TestMode::Stroke },
    { "draw", TestMode::Draw },
};

template <>
inline constexpr std::initializer_list<NameValuePair<CapStyle>> defaultNames<CapStyle>{
    { "flat", CapStyle::Flat },
    { "square", CapStyle::Square },
    { "round", CapStyle::Round },
};

template <>
inline constexpr std::initializer_list<NameValuePair<JoinStyle>> defaultNames<JoinStyle>{
    { "bevel", JoinStyle::Bevel },
    { "miter", JoinStyle::Miter },
    { "round", JoinStyle::Round },
};

template <>
inline constexpr std::initializer_list<NameValuePair<GradientType>> defaultNames<GradientType>{
    { "linear", GradientType::Linear },
    { "radial", GradientType::Radial },
    { "angular", GradientType::Angular },
    { "reflected", GradientType::Reflected },
};
using enum TestMode;

static void drawRect(Canvas& canvas, TestMode mode, RectangleF r) {
    switch (mode) {
    case Fill:
        canvas.fillRect(r);
        break;
    case Stroke:
        canvas.strokeRect(r);
        break;
    case Draw:
        canvas.drawRect(r);
        break;
    }
}

static void drawPath(Canvas& canvas, TestMode mode, const Path& p) {
    switch (mode) {
    case Fill:
        canvas.fillPath(p);
        break;
    case Stroke:
        canvas.strokePath(p);
        break;
    case Draw:
        canvas.drawPath(p);
        break;
    }
}

TEST_CASE("Canvas optimization") {
    for (TestMode mode : { Fill, Stroke, Draw }) {
        renderTest(
            "canvas-1-{}"_fmt(mode), Size{ 100, 100 },
            [&](RenderContext& context) {
                Canvas canvas(context);
                canvas.setJoinStyle(JoinStyle::Round);
                canvas.setFillColor(Palette::Standard::cyan);
                drawRect(canvas, mode, { 20, 20, 80, 80 });
            },
            false, defaultBackColor, 0.075f);
        renderTest(
            "canvas-2-{}"_fmt(mode), Size{ 100, 100 },
            [&](RenderContext& context) {
                Canvas canvas(context);
                canvas.setJoinStyle(JoinStyle::Round);
                canvas.setFillColor(Palette::Standard::cyan);
                canvas.setTransform(Matrix::translation(+4.5f, -3.f));
                drawRect(canvas, mode, { 20, 20, 80, 80 });
            },
            false, defaultBackColor, 0.075f);
        renderTest(
            "canvas-3-{}"_fmt(mode), Size{ 100, 100 },
            [&](RenderContext& context) {
                Canvas canvas(context);
                canvas.setJoinStyle(JoinStyle::Round);
                canvas.setFillPaint(
                    LinearGradient({ 20, 20 }, { 80, 80 }, Palette::Standard::cyan, Palette::Standard::pink));
                canvas.setTransform(Matrix().scale(0.75f, 0.75f, 50.f, 50.f));
                drawRect(canvas, mode, { 20, 20, 80, 80 });
            },
            false, defaultBackColor, 0.075f);
        renderTest(
            "canvas-4-{}"_fmt(mode), Size{ 100, 100 },
            [&](RenderContext& context) {
                Canvas canvas(context);
                canvas.setJoinStyle(JoinStyle::Round);
                canvas.setFillPaint(
                    RadialGradient({ 20, 20 }, 84.85, Palette::Standard::cyan, Palette::Standard::pink));
                canvas.setTransform(Matrix().rotate(60.f, 50.f, 50.f));
                drawRect(canvas, mode, { 20, 20, 80, 80 });
            },
            false, defaultBackColor, 0.075f);
        renderTest(
            "canvas-5-{}"_fmt(mode), Size{ 100, 100 },
            [&](RenderContext& context) {
                Canvas canvas(context);
                canvas.setJoinStyle(JoinStyle::Round);
                canvas.setStrokeWidth(0.15f);
                canvas.setFillPaint(
                    RadialGradient({ 20, 20 }, 84.85, Palette::Standard::cyan, Palette::Standard::pink));
                canvas.setTransform(Matrix::scaling(100.f));
                drawRect(canvas, mode, { 0.2f, 0.2f, 0.8f, 0.8f });
            },
            false, defaultBackColor, 0.075f);
        renderTest(
            "canvas-6-{}"_fmt(mode), Size{ 100, 100 },
            [&](RenderContext& context) {
                Canvas canvas(context);
                canvas.setJoinStyle(JoinStyle::Round);
                canvas.setFillPaint(
                    RadialGradient({ 20, 20 }, 84.85, Palette::Standard::cyan, Palette::Standard::pink));
                canvas.setTransform(Matrix::scaling(10.f));
                drawRect(canvas, mode, { 2, 2, 8, 8 });
            },
            false, defaultBackColor, 0.075f);
        renderTest(
            "canvas-7-{}"_fmt(mode), Size{ 100, 100 },
            [&](RenderContext& context) {
                Canvas canvas(context);
                canvas.setJoinStyle(JoinStyle::Miter);
                canvas.setStrokeWidth(15.f);
                canvas.setFillPaint(
                    RadialGradient({ 20, 20 }, 84.85, Palette::Standard::cyan, Palette::Standard::pink));
                drawRect(canvas, mode, { 20, 20, 80, 80 });
            },
            false, defaultBackColor, 0.075f);
        renderTest(
            "canvas-8-{}"_fmt(mode), Size{ 100, 100 },
            [&](RenderContext& context) {
                Canvas canvas(context);
                canvas.setJoinStyle(JoinStyle::Round);
                canvas.setFillColor(Palette::Standard::orange);
                Path path;
                path.addRoundRect({ 20, 20, 80, 80 }, 10.f);
                drawPath(canvas, mode, path);
            },
            false, defaultBackColor, 0.075f);
    }
    for (CapStyle style : { CapStyle::Flat, CapStyle::Round, CapStyle::Square }) {
        renderTest(
            "canvas-9-{}"_fmt(style), Size{ 100, 100 },
            [&](RenderContext& context) {
                Canvas canvas(context);
                canvas.setCapStyle(style);
                canvas.setStrokeWidth(15.f);
                canvas.setStrokeColor(Palette::Standard::amber);
                canvas.strokeLine({ 20, 20 }, { 80, 80 });
            },
            false, defaultBackColor, 0.075f);
    }
}

TEST_CASE("Canvas scissors") {
    renderTest("canvas-scissors1", Size{ 256, 256 }, [](RenderContext& context) {
        Canvas canvas(context);
        canvas.setStrokeColor(Palette::black);
        canvas.setStrokeWidth(2.f);
        canvas.setFillColor(Palette::Standard::lime);
        canvas.setClipRect(RectangleF{ 0, 0, 128, 128 });
        canvas.drawRect(Rectangle{ 10, 10, 246, 246 });
    });
}

TEST_CASE("Canvas transform") {
    renderTest("canvas-transform", Size{ 128, 64 }, [](RenderContext& context) {
        Canvas canvas(context);
        canvas.setFillColor(Palette::Standard::green);
        canvas.setStrokeColor(Palette::Standard::pink);
        canvas.setStrokeWidth(4.f);
        canvas.drawRect(Rectangle{ 10, 10, 54, 54 });
        canvas.transform(Matrix().rotate(10.f, { 32.f, 32.f }));
        canvas.transform(Matrix::translation(64.f, 0));
        canvas.setFillColor(Palette::Standard::pink);
        canvas.setStrokeColor(Palette::Standard::green);
        canvas.drawRect(Rectangle{ 10, 10, 54, 54 });
    });
    renderTest("canvas-transform2", Size{ 10, 30 }, [](RenderContext& context) {
        Canvas canvas(context);
        canvas.setStrokeColor(Palette::black);
        canvas.setStrokeWidth(1.f);
        canvas.strokeLine({ 1.f, 1.f }, { 9.f, 9.f });
        canvas.transform(Matrix::translation(0, 10));
        canvas.strokeLine({ 1.f, 1.f }, { 9.f, 9.f });
        canvas.transform(Matrix::translation(0, 10));
        canvas.strokeLine({ 1.f, 1.f }, { 9.f, 9.f });
    });
}

TEST_CASE("Semitransparent fill and stroke") {
    renderTest("canvas-semitransparent-fs", Size{ 64, 64 }, [](RenderContext& context) {
        Canvas canvas(context);
        canvas.setFillColor(Palette::white.multiplyAlpha(0.5f));
        canvas.setStrokeColor(Palette::black.multiplyAlpha(0.5f));
        canvas.setStrokeWidth(8);
        canvas.drawRect(Rectangle{ 10, 10, 54, 54 });
    });
    renderTest("canvas-semitransparent2-s", Size{ 64, 64 }, [](RenderContext& context) {
        Canvas canvas(context);
        canvas.setFillColor(Palette::white);
        canvas.setStrokeColor(Palette::black.multiplyAlpha(0.5f));
        canvas.setStrokeWidth(8);
        canvas.drawRect(Rectangle{ 10, 10, 54, 54 });
    });
    renderTest("canvas-semitransparent-f", Size{ 64, 64 }, [](RenderContext& context) {
        Canvas canvas(context);
        canvas.setFillColor(Palette::white.multiplyAlpha(0.5f));
        canvas.setStrokeColor(Palette::black);
        canvas.setStrokeWidth(8);
        canvas.drawRect(Rectangle{ 10, 10, 54, 54 });
    });
}

TEST_CASE("Canvas blur") {
#if defined BRISK_WINDOWS
    if (std::getenv("BRISK_SKIP_BLUR_TESTS")) {
        BRISK_LOG_WARN("Skip Canvas blur test due to Microsoft WARP bug.");
        return;
    }
#endif
    renderTest<true>("canvas-blur0", Size{ 320, 213 }, [](RenderContext& context) {
        Canvas canvas(context);
        auto bytes = readBytes(fs::path(PROJECT_SOURCE_DIR) / "src/testdata/16616460-rgb.png");
        REQUIRE(bytes.has_value());
        auto image = pngDecode(*bytes, ImageFormat::RGBA);
        REQUIRE(image.has_value());

        canvas.drawImage({ 0, 0, 320, 213 }, *image, Matrix{}, SamplerMode::Clamp, 0.f);
        static_cast<RenderPipeline&>(canvas.renderContext()).flush();
        canvas.drawImage({ 0, 0, 320, 213 }, *image, Matrix{}, SamplerMode::Clamp, 0.f);
        static_cast<RenderPipeline&>(canvas.renderContext()).flush();
        canvas.drawImage({ 0, 0, 320, 213 }, *image, Matrix{}, SamplerMode::Clamp, 0.f);
        static_cast<RenderPipeline&>(canvas.renderContext()).flush();
        canvas.drawImage({ 0, 0, 320, 213 }, *image, Matrix{}, SamplerMode::Clamp, 0.f);
    });
    renderTest<true>("canvas-blur1", Size{ 512, 512 }, [](RenderContext& context) {
        Canvas canvas(context);
        auto bytes = readBytes(fs::path(PROJECT_SOURCE_DIR) / "src/testdata/suprematism.png");
        REQUIRE(bytes.has_value());
        auto image = pngDecode(*bytes, ImageFormat::RGBA);
        REQUIRE(image.has_value());
        canvas.drawImage({ 0, 0, 512, 512 }, *image, Matrix{}, SamplerMode::Clamp, 1.f);
    });
    renderTest<true>("canvas-blur2", Size{ 512, 512 }, [](RenderContext& context) {
        Canvas canvas(context);
        auto bytes = readBytes(fs::path(PROJECT_SOURCE_DIR) / "src/testdata/suprematism.png");
        REQUIRE(bytes.has_value());
        auto image = pngDecode(*bytes, ImageFormat::RGBA);
        REQUIRE(image.has_value());
        canvas.drawImage({ 0, 0, 512, 512 }, *image, Matrix{}, SamplerMode::Clamp, 13.f);
    });
    renderTest<true>("canvas-blur3", Size{ 320, 213 }, [](RenderContext& context) {
        Canvas canvas(context);
        auto bytes = readBytes(fs::path(PROJECT_SOURCE_DIR) / "src/testdata/16616460-rgb.png");
        REQUIRE(bytes.has_value());
        auto image = pngDecode(*bytes, ImageFormat::RGBA);
        REQUIRE(image.has_value());
        canvas.drawImage({ 0, 0, 320, 213 }, *image, Matrix{}, SamplerMode::Clamp, 7.f);
    });
    renderTest<true>("canvas-blur4", Size{ 420, 413 }, [](RenderContext& context) {
        Canvas canvas(context);
        auto bytes = readBytes(fs::path(PROJECT_SOURCE_DIR) / "src/testdata/16616460-rgb.png");
        REQUIRE(bytes.has_value());
        auto image = pngDecode(*bytes, ImageFormat::RGBA);
        REQUIRE(image.has_value());
        canvas.drawImage({ 100, 200, 420, 413 }, *image, Matrix{}, SamplerMode::Clamp, 7.f);
    });
    renderTest<true>("canvas-blur5", Size{ 320, 213 }, [](RenderContext& context) {
        Canvas canvas(context);
        auto bytes = readBytes(fs::path(PROJECT_SOURCE_DIR) / "src/testdata/16616460-rgb.png");
        REQUIRE(bytes.has_value());
        auto image = pngDecode(*bytes, ImageFormat::RGBA);
        REQUIRE(image.has_value());
        canvas.setScissor({ 40, 60, 240, 160 });
        canvas.drawImage({ 0, 0, 320, 213 }, *image, Matrix{}, SamplerMode::Clamp, 7.f);
    });
    renderTest<true>("canvas-blur6", Size{ 320, 213 }, [](RenderContext& context) {
        Canvas canvas(context);
        auto bytes = readBytes(fs::path(PROJECT_SOURCE_DIR) / "src/testdata/16616460-rgb.png");
        REQUIRE(bytes.has_value());
        auto image = pngDecode(*bytes, ImageFormat::RGBA);
        REQUIRE(image.has_value());
        canvas.setTransform(Matrix().rotate(15, 160, 106.5f));
        canvas.drawImage({ 0, 0, 320, 213 }, *image, Matrix{}, SamplerMode::Clamp, 7.f);
    });
    renderTest<true>("canvas-blur7", Size{ 320, 213 }, [](RenderContext& context) {
        Canvas canvas(context);
        auto bytes = readBytes(fs::path(PROJECT_SOURCE_DIR) / "src/testdata/16616460-rgb.png");
        REQUIRE(bytes.has_value());
        auto image = pngDecode(*bytes, ImageFormat::RGBA);
        REQUIRE(image.has_value());
        canvas.drawImage({ 0, 0, 320, 213 }, *image, Matrix::translation(55, -15), SamplerMode::Wrap, 7.f);
    });
}

TEST_CASE("CapStyle") {
    for (CapStyle capStyle : { CapStyle::Flat, CapStyle::Square, CapStyle::Round }) {

        renderTest("canvas-capStyle-" + fmt::to_string(capStyle), Size{ 320, 160 },
                   [capStyle](RenderContext& context) {
                       PointF pt1{ 40, 80 };
                       PointF pt2{ 280, 80 };
                       Canvas canvas(context);
                       canvas.setStrokeColor(Palette::Standard::green);
                       canvas.setCapStyle(capStyle);
                       canvas.setStrokeWidth(40.f);
                       canvas.strokeLine(pt1, pt2);
                       canvas.setFillColor(Palette::black);
                       for (PointF p : { pt1, pt2 })
                           canvas.fillEllipse(p.alignedRect({ 6.f, 6.f }, { 0.5f, 0.5f }));
                       canvas.setStrokeColor(Palette::black);
                       canvas.setStrokeWidth(2.f);
                       canvas.strokeLine(pt1, pt2);
                   });
    }
}

TEST_CASE("JoinStyle") {
    for (JoinStyle joinStyle : { JoinStyle::Miter, JoinStyle::Bevel, JoinStyle::Round }) {

        renderTest("canvas-joinStyle-" + fmt::to_string(joinStyle), Size{ 320, 160 },
                   [joinStyle](RenderContext& context) {
                       PointF pt1{ 50, 40 };
                       PointF pt2{ 50, 120 };
                       PointF pt3{ 240, 120 };
                       PointF pt4{ 120, 40 };
                       Canvas canvas(context);
                       canvas.setStrokeColor(Palette::Standard::cyan);
                       canvas.setJoinStyle(joinStyle);

                       Path path;
                       path.moveTo(pt1);
                       path.lineTo(pt2);
                       path.lineTo(pt3);
                       path.lineTo(pt4);
                       canvas.strokePath(path);

                       canvas.setStrokeWidth(40.f);
                       canvas.strokePath(path);
                       canvas.setFillColor(Palette::black);
                       for (PointF p : { pt1, pt2, pt3, pt4 })
                           canvas.fillEllipse(p.alignedRect({ 6.f, 6.f }, { 0.5f, 0.5f }));
                       canvas.setStrokeColor(Palette::black);
                       canvas.setStrokeWidth(2.f);
                       canvas.strokePath(path);
                   });
    }
}

TEST_CASE("GradientType") {
    for (GradientType gradientType :
         { GradientType::Linear, GradientType::Radial, GradientType::Angular, GradientType::Reflected }) {
#ifdef BRISK_EMSCRIPTEN
         if (gradientType == GradientType::Angular) {
             SKIP("Angular gradient seam differs in the Emscripten WebGPU renderer");
             continue;
         }
#endif

        renderTest("canvas-gradientType-" + fmt::to_string(gradientType), Size{ 320, 320 },
                   [gradientType](RenderContext& context) {
                       PointF pt1{ 160, 160 };
                       PointF pt2{ 260, 260 };
                       Canvas canvas(context);
                       canvas.setFillPaint(Gradient(gradientType, pt1, pt2, Palette::Standard::yellow,
                                                    Palette::Standard::fuchsia));

                       canvas.fillRect({ 0, 0, 320, 320 });
                       canvas.setFillColor(Palette::black);
                       for (PointF p : { pt1, pt2 })
                           canvas.fillEllipse(p.alignedRect({ 6.f, 6.f }, { 0.5f, 0.5f }));
                   });
    }
}

#ifdef BRISK_WEBGPU

static void triangle(wgpu::Device device, wgpu::CommandEncoder encoder, wgpu::TextureView backBuffer,
                     float rotation = 0.f) {
    wgpu::RenderPipeline pipeline;
    wgpu::Buffer uniformBuffer;
    wgpu::BindGroupLayout bindGroupLayout;
    wgpu::BindGroup bindGroup;

    const char* shaderSource = R"Wgsl(

@group(0) @binding(0) var<uniform> rotation: f32;

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) @interpolate(linear) color: vec4f,
};

fn rotate2D(point: vec2<f32>, rotation: f32) -> vec2<f32> {
    let s = sin(rotation);
    let c = cos(rotation);
    let rotationMatrix = mat2x2<f32>(
        c, -s,
        s,  c
    );
    return rotationMatrix * point;
}

@vertex
fn vs_main(
    @builtin(vertex_index) VertexIndex : u32
    ) -> VertexOutput {
    var pos = array<vec2f, 3>(
        vec2(0.0, 1.0) * 0.75,
        vec2(-0.866, -0.5) * 0.75,
        vec2(0.866, -0.5) * 0.75
    );
    var col = array<vec3f, 3>(
        vec3(1.0, 0.0, 0.0),
        vec3(0.0, 1.0, 0.0),
        vec3(0.0, 0.0, 1.0)
    );
    var output: VertexOutput;
    output.position = vec4f(rotate2D(pos[VertexIndex], rotation), 0.0, 1.0);
    output.color    = vec4f(col[VertexIndex], 1.0);
    return output;
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4f {
    return in.color;
}

)Wgsl";

    wgpu::ShaderSourceWGSL wgslDesc{};
    wgslDesc.code = shaderSource;
    wgpu::ShaderModuleDescriptor shaderDesc{ .nextInChain = &wgslDesc };
    wgpu::ShaderModule shaderModule = device.CreateShaderModule(&shaderDesc);

    wgpu::BindGroupLayoutEntry bindEntries{
        .binding    = 0,
        .visibility = wgpu::ShaderStage::Vertex,
        .buffer =
            wgpu::BufferBindingLayout{
                .type           = wgpu::BufferBindingType::Uniform,
                .minBindingSize = sizeof(float),
            },
    };

    wgpu::BindGroupLayoutDescriptor bindGroupLayoutDesc;
    bindGroupLayoutDesc.entryCount = 1;
    bindGroupLayoutDesc.entries    = &bindEntries;
    bindGroupLayout                = device.CreateBindGroupLayout(&bindGroupLayoutDesc);

    wgpu::PipelineLayoutDescriptor pipelineLayoutDesc;
    pipelineLayoutDesc.bindGroupLayoutCount = 1;
    pipelineLayoutDesc.bindGroupLayouts     = &bindGroupLayout;

    wgpu::PipelineLayout pipelineLayout     = device.CreatePipelineLayout(&pipelineLayoutDesc);

    // Create pipeline
    wgpu::RenderPipelineDescriptor pipelineDesc{
        .layout    = pipelineLayout,
        .vertex    = { .module = shaderModule, .entryPoint = "vs_main" },
        .primitive = { .topology = wgpu::PrimitiveTopology::TriangleList, .cullMode = wgpu::CullMode::Back },
    };

    wgpu::ColorTargetState colorTarget{ .format    = wgpu::TextureFormat::BGRA8Unorm,
                                        .writeMask = wgpu::ColorWriteMask::All };

    wgpu::FragmentState fragmentState{
        .module = shaderModule, .entryPoint = "fs_main", .targetCount = 1, .targets = &colorTarget
    };
    pipelineDesc.fragment = &fragmentState;

    pipeline              = device.CreateRenderPipeline(&pipelineDesc);

    wgpu::BufferDescriptor bufferDesc;
    bufferDesc.size  = sizeof(float);
    bufferDesc.usage = wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst;
    uniformBuffer    = device.CreateBuffer(&bufferDesc);

    wgpu::BindGroupEntry bindGroupEntry{};
    bindGroupEntry.binding = 0;
    bindGroupEntry.buffer  = uniformBuffer;
    bindGroupEntry.size    = sizeof(float);

    wgpu::BindGroupDescriptor bindGroupDesc{};
    bindGroupDesc.layout     = bindGroupLayout;
    bindGroupDesc.entryCount = 1;
    bindGroupDesc.entries    = &bindGroupEntry;
    bindGroup                = device.CreateBindGroup(&bindGroupDesc);

    // Setup render pass
    wgpu::RenderPassColorAttachment colorAttachment{ .view       = backBuffer,
                                                     .loadOp     = wgpu::LoadOp::Clear,
                                                     .storeOp    = wgpu::StoreOp::Store,
                                                     .clearValue = { 0.0f, 0.0f, 0.0f, 1.0f } };

    wgpu::RenderPassDescriptor renderPassDesc{ .colorAttachmentCount = 1,
                                               .colorAttachments     = &colorAttachment };

    device.GetQueue().WriteBuffer(uniformBuffer, 0, &rotation, sizeof(rotation));

    wgpu::RenderPassEncoder renderPass = encoder.BeginRenderPass(&renderPassDesc);

    renderPass.SetPipeline(pipeline);
    renderPass.SetBindGroup(0, bindGroup);
    renderPass.Draw(3, 1);
    renderPass.End();
}

TEST_CASE("WebGPU") {
    renderTest("webgpu", Size{ 256, 256 },
               [&](RenderContext& context) {
                   Canvas canvas(context);
                   wgpu::Device device;
                   wgpu::TextureView backBuffer;
                   bool ok = webgpuFromContext(canvas.renderContext(), device, backBuffer);
                   REQUIRE(ok);
                   wgpu::CommandEncoder encoder = device.CreateCommandEncoder();
                   triangle(device, encoder, backBuffer, 0.f);
                   wgpu::CommandBuffer commands = encoder.Finish();
                   device.GetQueue().Submit(1, &commands);
               },
               false, defaultBackColor, defaultMaximumDiff, { RendererBackend::WebGpu });
}
#endif

TEST_CASE("Canvas-Performance", "[performance]") {
    for (int i = 128; i <= 2048; i *= 2) {
        renderTest<true>("canvas-border-" + std::to_string(i), Size{ i, i }, [i](RenderContext& context) {
            Canvas canvas(context);
            canvas.setFillColor(Palette::transparent);
            canvas.setStrokePaint(LinearGradient({ 0, 0 }, PointF(i, i), Palette::blue, Palette::green));
            for (int r = 0; r < 100; ++r)
                canvas.drawRect({ 0.5f, 0.5f, i - 0.5f, i - 0.5f });
        });
    }
    for (int i = 128; i <= 2048; i *= 2) {
        renderTest<true>("canvas-filled-" + std::to_string(i), Size{ i, i }, [i](RenderContext& context) {
            Canvas canvas(context);
            canvas.setFillPaint(LinearGradient({ 0, 0 }, PointF(i, i), Palette::blue, Palette::green));
            canvas.setStrokeColor(Palette::transparent);
            for (int r = 0; r < 100; ++r)
                canvas.drawRect({ 0, 0, float(i), float(i) });
        });
    }
}

TEST_CASE("Layers", "[performance]") {
    registerTestFonts();
    bool linearColorSaved = linearColor;
    linearColor           = true;
    static Size canvasSize{ 640, 320 };
    renderTest<true>(
        "layers", canvasSize,
        [](RenderContext& context) {
            Rectangle bounds{ {}, canvasSize };
            Canvas canvas(context);
            canvas.setFillColor(Palette::white);
            canvas.fillRect(bounds);
            canvas.setFillColor(Palette::blue);
            canvas.fillRect({ 50, 20, 500, 300 });
            canvas.beginLayer(canvasSize);
            canvas.setFillColor(Palette::red);
            canvas.fillEllipse(bounds.alignedRect({ 320, 320 }, { 0.f, 0.5f }).withPadding(50));
            canvas.setFillColor(Palette::yellow);
            canvas.fillEllipse(bounds.alignedRect({ 320, 320 }, { 0.5f, 0.5f }).withPadding(50));
            canvas.setFillColor(Palette::green);
            canvas.fillEllipse(bounds.alignedRect({ 320, 320 }, { 1.0f, 0.5f }).withPadding(50));
            auto layer = canvas.finishLayer();
            canvas.drawImage(bounds, layer, {}, SamplerMode::Clamp, 14.f);
            canvas.setFillColor(Palette::magenta);
            canvas.fillRect({ 300, 140, 640, 180 });
        }
#if defined BRISK_WINDOWS && defined BRISK_X32
        ,
        false, defaultBackColor, 0.099f // x86 WARP
#endif
    );
    linearColor = linearColorSaved;
}

TEST_CASE("Backlayer") {
    registerTestFonts();
#if defined BRISK_WINDOWS
    if (std::getenv("BRISK_SKIP_BLUR_TESTS")) {
        BRISK_LOG_WARN("Skip Backlayer test due to Microsoft WARP bug.");
        return;
    }
#endif
    bool linearColorSaved = linearColor;
    linearColor           = true;
    static Size canvasSize{ 640, 320 };
    renderTest<true>(
        "backlayer", canvasSize,
        [](RenderContext& context) {
            Rectangle bounds{ {}, canvasSize };
            Canvas canvas(context);
            canvas.setFillColor(Palette::white);
            canvas.fillRect(bounds);
            canvas.setFillColor(Palette::yellow);
            canvas.fillRect({ 50, 20, 500, 300 });
            canvas.setFont(Font{ "Lato", 48.f });
            canvas.setFillColor(Palette::black);
            canvas.fillText("Backlayer test\nLorem ipsum dolor sit amet,\nconsectetur adipiscing elit",
                            bounds, PointF(0.5f, 0.5f));
            auto backlayer = canvas.contentsAsImage();
            REQUIRE(backlayer.get() != nullptr);

            canvas.drawImage(bounds, backlayer, {}, SamplerMode::Clamp, 4.f);
            canvas.setFillColor(Palette::magenta.multiplyAlpha(0.5f));
            canvas.fillRect({ 300, 140, 640, 180 });
            canvas.setFillColor(Palette::black);
            canvas.fillText("Test\nTest\nTest", bounds.withPadding(40), PointF(0.f, 0.f));
        },
        true, defaultBackColor, 0.055f);
    linearColor = linearColorSaved;
}

TEST_CASE("Circles") {
    Size size{ 2000, 2000 };
    renderTest("circles", size, [](RenderContext& context) {
        Canvas canvas(context);
        canvas.setFillColor(Palette::Standard::green);
        Path path;
        PerformanceDuration rasterTime = Internal::performancePathRasterization;
        for (int r = 0; r < 120; r++)
            path.addCircle(1000, 1000, 900 - r * 7, r & 1 ? Path::CW : Path::CCW);
        canvas.setFillColor(0xbecede'ff_rgba);
        canvas.fillPath(path);
        rasterTime = Internal::performancePathRasterization - rasterTime;
        fmt::println("Path rasterization time: {} us",
                     std::chrono::duration_cast<std::chrono::microseconds>(rasterTime).count());
    });
}

constexpr std::array blendModes = {
    BlendingMode::Normal,    BlendingMode::Multiply,   BlendingMode::Screen,     BlendingMode::Overlay,
    BlendingMode::Darken,    BlendingMode::Lighten,    BlendingMode::ColorDodge, BlendingMode::ColorBurn,
    BlendingMode::HardLight, BlendingMode::SoftLight,  BlendingMode::Difference, BlendingMode::Exclusion,
    BlendingMode::Hue,       BlendingMode::Saturation, BlendingMode::Color,      BlendingMode::Luminosity,
};
constexpr std::array compModes = {
    CompositionMode::Clear,   CompositionMode::Copy,        CompositionMode::Dest,
    CompositionMode::SrcOver, CompositionMode::DestOver,    CompositionMode::SrcIn,
    CompositionMode::DestIn,  CompositionMode::SrcOut,      CompositionMode::DestOut,
    CompositionMode::SrcAtop, CompositionMode::DestAtop,    CompositionMode::Xor,
    CompositionMode::Plus,    CompositionMode::PlusLighter,
};

TEST_CASE("Composition") {
    registerTestFonts();

    Size cellSize{ 100, 100 };
    Size imageSize(25 + cellSize.width * blendModes.size(), 25 + cellSize.height * compModes.size());

    renderTest<true>("composition", imageSize, [&](RenderContext& context) {
        Canvas canvas(context);
        canvas.setSubpixelTextRendering(false);

        for (size_t y = 0; y < compModes.size(); ++y) {
            for (size_t x = 0; x < blendModes.size(); ++x) {
                Rectangle cell{ 25 + int(x * cellSize.width), 25 + int(y * cellSize.height),
                                25 + int((x + 1) * cellSize.width), 25 + int((y + 1) * cellSize.height) };
                canvas.setFillColor(Palette::Standard::green);
                canvas.fillRect(cell.withPadding(5, 5, 35, 35));
            }
        }
        auto backdrop = canvas.contentsAsImage();
        REQUIRE(backdrop.get() != nullptr);

        for (size_t y = 0; y < compModes.size(); ++y) {
            for (size_t x = 0; x < blendModes.size(); ++x) {
                Rectangle cell{ 25 + int(x * cellSize.width), 25 + int(y * cellSize.height),
                                25 + int((x + 1) * cellSize.width), 25 + int((y + 1) * cellSize.height) };

                Composition composition;
                composition.compose  = compModes[y];
                composition.blend    = blendModes[x];
                composition.backdrop = backdrop;
                canvas.setComposition(composition);
                canvas.setFillColor(ColorW(1, 1, 1, 1));
                canvas.fillRect(cell);
                canvas.setFillColor(Palette::Standard::amber);
                canvas.fillEllipse(cell.withPadding(35, 35, 5, 5));
            }
        }
        canvas.resetComposition();

        canvas.setFont(Font{ "LatoMedium", 14.f });
        canvas.setFillColor(Palette::white);
        canvas.fillRect(Rectangle{ 0, 0, imageSize.width, 25 });
        canvas.fillRect(Rectangle{ 0, 0, 25, imageSize.height });
        canvas.setFillColor(Palette::black);
        for (size_t y = 0; y < compModes.size(); ++y) {
            std::string text = fmt::to_string((int)compModes[y]);
            canvas.fillText(text, PointF(2, 25 + (y + 0.5f) * cellSize.height), { 0.f, 0.5f });
        }
        for (size_t x = 0; x < blendModes.size(); ++x) {
            std::string text = fmt::to_string((int)blendModes[x]);
            canvas.fillText(text, PointF(25 + (x + 0.5f) * cellSize.width, 2), { 0.5f, 0.f });
        }
    }, false);
}

template <bool complex = true>
static void testInvariants(RenderContext& context, function_ref<void(Canvas&)> fn) {
    Canvas canvas(context);
    {
        // Identity
        auto&& st     = canvas.saveState();
        st->transform = Matrix{};
        fn(canvas);
    }
    {
        // Translate to 128, 0
        auto&& st     = canvas.saveState();
        st->transform = Matrix{}.translate(128, 0);
        fn(canvas);
    }
    if constexpr (complex) {
        {
            // Scale by 0.5 and translate to 0, 128
            auto&& st     = canvas.saveState();
            st->transform = Matrix{}.scale(0.5f).translate(0, 128);
            fn(canvas);
        }
        {
            // Rotate by 45 degrees and translate to 128, 128
            auto&& st     = canvas.saveState();
            st->transform = Matrix{}.rotate(45.f, { 50.f, 50.f }).translate(128, 128);
            fn(canvas);
        }
    }
}

TEST_CASE("Matrix invariants") {
    registerTestFonts();
    renderTest("matrix-invariants-image", Size{ 256, 256 },
               [](RenderContext& context) {
                   Canvas canvas(context);
                   auto bytes = readBytes(fs::path(PROJECT_SOURCE_DIR) / "src/testdata/suprematism.png");
                   REQUIRE(bytes.has_value());
                   auto image = pngDecode(*bytes, ImageFormat::RGBA);
                   REQUIRE(image.has_value());

                   testInvariants(context, [&](Canvas& canvas) {
                       canvas.drawImage({ 0, 0, 100, 100 }, *image, Matrix{}, SamplerMode::Clamp, 0.f);
                   });
               },
               false, { 0.5f, 0.5f, 0.5f, 1.0f });
    renderTest("matrix-invariants-textured-rect", Size{ 256, 256 },
               [](RenderContext& context) {
                   auto bytes = readBytes(fs::path(PROJECT_SOURCE_DIR) / "src/testdata/suprematism.png");
                   REQUIRE(bytes.has_value());
                   auto image = pngDecode(*bytes, ImageFormat::RGBA);
                   REQUIRE(image.has_value());

                   testInvariants(context, [&](Canvas& canvas) {
                       Texture texture{
                           *image, Matrix::mapRect(Rectangle{ {}, (*image)->size() }, { 0, 0, 100.f, 100.f }),
                           SamplerMode::Clamp
                       };
                       Path path;
                       path.addRoundRect({ 0, 0, 100, 100 }, 20.f);
                       canvas.setFillPaint(texture);
                       canvas.fillPath(path);
                   });
               },
               false, { 0.5f, 0.5f, 0.5f, 1.0f });
    renderTest("matrix-invariants-rect", Size{ 256, 256 },
               [](RenderContext& context) {
                   testInvariants(context, [&](Canvas& canvas) {
                       Path path;
                       path.addRoundRect({ 0, 0, 100, 100 }, 20.f);
                       canvas.setFillPaint(LinearGradient{
                           { 0, 0 }, { 100, 100 }, Palette::Standard::red, Palette::Standard::indigo });
                       canvas.fillPath(path);
                   });
               },
               false, { 0.5f, 0.5f, 0.5f, 1.0f });

    renderTest("matrix-invariants-shadow", Size{ 256, 256 },
               [](RenderContext& context) {
                   testInvariants(context, [&](Canvas& canvas) {
                       canvas.setFillColor(Palette::black);
                       canvas.blurRect({ 0, 0, 100, 100 }, 10.f, 20.f);
                   });
               },
               false, { 0.5f, 0.5f, 0.5f, 1.0f });

    renderTest("matrix-invariants-text", Size{ 256, 256 },
               [](RenderContext& context) {
                   testInvariants(context, [&](Canvas& canvas) {
                       canvas.setFont(Font{ "Lato", 24.f });
                       canvas.setFillColor(Palette::black);
                       canvas.setStrokeColor(Palette::white);
                       canvas.setStrokeWidth(2.f);
                       canvas.strokeRect({ 0, 0, 100, 100 });
                       canvas.fillText("Brisk", { 0, 0, 100, 100 }, { 0.5f, 0.5f });
                   });
               },
               true, { 0.5f, 0.5f, 0.5f, 1.0f });

    renderTest("matrix-invariants-emoji", Size{ 256, 256 },
               [](RenderContext& context) {
                   testInvariants(context, [&](Canvas& canvas) {
                       canvas.setFont(Font{ "Noto Emoji", 48.f });
                       canvas.setFillColor(Palette::black);
                       canvas.setStrokeColor(Palette::white);
                       canvas.setStrokeWidth(2.f);
                       canvas.strokeRect({ 0, 0, 100, 100 });
                       canvas.fillText("✅", { 0, 0, 100, 100 }, { 0.5f, 0.5f });
                   });
               },
               false, { 0.5f, 0.5f, 0.5f, 1.0f });
}

TEST_CASE("Text subpixel alignment") {
    registerTestFonts();

    renderTest("text-subpixel-alignment", Size{ 256, 440 }, [](RenderContext& context) {
        Canvas canvas(context);
        canvas.setFillColor(Palette::white);
        canvas.fillRect({ 0, 0, 256, 440 });
        canvas.setFont(Font{ "Lato", 20.f });
        canvas.setFillColor(Palette::black);
        for (int i = 0; i <= 20; ++i) {
            canvas.setSubpixelTextRendering(true);
            canvas.fillText(".+|abc", { i * 0.05f, i * 20.f }, { 0.f, 0.f });
            canvas.setSubpixelTextRendering(false);
            canvas.fillText(".+|abc", { i * 0.05f + 128.f, i * 20.f }, { 0.f, 0.f });
        }
    }, true);
}

TEST_CASE("Text rendering under transforms", "[gpu][visual]") {
    registerTestFonts();

    renderTest("text-transforms", Size{ 520, 360 }, [](RenderContext& context) {
        Canvas canvas(context);
        canvas.setFillColor(Color(245, 247, 250));
        canvas.fillRect({ 0, 0, 520, 360 });
        canvas.setFont(Font{ "Lato", 32.f });

        canvas.setFillColor(Palette::black);
        canvas.fillText("translation", { 24, 40 });

        canvas.setTransform(Matrix{}.scale(1.35f, 0.85f).translate(32.f, 112.f));
        canvas.setFillPaint(LinearGradient{ { 0, 0 }, { 150, 0 }, Palette::blue, Palette::red });
        canvas.fillText("scale + gradient", { 0, 0 });

        canvas.setTransform(Matrix{}.rotate(-18.f, 330.f, 205.f));
        canvas.setFillColor(Palette::Standard::indigo);
        canvas.fillText("rotated text", { 260, 205 });

        canvas.setTransform(Matrix{}.skew(0.28f, -0.12f).translate(58.f, 300.f));
        canvas.setFillColor(Palette::Standard::green);
        canvas.fillText("sheared text", { 0, 0 });
    }, false);
}

} // namespace Brisk
