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
#include <map>
#include <string>
#include <vector>

#include <brisk/application/Args.hpp>
#include <brisk/core/App.hpp>
#include <brisk/core/Encoding.hpp>
#include <brisk/core/Log.hpp>
#include <brisk/core/Text.hpp>
#include <brisk/core/internal/Initialization.hpp>
#include <brisk/core/internal/NSTypes.hpp>

#include "Metadata.Defines.hpp"

namespace Brisk {

std::vector<std::string> args;
std::map<std::string, std::string, std::less<>> environment;
std::vector<std::string> environmentPath;
} // namespace Brisk

using namespace Brisk;

static void parseCommandLine(int argc, char** argv) {
    args.resize(argc);
    for (int i = 0; i < argc; i++) {
        args[i] = argv[i] ? argv[i] : std::string();
    }
}

static void collectEnvironment() {
    environment.clear();
    environmentPath.clear();
    NSDictionary* env = [[NSProcessInfo processInfo] environment];
    for (id nsName in env) {
        id nsValue        = [env objectForKey:nsName];
        std::string name  = fromNSString([NSString stringWithFormat:@"%@", nsName]);
        std::string value = fromNSString([NSString stringWithFormat:@"%@", nsValue]);
        if (name == "PATH") {
            environmentPath = toStrings(split(value, ":"));
        }
        environment.insert_or_assign(std::move(name), std::move(value));
    }
}

namespace Brisk {
void startup(int argc, char** argv) {
    setMetadata(appMetadata);
    initializeCommon();
    parseCommandLine(argc, argv);
    collectEnvironment();
}

void shutdown() {
    finalizeCommon();
}
} // namespace Brisk

#ifndef BRISK_NO_MAIN

int briskMain();

int main(int argc, char** argv) {
    Brisk::startup(argc, argv);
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
    Brisk::shutdown();
    return ret;
}

#endif
