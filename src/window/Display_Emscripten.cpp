/*
 * Brisk
 * Copyright (C) 2025 Brisk Developers
 * Licensed under GPL-2.0+ or a commercial license. See LICENSE.txt.
 */
#include <mutex>

#include <emscripten.h>
#include <emscripten/html5.h>

#include <brisk/window/Display.hpp>

namespace Brisk {
namespace {
EM_JS(int, browserScreenWidth, (), { return window.screen.width; });
EM_JS(int, browserScreenHeight, (), { return window.screen.height; });
EM_JS(int, browserWorkWidth, (), { return window.screen.availWidth; });
EM_JS(int, browserWorkHeight, (), { return window.screen.availHeight; });

class BrowserDisplay final : public Display {
public:
    void update() {
        std::lock_guard lock(m_mutex);
        m_size  = { browserScreenWidth(), browserScreenHeight() };
        m_work  = { browserWorkWidth(), browserWorkHeight() };
        m_scale = static_cast<float>(emscripten_get_device_pixel_ratio());
        if (!(m_scale > 0))
            m_scale = 1.f;
    }

    Point position() const override {
        return {};
    }

    Size size() const override {
        std::lock_guard lock(m_mutex);
        return m_size;
    }

    Rectangle workarea() const override {
        std::lock_guard lock(m_mutex);
        return Rectangle(Point{}, m_work);
    }

    Size resolution() const override {
        return size();
    }

    Size nativeResolution() const override {
        std::lock_guard lock(m_mutex);
        return { static_cast<int>(std::lround(m_size.width * m_scale)),
                 static_cast<int>(std::lround(m_size.height * m_scale)) };
    }

    SizeF physicalSize() const override {
        return {};
    }

    int dpi() const override {
        return static_cast<int>(std::lround(contentScale() * 96));
    }

    const std::string& name() const override {
        static const std::string value = "Browser display";
        return value;
    }

    const std::string& id() const override {
        static const std::string value = "browser";
        return value;
    }

    const std::string& adapterName() const override {
        static const std::string value;
        return value;
    }

    const std::string& adapterId() const override {
        static const std::string value;
        return value;
    }

    DisplayFlags flags() const override {
        return DisplayFlags::Primary;
    }

    float contentScale() const override {
        std::lock_guard lock(m_mutex);
        return m_scale;
    }

    double refreshRate() const override {
        return 60;
    }

    Point desktopToMonitor(Point pt) const override {
        return pt;
    }

    Point monitorToDesktop(Point pt) const override {
        return pt;
    }

    int backingScaleFactor() const override {
        return 1;
    }

    bool containsWindow(NativeWindowHandle handle) const override {
        return static_cast<bool>(handle);
    }

    NativeDisplayHandle getHandle() const override {
        return {};
    }

private:
    mutable std::mutex m_mutex;
    Size m_size{};
    Size m_work{};
    float m_scale = 1.f;
};

Rc<BrowserDisplay> browserDisplay() {
    static Rc<BrowserDisplay> display = rcnew BrowserDisplay{};
    return display;
}
} // namespace

std::vector<Rc<Display>> Display::all() {
    return { browserDisplay() };
}

Rc<Display> Display::primary() {
    return browserDisplay();
}

void Internal::updateDisplays() {
    browserDisplay()->update();
}
} // namespace Brisk
