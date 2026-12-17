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
#include <emscripten.h>

#include <brisk/core/System.hpp>

namespace Brisk {

OsVersion osVersion() {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: OS version is not available in Emscripten");
    return {};
}

std::string osName() {
    return BRISK_OS_NAME;
}

OsUname osUname() {
    return { BRISK_OS_NAME, {}, {}, "WebAssembly" };
}

CpuInfo cpuInfo() {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: CPU information is not available in Emscripten");
    return {};
}

CpuUsage cpuUsage() {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: CPU usage is not available in Emscripten");
    return {};
}

MemoryInfo memoryInfo() {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: memory information is not available in Emscripten");
    return {};
}

} // namespace Brisk
