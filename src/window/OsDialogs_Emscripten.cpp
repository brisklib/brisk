/*
 * Brisk
 * Copyright (C) 2025 Brisk Developers
 * Licensed under GPL-2.0+ or a commercial license. See LICENSE.txt.
 */
#include <emscripten.h>

#include <brisk/window/OsDialogs.hpp>

namespace Brisk {
EM_JS_DEPS(browserDialogDeps, "$UTF8ToString");

namespace {
EM_JS(int, browserDialog, (const char* message, int confirm), {
    const text = UTF8ToString(message);
    if (confirm)
        return window.confirm(text) ? 1 : 0;
    window.alert(text);
    return 1;
});
EM_JS(void, browserOpenURL, (const char* url),
      { window.open(UTF8ToString(url), '_blank', 'noopener,noreferrer'); });
} // namespace

DialogResult Shell::showDialog(std::string_view title, std::string_view message, DialogButtons buttons,
                               MessageBoxType) {
    std::string text =
        title.empty() ? std::string(message) : std::string(title) + "\n\n" + std::string(message);
    if (buttons == DialogButtons::OK) {
        browserDialog(text.c_str(), 0);
        return DialogResult::OK;
    }
    if (buttons == DialogButtons::OKCancel)
        return browserDialog(text.c_str(), 1) ? DialogResult::OK : DialogResult::Cancel;
    if (buttons == DialogButtons::YesNo)
        return browserDialog(text.c_str(), 1) ? DialogResult::Yes : DialogResult::No;
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN,
                   "Brisk: requested dialog buttons are not supported in Emscripten");
    return DialogResult::Other;
}

void Shell::openURLInBrowser(std::string_view url) {
    browserOpenURL(std::string(url).c_str());
}

void Shell::openFileInDefaultApp(const fs::path&) {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN,
                   "Brisk: opening files in a default application is not supported in Emscripten");
}

void Shell::openFolder(const fs::path&) {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: opening folders is not supported in Emscripten");
}

std::optional<fs::path> Shell::showOpenDialog(std::span<const FileDialogFilter>, const fs::path&) {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: file open dialogs are not supported in Emscripten");
    return std::nullopt;
}

std::vector<fs::path> Shell::showOpenDialogMulti(std::span<const FileDialogFilter>, const fs::path&) {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: file open dialogs are not supported in Emscripten");
    return {};
}

std::optional<fs::path> Shell::showSaveDialog(std::span<const FileDialogFilter>, const fs::path&) {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: file save dialogs are not supported in Emscripten");
    return std::nullopt;
}

std::optional<fs::path> Shell::showFolderDialog(const fs::path&) {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: folder dialogs are not supported in Emscripten");
    return std::nullopt;
}
} // namespace Brisk
