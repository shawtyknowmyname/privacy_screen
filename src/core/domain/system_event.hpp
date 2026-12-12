// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cstdint>
#include <string_view>

namespace privacy_screen::core {

/// Changes to the user's session, the power state and the display layout that can leave the
/// screen exposed or the blackout misplaced.
///
/// `session_ending` means a log-off or shutdown is going ahead, and the process may be terminated
/// soon after it is handled.
enum class system_event : std::uint8_t {
    session_locked       = 0,
    session_unlocked     = 1,
    console_connected    = 2,
    console_disconnected = 3,
    remote_connected     = 4,
    remote_disconnected  = 5,
    suspending           = 6,
    resumed              = 7,
    session_ending       = 8,
    display_changed      = 9,
};

[[nodiscard]] constexpr std::string_view to_string(system_event event) noexcept {
    switch (event) {
        case system_event::session_locked:
            return "session_locked";
        case system_event::session_unlocked:
            return "session_unlocked";
        case system_event::console_connected:
            return "console_connected";
        case system_event::console_disconnected:
            return "console_disconnected";
        case system_event::remote_connected:
            return "remote_connected";
        case system_event::remote_disconnected:
            return "remote_disconnected";
        case system_event::suspending:
            return "suspending";
        case system_event::resumed:
            return "resumed";
        case system_event::session_ending:
            return "session_ending";
        case system_event::display_changed:
            return "display_changed";
    }
    return "unknown";
}

} // namespace privacy_screen::core
