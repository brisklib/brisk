/*
 * Brisk
 * Copyright (C) 2025 Brisk Developers
 * Licensed under GPL-2.0+ or a commercial license. See LICENSE.txt.
 */
#include <emscripten.h>
#include <emscripten/html5.h>

#include <brisk/core/Log.hpp>
#include <brisk/graphics/NativeWindowHandle.hpp>
#include <brisk/window/Display.hpp>

#include "PlatformWindow.hpp"

namespace Brisk {

static char canvasSelector[] = "#canvas";

EM_JS_DEPS(browserWindowDeps, "$stringToNewUTF8,$UTF8ToString,free");

struct PlatformWindowData {
    enum class EventType { Key, Character, Mouse, Move, Enter, Focus, Wheel };
    struct Event {
        EventType type;
        int a = 0;
        int b = 0;
        int c = 0;
        double x = 0;
        double y = 0;
    };
    std::vector<Event> events;
    bool focused = false;
    bool inside  = false;
};

// clang-format off
EM_JS(int, installCanvasEvents, (void* window), {
    const canvas = document.querySelector('#canvas');
    if (!canvas || canvas.__briskListeners)
        return 0;
    if (!canvas.hasAttribute('tabindex'))
        canvas.tabIndex = 0;
    canvas.__briskTouchAction = canvas.style.touchAction;
    canvas.style.touchAction  = 'none';
    const listeners           = [];
    const on = (target, type, fn, options) => {
        target.addEventListener(type, fn, options);
        listeners.push([ target, type, fn, options ]);
    };
    const mods = e => (e.shiftKey ? 1 : 0) | (e.ctrlKey ? 2 : 0) | (e.altKey ? 4 : 0) | (e.metaKey ? 8 : 0);
    const point = e => {
        const r = canvas.getBoundingClientRect();
        return [
            r.width ? (e.clientX - r.left) * canvas.clientWidth / r.width : 0,
            r.height ? (e.clientY - r.top) * canvas.clientHeight / r.height : 0
        ];
    };
    let buttons = 0;
    on(canvas, 'focus', () => _brisk_browser_focus(window, 1));
    on(
        canvas, 'blur', () => {
            buttons = 0;
            _brisk_browser_focus(window, 0);
        });
    on(
        canvas, 'keydown', e => {
            const p       = stringToNewUTF8(e.code);
            const handled = _brisk_browser_key(window, p, e.repeat ? 2 : 1, mods(e));
            _free(p);
            if (handled)
                e.preventDefault();
        });
    on(
        canvas, 'keyup', e => {
            const p       = stringToNewUTF8(e.code);
            const handled = _brisk_browser_key(window, p, 0, mods(e));
            _free(p);
            if (handled)
                e.preventDefault();
        });
    on(
        canvas, 'keypress', e => {
            if (!e.isComposing && (!e.ctrlKey || e.getModifierState('AltGraph')) && !e.metaKey && e.key && Array.from(e.key).length === 1)
                if (_brisk_browser_char(window, e.key.codePointAt(0)))
                    e.preventDefault();
        });
    on(
        canvas, 'compositionend', e => {
            for (const ch of e.data || "") {
                if (!canvas.__briskListeners)
                    break;
                _brisk_browser_char(window, ch.codePointAt(0));
            }
        });
    const syncButtons = (e, next) => {
        const p     = point(e);
        let handled = false;
        for (const[mask, button] of[[ 1, 0 ], [ 2, 2 ], [ 4, 1 ], [ 8, 3 ], [ 16, 4 ]]) {
            if (!((buttons ^ next) & mask))
                continue;
            handled =
                !!_brisk_browser_mouse(window, button, next & mask ? 1 : 0, mods(e), p[0], p[1]) || handled;
            if (!canvas.__briskListeners)
                return handled;
        }
        buttons = next;
        return handled;
    };
    on(
        canvas, 'pointerdown', e => {
            if (!e.isPrimary)
                return;
            canvas.focus();
            if (!canvas.__briskListeners)
                return;
            canvas.setPointerCapture(e.pointerId);
            if (syncButtons(e, e.buttons))
                e.preventDefault();
        });
    on(
        canvas, 'pointerup', e => {
            if (e.isPrimary && syncButtons(e, e.buttons))
                e.preventDefault();
        });
    on(
        canvas, 'pointercancel', e => {
            if (e.isPrimary)
                syncButtons(e, 0);
        });
    on(
        canvas, 'lostpointercapture', e => {
            if (e.isPrimary)
                syncButtons(e, 0);
        });
    on(
        canvas, 'pointermove', e => {
            if (!e.isPrimary)
                return;
            syncButtons(e, e.buttons);
            if (!canvas.__briskListeners)
                return;
            const p = point(e);
            _brisk_browser_move(window, p[0], p[1]);
        });
    on(
        canvas, 'pointerenter', e => {
            if (e.isPrimary)
                _brisk_browser_enter(window, 1);
        });
    on(
        canvas, 'pointerleave', e => {
            if (e.isPrimary)
                _brisk_browser_enter(window, 0);
        });
    on(canvas, 'wheel',
       e =>
           {
               const unit = e.deltaMode === 1 ? 1 : e.deltaMode === 2 ? 3 : 1 / 100;
               if (_brisk_browser_wheel(window, -e.deltaX * unit, -e.deltaY * unit))
                   e.preventDefault();
           },
       { passive : false });
    on(canvas, 'contextmenu', e => e.preventDefault());
    canvas.__briskListeners = listeners;
    return 1;
});

EM_JS(void, removeCanvasEvents, (), {
    const canvas = document.querySelector('#canvas');
    if (!canvas || !canvas.__briskListeners)
        return;
    for (const[target, type, fn, options] of canvas.__briskListeners)
        target.removeEventListener(type, fn, options);
    delete canvas.__briskListeners;
    canvas.style.touchAction = canvas.__briskTouchAction;
    delete canvas.__briskTouchAction;
});

EM_JS(void, updateCanvasBacking, (int width, int height), {
    const canvas = document.querySelector('#canvas');
    if (!canvas)
        return;
    const before   = canvas.getBoundingClientRect();
    const cssWidth = canvas.clientWidth, cssHeight = canvas.clientHeight;
    if (canvas.width !== width)
        canvas.width = width;
    if (canvas.height !== height)
        canvas.height = height;
    const after = canvas.getBoundingClientRect();
    if (before.width !== after.width)
        canvas.style.width = cssWidth + 'px';
    if (before.height !== after.height)
        canvas.style.height = cssHeight + 'px';
});

EM_JS(void, setCanvasCursor, (const char* value), {
    const canvas = document.querySelector('#canvas');
    if (canvas)
        canvas.style.cursor = UTF8ToString(value);
});

EM_JS(void, setCanvasVisible, (int visible), {
    const canvas = document.querySelector('#canvas');
    if (canvas)
        canvas.style.visibility = visible ? 'visible' : 'hidden';
});

EM_JS(void, focusCanvas, (), {
    const canvas = document.querySelector('#canvas');
    if (canvas)
        canvas.focus();
});
// clang-format on

static KeyCode browserKey(std::string_view code) {
    if (code.size() == 4 && code.substr(0, 3) == "Key" && code[3] >= 'A' && code[3] <= 'Z')
        return static_cast<KeyCode>(code[3]);
    if (code.size() == 6 && code.substr(0, 5) == "Digit" && code[5] >= '0' && code[5] <= '9')
        return static_cast<KeyCode>(code[5]);
    if (code.size() == 7 && code.substr(0, 6) == "Numpad" && code[6] >= '0' && code[6] <= '9')
        return static_cast<KeyCode>(+KeyCode::Num0 + code[6] - '0');
    if (code.size() >= 2 && code.size() <= 3 && code[0] == 'F') {
        int n = 0;
        for (char c : code.substr(1)) {
            if (c < '0' || c > '9')
                return KeyCode::Unknown;
            n = n * 10 + c - '0';
        }
        if (n >= 1 && n <= 25)
            return static_cast<KeyCode>(+KeyCode::F1 + n - 1);
    }
    static constexpr std::pair<std::string_view, KeyCode> keys[] = {
        { "Space", KeyCode::Space },
        { "Quote", KeyCode::Apostrophe },
        { "Comma", KeyCode::Comma },
        { "Minus", KeyCode::Minus },
        { "Period", KeyCode::Period },
        { "Slash", KeyCode::Slash },
        { "Semicolon", KeyCode::Semicolon },
        { "Equal", KeyCode::Equal },
        { "BracketLeft", KeyCode::LeftBracket },
        { "Backslash", KeyCode::Backslash },
        { "BracketRight", KeyCode::RightBracket },
        { "Backquote", KeyCode::GraveAccent },
        { "Escape", KeyCode::Escape },
        { "Enter", KeyCode::Enter },
        { "Tab", KeyCode::Tab },
        { "Backspace", KeyCode::Backspace },
        { "Insert", KeyCode::Insert },
        { "Delete", KeyCode::Del },
        { "ArrowRight", KeyCode::Right },
        { "ArrowLeft", KeyCode::Left },
        { "ArrowDown", KeyCode::Down },
        { "ArrowUp", KeyCode::Up },
        { "PageUp", KeyCode::PageUp },
        { "PageDown", KeyCode::PageDown },
        { "Home", KeyCode::Home },
        { "End", KeyCode::End },
        { "CapsLock", KeyCode::CapsLock },
        { "ScrollLock", KeyCode::ScrollLock },
        { "NumLock", KeyCode::NumLock },
        { "PrintScreen", KeyCode::PrintScreen },
        { "Pause", KeyCode::Pause },
        { "NumpadDecimal", KeyCode::NumDecimal },
        { "NumpadDivide", KeyCode::NumDivide },
        { "NumpadMultiply", KeyCode::NumMultiply },
        { "NumpadSubtract", KeyCode::NumSubtract },
        { "NumpadAdd", KeyCode::NumAdd },
        { "NumpadEnter", KeyCode::NumEnter },
        { "NumpadEqual", KeyCode::NumEqual },
        { "ShiftLeft", KeyCode::LeftShift },
        { "ControlLeft", KeyCode::LeftControl },
        { "AltLeft", KeyCode::LeftAlt },
        { "MetaLeft", KeyCode::LeftSuper },
        { "ShiftRight", KeyCode::RightShift },
        { "ControlRight", KeyCode::RightControl },
        { "AltRight", KeyCode::RightAlt },
        { "MetaRight", KeyCode::RightSuper },
        { "ContextMenu", KeyCode::Menu },
        { "IntlBackslash", KeyCode::World1 },
        { "IntlRo", KeyCode::World2 },
    };
    for (const auto& [name, key] : keys)
        if (name == code)
            return key;
    return KeyCode::Unknown;
}

using BrowserEvent = PlatformWindowData::Event;
using BrowserEventType = PlatformWindowData::EventType;

// DOM callbacks may arrive while Asyncify has suspended the application stack.
// Only queue input here; application code runs after the main loop resumes.
extern "C" {
EMSCRIPTEN_KEEPALIVE int brisk_browser_key(PlatformWindow* w, const char* code, int action, int mods) {
    const KeyCode key = browserKey(code);
    if (key == KeyCode::Unknown) return 0;
    w->m_data->events.push_back({ BrowserEventType::Key, static_cast<int>(key), action, mods });
    // Preserve keypress/composition for text input; control/navigation keys must not scroll the page.
    const bool navigation = key >= KeyCode::Escape && key <= KeyCode::End;
    return action != 0 && navigation;
}

EMSCRIPTEN_KEEPALIVE int brisk_browser_char(PlatformWindow* w, unsigned int cp) {
    w->m_data->events.push_back({ BrowserEventType::Character, static_cast<int>(cp) });
    return 1;
}

EMSCRIPTEN_KEEPALIVE int brisk_browser_mouse(PlatformWindow* w, int button, int action, int mods, double x,
                                             double y) {
    if (button == 1) button = 2;
    else if (button == 2) button = 1;
    w->m_data->events.push_back({ BrowserEventType::Mouse, button, action, mods, x, y });
    return 1;
}

EMSCRIPTEN_KEEPALIVE void brisk_browser_move(PlatformWindow* w, double x, double y) {
    w->m_data->events.push_back({ BrowserEventType::Move, 0, 0, 0, x, y });
}

EMSCRIPTEN_KEEPALIVE void brisk_browser_enter(PlatformWindow* w, int inside) {
    w->m_data->events.push_back({ BrowserEventType::Enter, inside });
}

EMSCRIPTEN_KEEPALIVE void brisk_browser_focus(PlatformWindow* w, int focused) {
    w->m_data->events.push_back({ BrowserEventType::Focus, focused });
}

EMSCRIPTEN_KEEPALIVE int brisk_browser_wheel(PlatformWindow* w, double x, double y) {
    w->m_data->events.push_back({ BrowserEventType::Wheel, 0, 0, 0, x, y });
    return 1;
}
}

static void updateCanvasSize(PlatformWindow* w) {
    double width = 0, height = 0;
    if (emscripten_get_element_css_size(canvasSelector, &width, &height) != EMSCRIPTEN_RESULT_SUCCESS)
        return;
    float scale = static_cast<float>(emscripten_get_device_pixel_ratio());
    if (!(scale > 0))
        scale = 1.f;
    Size size{ std::max(0, static_cast<int>(std::lround(width))),
               std::max(0, static_cast<int>(std::lround(height))) };
    Size framebuffer{ std::max(0, static_cast<int>(std::lround(width * scale))),
                      std::max(0, static_cast<int>(std::lround(height * scale))) };
    const bool scaleChanged = scale != w->m_scale;
    const bool resized      = size != w->m_windowSize || framebuffer != w->m_framebufferSize;
    if (!scaleChanged && !resized)
        return;
    w->m_scale           = scale;
    w->m_windowSize      = size;
    w->m_framebufferSize = framebuffer;
    updateCanvasBacking(framebuffer.width, framebuffer.height);
    // Both notifications can invoke application code, which may close the window.
    Rc<Window> keepAlive = w->m_window->shared_from_this();
    if (scaleChanged)
        w->contentScaleChanged(scale, scale);
    if (!PlatformWindow::platformWindows.empty() && PlatformWindow::platformWindows.front() == w && resized)
        w->windowResized(size, framebuffer);
    Internal::updateDisplays();
}

void PlatformWindow::initialize() {
    Internal::updateDisplays();
}

void PlatformWindow::finalize() {}

void PlatformWindow::pollEvents() {
    if (platformWindows.empty()) return;
    PlatformWindow* window = platformWindows.front();
    Rc<Window> keepAlive = window->m_window->shared_from_this();
    updateCanvasSize(window);
    if (keepAlive->m_platformWindow.get() != window) return;
    auto events = std::move(window->m_data->events);
    window->m_data->events.clear();
    for (const BrowserEvent& event : events) {
        switch (event.type) {
        case BrowserEventType::Key:
            std::ignore = window->keyEvent(static_cast<KeyCode>(event.a), event.a,
                                           static_cast<KeyAction>(event.b), static_cast<KeyModifiers>(event.c));
            break;
        case BrowserEventType::Character:
            std::ignore = window->charEvent(static_cast<char32_t>(event.a), false);
            break;
        case BrowserEventType::Mouse:
            std::ignore = window->mouseEvent(static_cast<MouseButton>(event.a), static_cast<MouseAction>(event.b),
                                             static_cast<KeyModifiers>(event.c), PointF(event.x, event.y));
            break;
        case BrowserEventType::Move:
            std::ignore = window->mouseMove(PointF(event.x, event.y));
            break;
        case BrowserEventType::Enter:
            window->m_data->inside = event.a;
            window->mouseEnterOrLeave(event.a);
            break;
        case BrowserEventType::Focus:
            window->m_data->focused = event.a;
            window->focusChange(event.a);
            break;
        case BrowserEventType::Wheel:
            std::ignore = window->wheelEvent(event.x, event.y);
            break;
        }
        if (keepAlive->m_platformWindow.get() != window) break;
    }
}

void PlatformWindow::waitEvents() {
    pollEvents();
}

void PlatformWindow::postEmptyEvent() {}

DblClickParams PlatformWindow::dblClickParams() {
    return { 0.5, 2 };
}

HiDPIMode hiDPIMode() {
    return HiDPIMode::FramebufferScaling;
}

PlatformWindow::PlatformWindow(Window* window, Size size, Point position, WindowStyle style,
                               NativeWindowHandle parent)
    : m_data(new PlatformWindowData{}), m_window(window), m_windowStyle(style), m_windowSize(size),
      m_position(position) {
    mustBeMainThread();
    BRISK_ASSERT(m_window);
    if (position != Point{ dontCare, dontCare })
        emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: window positioning is not supported in Emscripten");
    if (style && (WindowStyle::Undecorated | WindowStyle::TopMost | WindowStyle::ToolWindow))
        emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: native window styles are not supported in Emscripten");
    BRISK_ASSERT_MSG("Browser supports one canvas window and no native parent",
                     (!parent && platformWindows.empty()));
    BRISK_ASSERT_MSG("Browser canvas #canvas is missing or already in use", createWindow());
    platformWindows.push_back(this);
    updateCanvasSize(this);
    updateSize();
    contentScaleChanged(m_scale, m_scale);
}

PlatformWindow::~PlatformWindow() {
    removeCanvasEvents();
    std::erase(platformWindows, this);
}

bool PlatformWindow::createWindow() {
    return installCanvasEvents(this) != 0;
}

NativeWindowHandle PlatformWindow::getHandle() const {
    return NativeWindowHandle(static_cast<void*>(canvasSelector));
}

Bytes PlatformWindow::placement() const {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: window placement is not supported in Emscripten");
    return {};
}

void PlatformWindow::setPlacement(BytesView) {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: window placement is not supported in Emscripten");
}

void PlatformWindow::setOwner(Rc<Window>) {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: window owners are not supported in Emscripten");
}

void PlatformWindow::setWindowIcon() {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: window icons are not supported in Emscripten");
}

void PlatformWindow::setTitle(std::string_view title) {
    emscripten_set_window_title(std::string(title).c_str());
}

void PlatformWindow::setSize(Size size) {
    emscripten_set_element_css_size(canvasSelector, std::max(0, size.width), std::max(0, size.height));
    updateCanvasSize(this);
}

void PlatformWindow::setPosition(Point) {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: window positioning is not supported in Emscripten");
}

void PlatformWindow::setSizeLimits(Size minSize, Size maxSize) {
    if (minSize != Size{ -1, -1 } || maxSize != Size{ -1, -1 })
        emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: window size limits are not supported in Emscripten");
}

void PlatformWindow::setStyle(WindowStyle style) {
    if (style && (WindowStyle::Undecorated | WindowStyle::TopMost | WindowStyle::ToolWindow))
        emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: native window styles are not supported in Emscripten");
    if ((style && WindowStyle::Disabled) && !(m_windowStyle && WindowStyle::Disabled))
        releaseButtonsAndKeys();
    m_windowStyle = style;
}

bool PlatformWindow::cursorInContentArea() const {
    return m_data->inside;
}

void PlatformWindow::setCursor(Cursor cursor) {
    const char* css = "default";
    switch (cursor) {
    case Cursor::IBeam:
        css = "text";
        break;
    case Cursor::Crosshair:
        css = "crosshair";
        break;
    case Cursor::Hand:
        css = "pointer";
        break;
    case Cursor::HResize:
    case Cursor::EWResize:
        css = "ew-resize";
        break;
    case Cursor::VResize:
    case Cursor::NSResize:
        css = "ns-resize";
        break;
    case Cursor::NESWResize:
        css = "nesw-resize";
        break;
    case Cursor::NWSEResize:
        css = "nwse-resize";
        break;
    case Cursor::AllResize:
        css = "move";
        break;
    case Cursor::NotAllowed:
    case Cursor::GrabDeny:
        css = "not-allowed";
        break;
    case Cursor::Grab:
        css = "grabbing";
        break;
    case Cursor::GrabReady:
        css = "grab";
        break;
    default:
        break;
    }
    setCanvasCursor(css);
}

bool PlatformWindow::isVisible() const {
    return m_visible;
}

void PlatformWindow::iconify() {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: minimizing windows is not supported in Emscripten");
}

void PlatformWindow::maximize() {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: maximizing windows is not supported in Emscripten");
}

void PlatformWindow::restore() {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: restoring windows is not supported in Emscripten");
}

void PlatformWindow::focus() {
    focusCanvas();
}

bool PlatformWindow::isFocused() const {
    return m_data->focused;
}

bool PlatformWindow::isIconified() const {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: minimized window state is not supported in Emscripten");
    return false;
}

bool PlatformWindow::isMaximized() const {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: maximized window state is not supported in Emscripten");
    return false;
}

void PlatformWindow::updateVisibility() {
    m_visible = m_window->m_visible;
    setCanvasVisible(m_visible);
}

namespace Internal {
struct SystemCursor {};

Rc<SystemCursor> PlatformCursors::getSystemCursor(Cursor) {
    return nullptr;
}

Rc<SystemCursor> PlatformCursors::cursorFromImage(const Rc<Image>&, Point, float) {
    return nullptr;
}
} // namespace Internal
} // namespace Brisk
