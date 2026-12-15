/*
 * Brisk
 * Copyright (C) 2025 Brisk Developers
 * Licensed under GPL-2.0+ or a commercial license. See LICENSE.txt.
 */
#include <emscripten.h>

#include <brisk/window/Clipboard.hpp>

namespace Brisk {
EM_JS_DEPS(browserClipboardDeps, "$UTF8ToString");

namespace {
// clang-format off
EM_JS(int, writeBrowserClipboard, (const char* text), {
    if (!navigator.clipboard || !navigator.clipboard.writeText)
        return 0;
    navigator.clipboard.writeText(UTF8ToString(text)).catch(error => {
        console.warn('Brisk: clipboard write failed:', error);
    });
    return 1;
});
// clang-format on
} // namespace

Clipboard::Format Clipboard::textFormat = 0;

bool Clipboard::setContent(const Content& content) {
    if (!content.formats.empty())
        emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN,
                       "Brisk: custom clipboard formats are not supported in Emscripten");
    if (!content.text)
        return false;
    if (!writeBrowserClipboard(content.text->c_str())) {
        emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: browser clipboard writing is unavailable");
        return false;
    }
    return true;
}

Clipboard::Content Clipboard::getContent(std::initializer_list<Format>) {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: clipboard reads are not supported in Emscripten");
    return {};
}

bool Clipboard::hasFormat(Format) {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN,
                   "Brisk: clipboard format queries are not supported in Emscripten");
    return false;
}

Clipboard::Format Clipboard::registerFormat(std::string_view) {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN,
                   "Brisk: custom clipboard formats are not supported in Emscripten");
    return -1;
}
} // namespace Brisk
