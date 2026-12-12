// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/detection_state.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace privacy_screen::core {

/// The kind of remote access a detection rule recognises.
enum class remote_tool : std::uint8_t {
    remote_desktop  = 0, ///< the session itself is a Windows Remote Desktop session
    anydesk         = 1,
    rustdesk        = 2,
    teamviewer      = 3,
    watched_process = 4, ///< a process named in the user's watch list is running
};

[[nodiscard]] constexpr std::string_view to_string(remote_tool tool) noexcept {
    switch (tool) {
        case remote_tool::remote_desktop:
            return "Remote Desktop";
        case remote_tool::anydesk:
            return "AnyDesk";
        case remote_tool::rustdesk:
            return "RustDesk";
        case remote_tool::teamviewer:
            return "TeamViewer";
        case remote_tool::watched_process:
            return "watched process";
    }
    return "unknown";
}

/// A remote session a detection rule found.
struct detected_session {
    remote_tool tool = remote_tool::watched_process;

    /// What gave the session away, for the log: a window class, a process count, or for
    /// `watched_process` the executable name, which the user knows from their own watch list.
    std::string evidence;

    friend bool operator==(const detected_session&, const detected_session&) = default;
};

/// The verdict on one look at the system.
struct detection {
    detection_state state = detection_state::unknown;

    /// Set exactly when `state` is `remote_active`.
    std::optional<detected_session> session;

    friend bool operator==(const detection&, const detection&) = default;
};

} // namespace privacy_screen::core
