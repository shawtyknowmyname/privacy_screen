// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

namespace privacy_screen::win::startup {

/// User-scope autostart via a Scheduled Task registered under the current
/// user, configured to run with highest privileges at logon.
///
/// `is_enabled()` only checks that the task exists. `refresh()` points an
/// existing task at the running exe, so a moved exe is picked up on its next
/// start.
class autostart {
public:
    [[nodiscard]] static bool is_enabled() noexcept;

    /// Creates (or replaces) the Scheduled Task when enabled is true,
    /// deletes it when false. Idempotent. Returns true on success.
    static bool set_enabled(bool enabled) noexcept;

    /// Registers the task again if it exists, so that it starts this exe with
    /// the current task settings. Returns whether autostart is enabled.
    [[nodiscard]] static bool refresh() noexcept;
};

} // namespace privacy_screen::win::startup
