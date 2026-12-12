// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace privacy_screen::core {

/// A process running in the user's session.
struct process_entry {
    std::uint32_t pid = 0;
    std::string   name; ///< executable file name as Windows reports it, e.g. "AnyDesk.exe"

    friend bool operator==(const process_entry&, const process_entry&) = default;
};

/// A top-level window on the user's desktop, hidden ones included.
struct window_entry {
    std::uint32_t owner_pid = 0;
    std::string   class_name;

    friend bool operator==(const window_entry&, const window_entry&) = default;
};

/// One view of the user's session, taken at once so that every detection rule judges the same
/// moment.
struct system_snapshot {
    /// The session itself is a Remote Desktop session rather than the one on the local console.
    bool                       remote_session = false;
    std::vector<process_entry> processes;
    std::vector<window_entry>  windows;
};

} // namespace privacy_screen::core
