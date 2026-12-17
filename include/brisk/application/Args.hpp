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
#pragma once

#include <map>
#include <string>
#include <vector>

namespace Brisk {
/**
 * @brief Command-line arguments captured during startup.
 *
 * When present, the first element identifies the executable; user-supplied arguments begin at index 1.
 * The vector may be empty if no arguments were supplied or argument collection failed.
 */
extern std::vector<std::string> args;

extern std::map<std::string, std::string, std::less<>> environment;
extern std::vector<std::string> environmentPath;
} // namespace Brisk
