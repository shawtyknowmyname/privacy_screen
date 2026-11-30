// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

namespace privacy_screen::win::startup {

/// User-scope autostart via a Scheduled Task registered under the current
/// user, configured to run with highest privileges at logon.
///
/// `is_enabled()` only checks that the task exists. The task's target
/// path is not verified; moving the exe requires toggling the setting
/// off and back on so the task picks up the new path.
class autostart {
public:
    [[nodiscard]] static bool is_enabled() noexcept;

    /// Creates (or replaces) the Scheduled Task when enabled is true,
    /// deletes it when false. Idempotent. Returns true on success.
    static bool set_enabled(bool enabled) noexcept;
};

} // namespace privacy_screen::win::startup
