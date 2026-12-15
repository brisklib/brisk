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
#include <algorithm>

#include <emscripten.h>

#include <brisk/core/Cryptography.hpp>

EM_JS(int, briskCryptoRandom, (void* ptr, size_t size), {
    try {
        if (!globalThis.crypto || !globalThis.crypto.getRandomValues)
            return 0;
        globalThis.crypto.getRandomValues(HEAPU8.subarray(ptr, ptr + size));
        return 1;
    } catch (e) {
        return 0;
    }
});

namespace Brisk {

size_t cryptoRandomInplaceSafe(BytesMutableView data) {
    size_t written = 0;
    while (written < data.size()) {
        const size_t count = std::min(data.size() - written, size_t{ 65536 });
        if (!briskCryptoRandom(data.data() + written, count))
            break;
        written += count;
    }
    return written;
}

} // namespace Brisk
