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
 * If you do not wish to be bound by the GPL-2.0+ license, you must purchase a commercial
 * license. For commercial licensing options, please visit: https://brisklib.com
 *
 * You should have received a copy of the GNU General Public License along with this program.
 * If not, see <http://www.gnu.org/licenses/>.
 *
 * For commercial licensing, please visit: https://brisklib.com/
 */
#define NOMINMAX 1
#include <string>
#include <vector>

#include <windows.h>

#include <brisk/application/Args.hpp>
#include <brisk/core/App.hpp>
#include <brisk/core/Encoding.hpp>
#include <brisk/core/Log.hpp>
#include <brisk/core/Text.hpp>
#include <brisk/core/Utilities.hpp>
#include <brisk/core/internal/Initialization.hpp>
#include <brisk/core/platform/SystemWindows.hpp>

#include "Metadata.Defines.hpp"

LPWSTR winCmdLine = nullptr;

namespace Brisk {
std::vector<std::string> args;
std::map<std::string, std::string, std::less<>> environment;
std::vector<std::string> environmentPath;
} // namespace Brisk

using namespace Brisk;

static void parseCommandLine() {
    int argc       = 0;
    wchar_t** argv = CommandLineToArgvW(winCmdLine, &argc);
    if (!argv) {
        args.clear();
        return;
    }
    args.resize(argc);
    for (size_t i = 0; i < argc; ++i) {
        args[i] = Brisk::wcsToUtf8(std::wstring_view(argv[i]));
    }
    LocalFree(argv);
}

static std::wstring getEnvLine(wchar_t*& envPack) {
    wchar_t* start = envPack;
    while (*envPack != '\0') {
        ++envPack;
    }
    return std::wstring(start, envPack);
}

static void collectEnvironment() {
    environment.clear();
    environmentPath.clear();
    wchar_t* envPack = GetEnvironmentStringsW();
    if (envPack == nullptr)
        return;
    SCOPE_EXIT {
        FreeEnvironmentStringsW(envPack);
    };
    wchar_t* envPtr = envPack;
    for (;;) {
        std::wstring wline = getEnvLine(envPtr);
        if (wline.empty())
            break;
        ++envPtr;
        std::string line = wcsToUtf8(wline);
        size_t separator = line.find('=', line.starts_with('=') ? 1 : 0);
        if (separator == std::string::npos)
            continue;
        std::string name  = line.substr(0, separator);
        std::string value = line.substr(separator + 1);
        if (lowerCase(name) == "path") {
            environmentPath = toStrings(split(value, ";"));
        }
        environment.insert_or_assign(std::move(name), std::move(value));
    }
}

namespace Brisk {

void startup(int /* argc */, char** /* argv */) {
    if (winInstance == NULL)
        GetModuleHandleExA(0, nullptr, &winInstance);
    if (winCmdLine == NULL)
        winCmdLine = GetCommandLineW();

    SetConsoleOutputCP(CP_UTF8);
    setMetadata(appMetadata);
    initializeCommon();
    parseCommandLine();
    collectEnvironment();
}

void startup(void* moduleHandle, wchar_t* /* cmdLine */) {
    winInstance = static_cast<HINSTANCE>(moduleHandle);
    winCmdLine  = GetCommandLineW();
    startup(0, nullptr);
}

void shutdown() {
    finalizeCommon();
}
} // namespace Brisk

#ifndef BRISK_NO_MAIN

int briskMain();

template <typename... Args>
static int mainFun(Args... args) {
    startup(args...);
    int ret = 0;
    BRISK_TRY {
        ret = briskMain();
    }
    BRISK_CATCH(const std::exception& exc) {
        BRISK_LOG_DEBUG("Exception occurred: {}", exc.what());
    }
    BRISK_CATCH_ALL {
        BRISK_LOG_DEBUG("Unknown exception occurred");
    }
    shutdown();
    return ret;
}

int wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nShowCmd) {
    winInstance = hInstance;
    winCmdLine  = lpCmdLine;
    return mainFun(hInstance, lpCmdLine);
}

int main(int argc, char** argv) {
    return mainFun(argc, argv);
}

#endif
