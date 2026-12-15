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
#include <brisk/core/System.hpp>
#ifdef BRISK_EMSCRIPTEN
#include <brisk/core/DynamicLibrary.hpp>
#include <brisk/core/Io.hpp>
#include <emscripten.h>
#endif

#include "Catch2Utils.hpp"

namespace Brisk {

TEST_CASE("osVersion") {
    fmt::println("osVersion = {}", osVersion());
}

TEST_CASE("osUname") {
    fmt::println("osUname = {}", osUname());
}

TEST_CASE("cpuInfo") {
    fmt::println("cpuInfo = {}", cpuInfo());
}

#ifdef BRISK_EMSCRIPTEN
#if !defined(BRISK_WASM) || defined(BRISK_X86) || defined(BRISK_LINUX) || defined(BRISK_SSE2)
#error Incorrect Emscripten platform detection
#endif

EM_JS_DEPS(warningCaptureDeps, "$UTF8ToString");

EM_JS(void, startWarningCapture, (), {
    globalThis.briskWarnings = [];
    globalThis.briskOriginalWarn = console.warn;
    console.warn = (...args) => globalThis.briskWarnings.push(args.join(' '));
});

EM_JS(int, capturedWarning, (const char* message), {
    return globalThis.briskWarnings.some(warning => warning.includes(UTF8ToString(message)));
});

EM_JS(void, stopWarningCapture, (), {
    console.warn = globalThis.briskOriginalWarn;
    delete globalThis.briskOriginalWarn;
    delete globalThis.briskWarnings;
});

TEST_CASE("Emscripten unsupported services warn") {
    startWarningCapture();
    std::ignore = DynamicLibrary::load("missing");
    std::ignore = executablePath();
    std::ignore = cpuInfo();
    const bool libraryWarning = capturedWarning("dynamic libraries");
    const bool pathWarning = capturedWarning("executable path");
    const bool cpuWarning = capturedWarning("CPU information");
    stopWarningCapture();
    CHECK(libraryWarning);
    CHECK(pathWarning);
    CHECK(cpuWarning);
}

TEST_CASE("Emscripten system services") {
    CHECK(osName() == "Emscripten");
    CHECK(osVersion() == OsVersion{});
    CHECK(osUname().machine == "WebAssembly");
    CHECK(cpuInfo().model.empty());
    CHECK(cpuUsage().usage.empty());
    CHECK(memoryInfo().maxrss == 0);
    CHECK(defaultFolder(DefaultFolder::Home).is_absolute());
    CHECK(defaultFolder(DefaultFolder::UserData).is_absolute());
    CHECK(executablePath().empty());
    CHECK(fontFolders().empty());
    CHECK_FALSE(DynamicLibrary::load("missing"));
}
#endif

} // namespace Brisk
