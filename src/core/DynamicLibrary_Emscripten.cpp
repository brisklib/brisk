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

#include <brisk/core/DynamicLibrary.hpp>

namespace Brisk {

DynamicLibrary::~DynamicLibrary() = default;

Rc<DynamicLibrary> DynamicLibrary::load(const std::string&) noexcept {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: dynamic libraries are not supported in Emscripten");
    return nullptr;
}

DynamicLibrary::FuncPtr DynamicLibrary::getFunc(const std::string&) const noexcept {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: dynamic libraries are not supported in Emscripten");
    return nullptr;
}

DynamicLibrary::DynamicLibrary(void* handle) noexcept : m_handle(handle) {}

} // namespace Brisk
