// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace privacy_screen::core {

/// Operating mode. manual: hotkey/tray only. auto_remote: follows the
/// detector with debounce. always_on: active until the user releases.
enum class operation_mode : std::uint8_t {
    manual      = 0,
    auto_remote = 1,
    always_on   = 2,
};

/// The longest delay the settings dialog accepts, in milliseconds.
inline constexpr std::uint32_t max_delay_ms = 300'000;

/// Entire user-visible configuration surface.
///
/// `settings_service` merges the changes made in the settings dialog field by field, so a new field
/// needs a line there as well.
struct settings {
    operation_mode mode = operation_mode::auto_remote;

    struct auto_detect {
        std::uint32_t activate_delay_ms   = 1500;
        std::uint32_t deactivate_delay_ms = 1500;

        // Only session-scoped process names; always-running host services
        // belong on their own dedicated detectors instead.
        std::vector<std::string> processes = {
            "remoting_desktop.exe",
            "parsecd.exe",
            "MeshAgent.exe",
            "winvnc.exe",
        };

        bool operator==(const auto_detect&) const = default;
    } auto_detect;

    /// How long the arming and disarming states last; independent of the
    /// auto-detect debounce.
    struct transition_settings {
        std::uint32_t arming_ms    = 300;
        std::uint32_t disarming_ms = 300;

        bool operator==(const transition_settings&) const = default;
    } transitions;

    struct indicator_settings {
        bool enabled = true;

        bool operator==(const indicator_settings&) const = default;
    } indicator;

    struct startup_settings {
        /// Mirrors the autostart port, which is the only record of it.
        bool start_with_windows = false;

        bool operator==(const startup_settings&) const = default;
    } startup;

    bool operator==(const settings&) const = default;
};

} // namespace privacy_screen::core
