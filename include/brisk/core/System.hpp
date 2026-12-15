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
#pragma once

#include <cstdint>
#include <string>

#include <brisk/core/Brisk.h>
#include <brisk/core/Reflection.hpp>
#include <brisk/core/internal/SmallVector.hpp>

namespace Brisk {

/**
 * @brief Structure representing the operating system version.
 */
struct OsVersion {
    uint16_t major = 0; ///< Major version of the operating system.
    uint16_t minor = 0; ///< Minor version of the operating system.
    uint32_t build = 0; ///< Build number of the operating system.

    /**
     * @brief Default comparison operator.
     */
    constexpr auto operator<=>(const OsVersion&) const noexcept = default;

    /**
     * @brief Reflection data for the fields of OsVersion.
     */
    constexpr static std::tuple reflection{
        ReflectionField{ "major", &OsVersion::major },
        ReflectionField{ "minor", &OsVersion::minor },
        ReflectionField{ "build", &OsVersion::build },
    };
};

/**
 * @brief Structure representing OS uname information.
 */
struct OsUname {
    std::string sysname; ///< System name.
    std::string release; ///< Release name.
    std::string version; ///< Version of the system.
    std::string machine; ///< Machine hardware name.

    /**
     * @brief Default comparison operator.
     */
    constexpr bool operator==(const OsUname&) const noexcept = default;

    /**
     * @brief Reflection data for the fields of OsUname.
     */
    constexpr static std::tuple reflection{
        ReflectionField{ "sysname", &OsUname::sysname },
        ReflectionField{ "release", &OsUname::release },
        ReflectionField{ "version", &OsUname::version },
        ReflectionField{ "machine", &OsUname::machine },
    };
};

/**
 * @brief Retrieves the operating system version.
 * @note Browser builds return zero because the host OS version is unavailable.
 * @return The OsVersion structure containing the operating system version.
 */
OsVersion osVersion();

/**
 * @brief Retrieves the operating system name.
 * @return The name of the operating system as a string.
 */
std::string osName();

/**
 * @brief Retrieves the system uname information.
 * @return The OsUname structure containing the uname information.
 */
OsUname osUname();

/**
 * @brief Structure representing CPU information.
 */
struct CpuInfo {
    std::string model; ///< CPU model name.
    int speed;         ///< CPU speed in MHz.

    /**
     * @brief Reflection data for the fields of CpuInfo.
     */
    constexpr static std::tuple reflection{
        ReflectionField{ "model", &CpuInfo::model },
        ReflectionField{ "speed", &CpuInfo::speed },
    };
};

/**
 * @brief Retrieves the CPU information.
 * @note Browser builds return an empty model and zero speed.
 * @return The CpuInfo structure containing CPU model and speed.
 */
CpuInfo cpuInfo();

/**
 * @struct CpuUsage
 * @brief Represents CPU usage data for multiple cores.
 */
struct CpuUsage {
    /**
     * @struct Core
     * @brief Represents CPU usage metrics for a single core.
     */
    struct Core {
        double user; ///< Time spent in user mode.
        double sys;  ///< Time spent in system mode.
        double idle; ///< Time spent idle.

        /**
         * @brief Calculates the total CPU time for the core.
         * @return Sum of user, sys, and idle times.
         */
        double sum() const {
            return user + sys + idle;
        }

        /**
         * @brief Subtracts one core's usage from another.
         * @param lh Left-hand core usage.
         * @param rh Right-hand core usage.
         * @return A new Core with the difference of user, sys, and idle times.
         */
        friend Core operator-(const Core& lh, const Core& rh) noexcept {
            return { lh.user - rh.user, lh.sys - rh.sys, lh.idle - rh.idle };
        }

        /**
         * @brief Reflection metadata for serialization.
         */
        constexpr static std::tuple reflection{
            ReflectionField{ "user", &Core::user },
            ReflectionField{ "sys", &Core::sys },
            ReflectionField{ "idle", &Core::idle },
        };
    };

    /**
     * @brief Subtracts one CpuUsage instance from another.
     * @param lh Left-hand CPU usage data.
     * @param rh Right-hand CPU usage data.
     * @return A new CpuUsage with the difference of core usages.
     */
    friend CpuUsage operator-(const CpuUsage& lh, const CpuUsage& rh) noexcept {
        size_t size = std::min(lh.usage.size(), rh.usage.size());
        CpuUsage result;
        result.usage.resize_for_overwrite(size);
        for (size_t i = 0; i < size; ++i) {
            result.usage[i] = lh.usage[i] - rh.usage[i];
        }
        return result;
    }

    SmallVector<Core, 16> usage; ///< Array of core usage data.
};

/**
 * @brief Retrieves current CPU usage data.
 * @note Browser builds return an empty result.
 * @return A CpuUsage struct containing usage data for all cores.
 */
CpuUsage cpuUsage();

/**
 * @struct MemoryInfo
 * @brief Represents memory usage statistics.
 */
struct MemoryInfo {
    uint64_t maxrss;  ///< Maximum resident set size, in kilobytes.
    uint64_t majflt;  ///< Number of major page faults (hard page faults).
    uint64_t inblock; ///< Number of block input operations.
    uint64_t oublock; ///< Number of block output operations.
};

/**
 * @brief Retrieves current memory usage information.
 * @note Browser builds return zeroed statistics.
 * @return A MemoryInfo struct containing memory statistics.
 */
MemoryInfo memoryInfo();

#ifdef BRISK_WINDOWS

/**
 * @brief Enum class representing various Windows 10 versions.
 */
enum class Windows10Version : uint32_t {
    _1507              = 10240, ///< Threshold release.
    _1511              = 10586, ///< Threshold 2 - November Update.
    _1607              = 14393, ///< Redstone - Anniversary Update.
    _1703              = 15063, ///< Redstone 2 - Creators Update.
    _1709              = 16299, ///< Redstone 3 - Fall Creators Update.
    _1803              = 17134, ///< Redstone 4 - April 2018 Update.
    _1809              = 17763, ///< Redstone 5 - October 2018 Update.
    _1903              = 18362, ///< 19H1 - May 2019 Update.
    _1909              = 18363, ///< 19H2 - November 2019 Update.
    _2004              = 19041, ///< 20H1 - May 2020 Update.
    _20H2              = 19042, ///< 20H2 - October 2020 Update.
    _21H1              = 19043, ///< 21H1 - May 2021 Update.
    _21H2              = 19044, ///< 21H2 - November 2021 Update.
    _22H2              = 19045, ///< 22H2 - 2022 Update.
    _19H1              = _1903,
    _19H2              = _1909,
    _20H1              = _2004,

    NovemberUpdate     = _1511, ///< Alias for the November Update.
    AnniversaryUpdate  = _1607, ///< Alias for the Anniversary Update.
    CreatorsUpdate     = _1703, ///< Alias for the Creators Update.
    FallCreatorsUpdate = _1709, ///< Alias for the Fall Creators Update.
};

/**
 * @brief Checks if the current OS is Windows.
 * @return True if the OS is Windows, false otherwise.
 */
constexpr bool isOsWindows() {
    return true;
}

/**
 * @brief Checks if the current OS version is Windows and matches the specified version.
 * @param major Major version number.
 * @param minor Minor version number.
 * @param build Build number.
 * @return True if the current OS version matches, false otherwise.
 */
inline bool isOsWindows(uint16_t major, uint16_t minor = 0, uint32_t build = 0) {
    return osVersion() >= OsVersion{ major, minor, build };
}

/**
 * @brief Checks if the current OS is Windows 10 and at least the specified version.
 * @param minVersion The minimum Windows 10 version to check against.
 * @return True if the current OS version is at least the specified Windows 10 version.
 */
inline bool isOsWindows10(Windows10Version minVersion = Windows10Version::_1507) {
    return osVersion() >= OsVersion{ 10, 0, static_cast<uint32_t>(minVersion) };
}

#else

/**
 * @brief Checks if the current OS is Windows.
 * @return Always false for non-Windows systems.
 */
constexpr bool isOsWindows() {
    return false;
}

/**
 * @brief Dummy function for non-Windows systems.
 * @param major Major version number (unused).
 * @param minor Minor version number (unused).
 * @param build Build number (unused).
 * @return Always false for non-Windows systems.
 */
constexpr bool isOsWindows(unsigned int major, unsigned int minor, unsigned int build) {
    return false;
}
#endif

} // namespace Brisk
