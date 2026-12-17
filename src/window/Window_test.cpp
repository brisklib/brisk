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

#include <brisk/window/Window.hpp>

#include "../core/Catch2Utils.hpp"
#include "PlatformWindow.hpp"

using namespace Brisk;

class TestWindow final : public Window {
public:
    TestWindow() {}

protected:
    double m_time = currentTime() + 1.0;

    void paint(RenderContext& context, bool fullRepaint) override {
        if (currentTime() > m_time) {
            close();
        }
    }
};

#if defined(BRISK_INTERACTIVE_TESTS) || defined(BRISK_EMSCRIPTEN)
class CloseOnResizeWindow final : public Window {
public:
    void notifyScaleChange() {
        const Size size = getSize();
        m_platformWindow->m_windowSize = { size.width + 1, size.height + 1 };
        m_platformWindow->m_framebufferSize = m_platformWindow->m_windowSize;
        m_platformWindow->contentScaleChanged(contentScale() + 1.f, contentScale() + 1.f);
    }

    bool wasResized = false;
    bool closeOnResize = false;

protected:
    void onWindowResized(Size, Size) override {
        wasResized = true;
        if (closeOnResize)
            close();
    }
};

TEST_CASE("Closing during a content scale resize stops scale notification") {
    WindowApplication app;
    auto window = rcnew CloseOnResizeWindow{};
    app.addWindow(window);
    app.start();
    window->wasResized = false;
    window->closeOnResize = true;
    const float previousScale = window->contentScale();
    window->notifyScaleChange();
    REQUIRE(window->wasResized);
    REQUIRE_FALSE(window->getHandle());
    REQUIRE(window->contentScale() == previousScale);
    app.stop();
}

TEST_CASE("Repeated keys remain pressed until release") {
    WindowApplication app;
    Rc<TestWindow> window = rcnew TestWindow{};
    PlatformWindow platform(window.get(), Size{ 200, 100 },
                            Point{ PlatformWindow::dontCare, PlatformWindow::dontCare }, WindowStyle::Normal,
                            {});
    std::ignore = platform.keyEvent(KeyCode::A, 0, KeyAction::Press, KeyModifiers::None);
    std::ignore = platform.keyEvent(KeyCode::A, 0, KeyAction::Repeat, KeyModifiers::None);
    REQUIRE(platform.m_keyState[+KeyCode::A]);
    std::ignore = platform.keyEvent(KeyCode::A, 0, KeyAction::Release, KeyModifiers::None);
    REQUIRE_FALSE(platform.m_keyState[+KeyCode::A]);
}
#endif

#ifdef BRISK_INTERACTIVE_TESTS
TEST_CASE("Capturing an idle window creates a painted frame") {
    class CaptureWindow final : public Window {
    public:
        int paintCount = 0;

    protected:
        bool update() override { return false; }
        void paint(RenderContext&, bool) override { ++paintCount; }
    };

    WindowApplication app;
    auto window = rcnew CaptureWindow{};
    window->setForceRenderEveryFrame(false);
    window->setBufferedRendering(false);
    app.addWindow(window);
    app.start();
    bool captured = false;
    window->captureFrame([&](Rc<Image> image) { captured = bool(image); });
    app.cycle(ProcessEventsMode::CheckOnly);
    REQUIRE(captured);
    REQUIRE(window->paintCount == 1);
    app.stop();
}

TEST_CASE("Window tests") {
    WindowApplication app;
    Rc<TestWindow> w1 = rcnew TestWindow{};

    w1->setSize({ 1000, 100 });
    w1->setStyle(WindowStyle::Undecorated);
    w1->setPosition({ 300, 300 });

    app.addWindow(w1);
    std::ignore = app.run();
}
#endif
