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
#include <cstdlib>

#include <emscripten.h>

#include <brisk/core/Io.hpp>

namespace Brisk {

fs::path platformDefaultFolder(DefaultFolder folder) {
    const char* homeEnv = std::getenv("HOME");
    const fs::path home = homeEnv && *homeEnv ? homeEnv : "/home/web_user";
    switch (folder) {
    case DefaultFolder::Home:
        return home;
    case DefaultFolder::Documents:
        return home / "Documents";
    case DefaultFolder::Music:
        return home / "Music";
    case DefaultFolder::Pictures:
        return home / "Pictures";
    case DefaultFolder::SystemData:
        return "/usr/local/share";
    case DefaultFolder::UserData:
        return home / ".local/share";
    default:
        BRISK_UNREACHABLE();
    }
}

std::vector<fs::path> fontFolders() {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN,
                   "Brisk: system font folders are not available in Emscripten");
    return {};
}

fs::path executablePath() {
    emscripten_log(EM_LOG_CONSOLE | EM_LOG_WARN, "Brisk: executable path is not available in Emscripten");
    return {};
}

} // namespace Brisk
