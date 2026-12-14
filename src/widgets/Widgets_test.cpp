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
#include <random>

#include <catch2/catch_all.hpp>

#include <brisk/graphics/Offscreen.hpp>
#include <brisk/graphics/Palette.hpp>
#include <brisk/gui/Icons.hpp>
#include <brisk/widgets/Widgets.hpp>

#include "../graphics/VisualTests.hpp"

namespace Brisk {

TEST_CASE("Text") {
    auto w = rcnew Text{
        text = "Initialize",
    };

    CHECK(w->text.get() == "Initialize");
}

class Row : public Widget {
    BRISK_DYNAMIC_CLASS(Row, Widget)
public:
    template <WidgetArgument... Args>
    Row(const Args&... args)
        : Widget{
              Arg::layout    = Layout::Horizontal,
              Arg::gapColumn = 8_apx,
              args...,
          } {}
};

class Container : public Widget {
    BRISK_DYNAMIC_CLASS(Container, Widget)
public:
    template <WidgetArgument... Args>
    Container(const Args&... args)
        : Widget{
              Arg::stylesheet = Graphene::stylesheet(),
              Graphene::darkColors(),
              Arg::justifyContent = Justify::Center,
              Arg::alignItems     = Align::Center,
              args...,
          } {}
};

static Size defaultSize{ 360, 120 };
static float defaultPixelRatio = 2.f;

static void widgetTest(const std::string& name, Rc<Widget> widget, std::initializer_list<Event> events = {},
                       Size size = defaultSize, float pixelRatio = defaultPixelRatio,
                       ColorW winColor = 0x131419_rgb) {
    InputQueue input;
    WidgetTree tree(&input);
    tree.disableTransitions();
    Brisk::pixelRatio() = pixelRatio;
    tree.setViewportRectangle({ Point{}, size });
    tree.setRoot(rcnew Container{
        windowColor = winColor,
        std::move(widget),
    });
    tree.rescale();
    for (const Event& e : events) {
        bool handled = input.processEvent(e);
        if (e.type() != EventType::MouseMoved) {
            REQUIRE(handled); // Ensure non-move events are handled
        }
    }
    tree.update();
    renderTest(name, tree.viewportRectangle().size(), [&](RenderContext& context) {
        Canvas canvas(context);
        tree.paint(canvas, Palette::black, true);
    });
}

static Event mouseMove(PointF pt) {
    EventMouseMoved event;
    event.point = pt;
    return event;
}

static Event mousePress(PointF pt) {
    EventMouseButtonPressed event;
    event.button    = MouseButton::Left;
    event.downPoint = event.point = pt;
    return event;
}

static Event mouseRelease(PointF pt) {
    EventMouseButtonReleased event;
    event.button = MouseButton::Left;
    event.point  = pt;
    return event;
}

TEST_CASE("Widget Text") {
    widgetTest("widget-text", rcnew Text{ "Text" });
}

TEST_CASE("Widget Text wrapped") {
    widgetTest("widget-text-wrapped",
               rcnew Text{
                   "A long piece of text that must wrap across several lines",
                   wordWrap        = true,
                   maxWidth        = 220_dpx,
                   backgroundColor = Palette::Standard::indigo.multiplyAlpha(0.1f),
               },
               {}, { 240, 200 });
}

TEST_CASE("Widget Text aligned and rotated") {
    widgetTest("widget-text-rotated",
               rcnew Text{ "Rotated", rotation = Rotation::Rotate90, textAlign = TextAlign::Center,
                           textVerticalAlign = TextAlign::Center },
               {}, { 160, 240 });
}

TEST_CASE("TextEditor RTL hit testing follows aligned layout coordinates") {
    static bool fontRegistered = false;
    if (!fontRegistered) {
        REQUIRE(fonts.has_value());
        REQUIRE(fonts
                    ->addFontFromFile(fs::path(PROJECT_SOURCE_DIR) / "resources" / "fonts" /
                                          "GoNotoKurrent-Regular.ttf",
                                      "WidgetRTLTest")
                    .has_value());
        fontRegistered = true;
    }

    const std::string arabicText          = utf32ToUtf8(U"\u0627\u0644\u0639\u0631\u0628\u064a\u0629");
    const size_t arabicCharacterCount = utf8ToUtf32(arabicText).size();
    auto editor = rcnew TextEditor{
        text           = arabicText,
        fontFamily     = "WidgetRTLTest",
        fontSize       = 24_dpx,
        minDimensions  = { 240_dpx, 60_dpx },
        maxDimensions  = { 240_dpx, 60_dpx },
        textAlign      = TextAlign::Start,
    };

    InputQueue input;
    WidgetTree tree(&input);
    tree.setViewportRectangle({ Point{}, Size{ 320, 100 } });
    tree.setRoot(rcnew Container{ editor });
    tree.rescale();
    tree.update();

    const Rectangle client = editor->clientRect();
    const float y           = static_cast<float>(client.center().y);
    CHECK(editor->caretToOffset({ static_cast<float>(client.x2) - 1.f, y }) == 0);
    CHECK(editor->caretToOffset({ static_cast<float>(client.x1) + 1.f, y }) == arabicCharacterCount);
}

TEST_CASE("Widget Text autosize and empty") {
    widgetTest("widget-text-autosize",
               rcnew Text{
                   "Autosized",
                   textAutoSize  = TextAutoSize::FitSize,
                   minDimensions = { 240_dpx, 80_dpx },
                   maxDimensions = { 240_dpx, 80_dpx },
               },
               {}, { 240, 80 });
    widgetTest("widget-text-empty", rcnew Text{ "", wordWrap = true });
}

TEST_CASE("Widget Button") {
    widgetTest("widget-button", rcnew Button{ rcnew Text{ "Button" } });
}

TEST_CASE("Widget Button Hovered") {
    widgetTest("widget-button-hovered", rcnew Button{ rcnew Text{ "Button" } }, { mouseMove({ 180, 60 }) });
}

TEST_CASE("Widget Button Pressed") {
    widgetTest("widget-button-pressed", rcnew Button{ rcnew Text{ "Button" } }, { mousePress({ 180, 60 }) });
}

TEST_CASE("Widget Button Disabled") {
    widgetTest("widget-button-disabled", rcnew Button{ rcnew Text{ "Button" }, enabled = false });
}

TEST_CASE("Widget ToggleButton") {
    widgetTest("widget-togglebutton", rcnew Row{ rcnew ToggleButton{ rcnew Text{ "On" }, value = true },
                                                 rcnew ToggleButton{ rcnew Text{ "Off" }, value = false } });
}

TEST_CASE("Widget CheckBox") {
    widgetTest("widget-checkbox", rcnew Row{ rcnew CheckBox{ rcnew Text{ "On" }, value = true },
                                             rcnew CheckBox{ rcnew Text{ "Off" }, value = false } });
}

TEST_CASE("Widget Switch") {
    widgetTest("widget-switch", rcnew Row{ rcnew Switch{ rcnew Text{ "On" }, value = true },
                                           rcnew Switch{ rcnew Text{ "Off" }, value = false } });
}

TEST_CASE("Widget RadioButton") {
    widgetTest("widget-radiobutton", rcnew Row{ rcnew RadioButton{ rcnew Text{ "On" }, value = true },
                                                rcnew RadioButton{ rcnew Text{ "Off" }, value = false } });
}

TEST_CASE("Widget Button with color") {
    widgetTest("widget-button-color", rcnew Button{ rcnew Text{ "Button with color applied" },
                                                    Graphene::mainColor = Palette::Standard::amber });
}

TEST_CASE("Widget Button with icon") {
    widgetTest("widget-button-icon", rcnew Button{
                                         rcnew Text{ "Button with icon " ICON_calendar_1 },
                                     });
}

TEST_CASE("Widget Button with emoji") {
    widgetTest("widget-button-emoji", rcnew Button{
                                          rcnew Text{ "Button with emoji 🏆" },
                                      });
}

TEST_CASE("Widget Button with SVG") {
    widgetTest("widget-button-svg",
               rcnew Button{ rcnew SvgImageView{
                   R"SVG(<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128">
    <path d="M106.809 115a13.346 13.346 0 0 1 0-18.356h-80.9a4.71 4.71 0 0 0-4.71 4.71v8.936a4.71 4.71 0 0
    0 4.71 4.71z" fill="#dbedff"/><path fill="#f87c68" d="M42.943
    105.82v15.873l-5.12-5.12-5.12 5.12V105.82h10.24z"/> <path d="M25.906 6.307a4.71 4.71 0 0
    0-4.71 4.71v90.335a4.71 4.71 0 0 1 4.71-4.71h80.9V6.307z" fill="#64d465"/><path
    d="M32.7 6.31v90.33h-6.8a4.712 4.712 0 0 0-4.71 4.71V11.02a4.712 4.712 0 0 1 4.71-4.71z"
    fill="#40c140"/> <path fill="#dbedff" d="M50.454 24.058h38.604v20.653H50.454z"/><path d="M103.15
    105.82a11 11 0 0 0 .13 1.75H32.7a1.75 1.75 0 0 1 0-3.5h70.58a11 11 0 0 0-.13 1.75z"
    fill="#b5dcff"/></svg>)SVG",
                   dimensions = { 24, 24 },
               } });
}

TEST_CASE("Widget ComboBox Text") {
    widgetTest("widget-combobox",
               rcnew ComboBox{
                   value     = 2,
                   alignSelf = Align::FlexStart,
                   marginTop = 12_apx,
                   rcnew Menu{
                       visible = true,
                       rcnew Text{ "Avocado" },
                       rcnew Text{ "Blueberry" },
                       rcnew Text{ "Cherry" },
                       rcnew Text{ "Dragon Fruit" },
                   },
               },
               {}, { 360, 360 });
}

TEST_CASE("Widget ComboBox Color") {
    widgetTest("widget-combobox-color",
               rcnew ComboBox{
                   value     = 1,
                   alignSelf = Align::FlexStart,
                   marginTop = 12_apx,
                   rcnew Menu{
                       visible = true,
                       rcnew ColorView{ Palette::Standard::red },
                       rcnew ColorView{ Palette::Standard::green },
                       rcnew ColorView{ Palette::Standard::blue },
                       rcnew ColorView{ Palette::Standard::yellow },
                   },
               },
               {}, { 360, 360 });
}

TEST_CASE("Widget ComboBox Gradient") {
    widgetTest("widget-combobox-gradient",
               rcnew ComboBox{
                   alignSelf = Align::FlexStart,
                   marginTop = 12_apx,
                   rcnew Menu{
                       visible  = true,
                       minWidth = 4.8_em,
                       rcnew GradientView{ ColorStopArray{
                           { 0.f, Palette::white },
                           { 1.f, Palette::black },
                       } },
                       rcnew GradientView{ ColorStopArray{
                           { 0.f, Palette::white },
                           { 0.5f, Palette::blue },
                           { 1.f, Palette::black },
                       } },
                       rcnew GradientView{ ColorStopArray{
                           { 0.f, Palette::black },
                           { 0.33f, Palette::red },
                           { 0.67f, Palette::yellow },
                           { 1.f, Palette::white },
                       } },
                   },
               },
               {}, { 360, 360 });
}

TEST_CASE("Widget Knob") {
    widgetTest("widget-knob", rcnew Knob{ value = 0.5f, minimum = 0, maximum = 1 });
}

TEST_CASE("Widget Slider") {
    widgetTest("widget-slider", rcnew Slider{ width = 160_apx, value = 50, minimum = 0, maximum = 100 });
}

namespace {

class GeometryTestSlider : public Slider {
public:
    using Slider::Slider;
    using Widget::setRect;
};

class GeometryTestKnob : public Knob {
public:
    using Knob::Knob;
    using Widget::setRect;
};

} // namespace

TEST_CASE("Slider track and thumb geometry", "[widget-geometry]") {
    const bool horizontal = GENERATE(true, false);
    const float scale = GENERATE(1.f, 2.f);
    const double normalized = GENERATE(0., 0.25, 0.5, 0.75, 1.);
    CAPTURE(horizontal, scale, normalized);
    const float oldScale = Brisk::pixelRatio();
    SCOPE_EXIT { Brisk::pixelRatio() = oldScale; };
    Brisk::pixelRatio() = scale;

    auto slider = rcnew GeometryTestSlider{ minimum = 0, maximum = 100 };
    slider->setRect(horizontal ? Rectangle{ 20, 40, 340, 80 } : Rectangle{ 40, 20, 80, 340 });
    slider->normalizedValue = normalized;
    CHECK(double(slider->normalizedValue) == Catch::Approx(normalized));
    CHECK(slider->orientation() == (horizontal ? Orientation::Horizontal : Orientation::Vertical));

    const Rectangle track = slider->trackRect();
    const int thickness = int(4.f * scale);
    CHECK(track.x1 == (horizontal ? 20 : 60 - thickness / 2));
    CHECK(track.y1 == (horizontal ? 60 - thickness / 2 : 20));
    CHECK(track.x2 == (horizontal ? 340 : 60 + thickness / 2));
    CHECK(track.y2 == (horizontal ? 60 + thickness / 2 : 340));

    const float diameter = 15.f * scale;
    const float along = 20.f + (320.f - diameter) * float(horizontal ? normalized : 1. - normalized);
    const float across = 40.f + (40.f - diameter) * 0.5f;
    const RectangleF thumb = slider->thumbRect();
    CHECK(thumb.x1 == Catch::Approx(horizontal ? along : across));
    CHECK(thumb.y1 == Catch::Approx(horizontal ? across : along));
    CHECK(thumb.x2 == Catch::Approx((horizontal ? along : across) + diameter));
    CHECK(thumb.y2 == Catch::Approx((horizontal ? across : along) + diameter));
}

TEST_CASE("Slider painter draws the thumb at the value", "[widget-geometry][gpu]") {
    const double normalized = GENERATE(0., 0.5, 1.);
    CAPTURE(normalized);
    const float oldScale = Brisk::pixelRatio();
    SCOPE_EXIT { Brisk::pixelRatio() = oldScale; };
    Brisk::pixelRatio() = 1.f;

    auto slider = rcnew GeometryTestSlider{ minimum = 0, maximum = 1, borderColor = Palette::white,
                                            backgroundColor = Palette::transparent };
    slider->setRect({ 10, 30, 110, 50 });
    slider->normalizedValue = normalized;

    OffscreenCanvas offscreen({ 120, 80 }, 1.f);
    REQUIRE(offscreen.beginPaint());
    sliderPainter(offscreen.canvas(), *slider);
    Rc<Image> image = offscreen.endPaint();
    REQUIRE(image);
    auto pixels = image->mapRead<ImageFormat::Unknown_U8Gamma>();
    REQUIRE(pixels.components() == 4);
    const int x = int(10.f + 85.f * float(normalized) + 7.5f);
    CHECK(pixels.line(35)[x * 4 + 3] > 200);
    const int otherX = normalized == 0. ? 102 : 17;
    CHECK(pixels.line(35)[otherX * 4 + 3] == 0);
}

TEST_CASE("Knob geometry from the widget rectangle", "[widget-geometry]") {
    const int shape = GENERATE(0, 1, 2, 3);
    CAPTURE(shape);
    const Rectangle rectangles[] = {
        { 12, 12, 92, 92 }, { 10, 20, 110, 80 }, { 10, 20, 70, 120 }, { 10, 20, 111, 81 },
    };
    const PointF centers[] = { { 52.f, 52.f }, { 60.f, 50.f }, { 40.f, 70.f }, { 61.f, 51.f } };
    const float radii[] = { 40.f, 30.f, 30.f, 30.5f };
    const RectangleF outerArcs[] = {
        { 12.f, 12.f, 92.f, 92.f }, { 30.f, 20.f, 90.f, 80.f },
        { 10.f, 40.f, 70.f, 100.f }, { 30.5f, 20.5f, 91.5f, 81.5f },
    };
    const RectangleF innerArcs[] = {
        { 28.f, 28.f, 76.f, 76.f }, { 42.f, 32.f, 78.f, 68.f },
        { 22.f, 52.f, 58.f, 88.f }, { 43.f, 33.f, 79.f, 69.f },
    };
    auto knob = rcnew GeometryTestKnob{};
    knob->setRect(rectangles[shape]);
    const RectangleF rect = knob->rect();
    const PointF unrounded = rect.center();
    CHECK(unrounded.x == (rectangles[shape].x1 + rectangles[shape].x2) * 0.5f);
    CHECK(unrounded.y == (rectangles[shape].y1 + rectangles[shape].y2) * 0.5f);
    const PointF center = unrounded.round();
    const float radius = rect.shortestSide() * 0.5f;
    CHECK(center.x == centers[shape].x);
    CHECK(center.y == centers[shape].y);
    CHECK(radius == radii[shape]);
    const RectangleF outer = center.alignedRect(Size(radius * 2), PointF(0.5f, 0.5f));
    const RectangleF inner = center.alignedRect(Size(radius * 2 * 0.6f), PointF(0.5f, 0.5f));
    CHECK(outer.x1 == outerArcs[shape].x1);
    CHECK(outer.y1 == outerArcs[shape].y1);
    CHECK(outer.x2 == outerArcs[shape].x2);
    CHECK(outer.y2 == outerArcs[shape].y2);
    CHECK(inner.x1 == innerArcs[shape].x1);
    CHECK(inner.y1 == innerArcs[shape].y1);
    CHECK(inner.x2 == innerArcs[shape].x2);
    CHECK(inner.y2 == innerArcs[shape].y2);
}

TEST_CASE("Knob painter draws its ring and selected arc", "[widget-geometry][gpu]") {
    const double normalized = GENERATE(0., 0.5, 1.);
    CAPTURE(normalized);
    const float oldScale = Brisk::pixelRatio();
    SCOPE_EXIT { Brisk::pixelRatio() = oldScale; };
    Brisk::pixelRatio() = 1.f;

    auto knob = rcnew GeometryTestKnob{ minimum = 0, maximum = 1, borderColor = Palette::white };
    knob->setRect({ 12, 12, 92, 92 });
    knob->normalizedValue = normalized;
    CHECK(double(knob->normalizedValue) == Catch::Approx(normalized));

    OffscreenCanvas offscreen({ 104, 104 }, 1.f);
    REQUIRE(offscreen.beginPaint());
    knobPainter(offscreen.canvas(), *knob);
    Rc<Image> image = offscreen.endPaint();
    REQUIRE(image);
    auto pixels = image->mapRead<ImageFormat::Unknown_U8Gamma>();
    REQUIRE(pixels.components() == 4);
    const auto left = pixels.line(52)[20 * 4 + 3];
    const auto right = pixels.line(52)[84 * 4 + 3];
    CHECK(pixels.line(52)[52 * 4 + 3] == 0);
    CHECK(left > 50);
    CHECK(right > 50);
    if (normalized == 0.) {
        CHECK(left < 150);
        CHECK(right < 150);
    } else {
        CHECK(left > 200);
        if (normalized == 0.5)
            CHECK(right < 150);
        else
            CHECK(right > 200);
    }
}

TEST_CASE("Widget Shadow") {
    widgetTest("widget-shadow1",
               rcnew Widget{ dimensions = { 240, 240 }, shadowSize = 8.f, shadowColor = Palette::black,
                             backgroundColor = Palette::white },
               {}, { 320, 320 }, 1, Palette::white);
    widgetTest("widget-shadow2",
               rcnew Widget{ dimensions = { 240, 240 }, shadowSize = 8.f, shadowOffset = { 2.f, 2.f },
                             shadowColor = Palette::black, backgroundColor = Palette::white },
               {}, { 320, 320 }, 1, Palette::white);
    widgetTest("widget-shadow3",
               rcnew Widget{ dimensions = { 240, 240 }, borderRadius = 10, shadowSize = 16.f,
                             shadowSpread = 10, shadowColor = Palette::black,
                             backgroundColor = Palette::white },
               {}, { 320, 320 }, 1, Palette::white);
}

using namespace std::literals::chrono_literals;

struct WidgetAnimation {
    Rc<WebpAnimationEncoder> anim;
    InputQueue input;
    WidgetTree tree{ &input };
    OffscreenCanvas offscreen;
    Rc<Image> pendingFrame;
    std::chrono::milliseconds pendingFrameDuration{};
    int pixelScale;
    int fps;

    WidgetAnimation(Size size, bool transitions = true, int pixelScale = 3, int fps = 30)
        : pixelScale(pixelScale), fps(fps) {
        auto animation = WebpAnimationEncoder::create(std::nullopt, true);
        REQUIRE(animation.has_value());
        anim      = *animation;
        offscreen = OffscreenCanvas(size * pixelScale, pixelScale, { .subPixelText = false });

        if (!transitions)
            tree.disableTransitions();
        tree.disableRealtimeMode();
        Brisk::pixelRatio() = pixelScale;
        tree.setViewportRectangle({ Point{}, size * pixelScale });
    }

    void frames(std::chrono::milliseconds time) {
        frames(std::max(int64_t(1), int64_t(time.count() * fps / 1000)));
    }

    void frames(int numFrames = 1) {
        std::chrono::milliseconds dur = std::chrono::milliseconds(1000 / fps);
        for (int i = 0; i < numFrames; ++i) {
            tree.update();
            if (!pendingFrame || !tree.paintRect().empty()) {
                flush();
                REQUIRE(offscreen.beginPaint());
                tree.paint(offscreen.canvas(), Palette::transparent, true);
                pendingFrame = offscreen.endPaint();
            }
            pendingFrameDuration += dur;
            *bindings->modify(frameStartTime) += 1.0 / fps;
        }
    }

    void flush() {
        if (pendingFrame) {
            REQUIRE(anim->addFrame(std::move(pendingFrame), pendingFrameDuration));
            pendingFrame         = {};
            pendingFrameDuration = {};
        }
    }

    void save(std::string_view name) {
        flush();
        fs::path targetPath = fs::path(PROJECT_BINARY_DIR "/visualTest/") / name;
        fs::create_directories(targetPath.parent_path());
        auto encoded = anim->encode();
        REQUIRE(encoded.has_value());
        REQUIRE(writeBytes(targetPath, *encoded).has_value());
    }
};

TEST_CASE("Switch animation") {
    WidgetAnimation animation({ 180, 60 }, true);

    bool val = false;
    BindingRegistration val_r(&val, nullptr);
    animation.tree.setRoot(rcnew Container{
        rcnew Row{ rcnew Switch{ rcnew Text{ "Switch" }, value = Value{ &val } } },
    });
    animation.frames();

    val = true;
    bindings->notify(&val);

    animation.frames(1000ms);

    val = false;
    bindings->notify(&val);

    animation.frames(1000ms);
    animation.save("animation/switch.webp");
}

TEST_CASE("CheckBox animation") {
    WidgetAnimation animation({ 180, 60 }, true);

    bool val = false;
    BindingRegistration val_r(&val, nullptr);
    animation.tree.setRoot(rcnew Container{
        rcnew Row{ rcnew CheckBox{ rcnew Text{ "CheckBox" }, value = Value{ &val } } },
    });
    animation.frames();

    val = true;
    bindings->notify(&val);

    animation.frames(1000ms);

    val = false;
    bindings->notify(&val);

    animation.frames(1000ms);
    animation.save("animation/checkbox.webp");
}

TEST_CASE("ToggleButton animation") {
    WidgetAnimation animation({ 180, 60 }, true);

    bool val = false;
    BindingRegistration val_r(&val, nullptr);
    animation.tree.setRoot(rcnew Container{
        rcnew Row{ rcnew ToggleButton{ rcnew Text{ "ToggleButton" }, value = Value{ &val } } },
    });
    animation.frames();

    val = true;
    bindings->notify(&val);

    animation.frames(1000ms);

    val = false;
    bindings->notify(&val);

    animation.frames(1000ms);
    animation.save("animation/togglebutton.webp");
}

TEST_CASE("Slider animation") {
    WidgetAnimation animation({ 180, 60 }, true);

    float val = 0;
    BindingRegistration val_r(&val, nullptr);
    animation.tree.setRoot(rcnew Container{
        rcnew Row{ rcnew Slider{ width = 80_apx, value = Value{ &val }, minimum = -1, maximum = 1 } },
    });

    for (float x = 0.f; x < 2 * std::numbers::pi; x += 0.1f) {
        val = std::sin(x);
        bindings->notify(&val);
        animation.frames(1);
    }
    animation.save("animation/slider.webp");
}

TEST_CASE("Button states animation") {
    WidgetAnimation animation({ 180, 60 }, true);

    float val = 0;
    BindingRegistration val_r(&val, nullptr);
    Rc<Button> btn;
    animation.tree.setRoot(rcnew Container{
        rcnew Row{ rcnew Button{ storeWidget(&btn), "Button"_Text } },
    });

    std::ignore = animation.input.processEvent(mouseMove(btn->rect().center()));
    dynamicPointerCast<Text>(btn->widgets().front())->text = "Hover";

    animation.frames(1250ms);

    REQUIRE(animation.input.processEvent(mousePress(btn->rect().center())));
    dynamicPointerCast<Text>(btn->widgets().front())->text = "Pressed";

    animation.frames(1250ms);

    REQUIRE(animation.input.processEvent(mouseRelease(btn->rect().center())));
    dynamicPointerCast<Text>(btn->widgets().front())->text = "Hover";

    animation.frames(1250ms);

    std::ignore                                            = animation.input.processEvent(mouseMove({}));
    dynamicPointerCast<Text>(btn->widgets().front())->text = "Normal";

    animation.frames(1250ms);

    animation.save("animation/button-states.webp");
}

TEST_CASE("Text wordWrap animation") {
    WidgetAnimation animation({ 288, 192 }, true);

    const auto registered =
        fonts->addFontFromFile(PROJECT_SOURCE_DIR "/resources/fonts/GoNotoKurrent-Regular.ttf", "Noto");
    REQUIRE(registered.has_value());

    float val;
    BindingRegistration val_r(&val, nullptr);
    animation.tree.setRoot(rcnew Container{
        alignItems       = Align::Stretch,
        layout           = Layout::Vertical,
        fontFamily       = "Noto",
        contentOverflowX = ContentOverflow::Allow,
        gapRow           = 4_apx,
        padding          = 4_apx,
        rcnew HLayout{
            gapColumn = 4_apx,
            flexGrow  = 1,
            flexBasis = 0,
            rcnew Text{
                "Hello, universe. This is an example of text.",
                wordWrap        = true,
                width           = Value{ &val },
                backgroundColor = 0xFFFFFF'20_rgba,
            },
            rcnew Text{
                "مرحباً يا كون. هذا مثال للنص.",
                textAlign       = TextAlign::End,
                wordWrap        = true,
                flexBasis       = 0,
                flexGrow        = 1,
                backgroundColor = 0xFFFFFF'20_rgba,
            },
        },
        rcnew HLayout{
            gapColumn = 4_apx,
            flexGrow  = 1,
            flexBasis = 0,
            rcnew Text{
                "שלום, יקום. זהו דוגמה לטקסט.",
                textAlign       = TextAlign::End,
                wordWrap        = true,
                width           = Value{ &val },
                backgroundColor = 0xFFFFFF'20_rgba,
            },
            rcnew Text{
                "你好，宇宙。这是一个文本示例。",
                wordWrap        = true,
                flexBasis       = 0,
                flexGrow        = 1,
                backgroundColor = 0xFFFFFF'20_rgba,
            },
        },
    });

    for (int i = 0; i < 80; ++i) {
        val = 144 - 8 + std::sin(i / 40. * std::numbers::pi) * 70.f;
        bindings->notify(&val);
        animation.frames(2);
    }

    animation.save("animation/textwrap.webp");
}

TEST_CASE("TextEditor animation") {
    WidgetAnimation animation({ 180, 60 }, true);

    std::string val;
    BindingRegistration val_r(&val, nullptr);
    animation.tree.setRoot(rcnew Container{
        rcnew Row{
            padding = 4_apx,
            rcnew TextEditor{ text = Value{ &val }, flexGrow = 1, fontSize = 125_perc, autofocus = true },
            flexGrow = 1 },
    });

    std::u32string text = U"Hello, Brisk! 🚀🎨📝 fi Áñ";

    std::mt19937 rnd(123);
    std::uniform_int_distribution<> uniform(75, 150);
    for (char32_t ch : text) {
        REQUIRE(animation.input.processEvent(EventCharacterTyped{ .character = ch }));
        int32_t delay = uniform(rnd);
        animation.frames(delay * 1ms);
    }
    animation.frames(800ms);
    for (char32_t ch : text) {
        REQUIRE(animation.input.processEvent(EventKeyPressed{ EventKey{ {}, KeyCode::Left } }));
        animation.frames(40ms);
    }
    animation.frames(600ms);
    REQUIRE(animation.input.processEvent(
        EventKeyPressed{ EventKey{ EventInput{ {}, KeyModifiers::ControlOrCommand }, KeyCode::A } }));

    animation.frames(600ms);
    REQUIRE(animation.input.processEvent(EventKeyPressed{ EventKey{ {}, KeyCode::Del } }));
    animation.frames(600ms);

    animation.save("animation/texteditor.webp");
}
} // namespace Brisk
