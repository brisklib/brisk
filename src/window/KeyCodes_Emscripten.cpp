/*
 * Brisk
 * Copyright (C) 2025 Brisk Developers
 * Licensed under GPL-2.0+ or a commercial license. See LICENSE.txt.
 */
#include <brisk/window/Types.hpp>

namespace Brisk {
int keyCodeToScanCode(KeyCode keyCode) {
    return keyCode >= KeyCode(0) && keyCode <= KeyCode::Last ? static_cast<int>(keyCode) : -1;
}
} // namespace Brisk
