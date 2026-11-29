// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

namespace privacy_screen::win::startup {

/// User-scope autostart via
/// `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`.
///
/// `set_enabled(true)` writes the current exe's absolute path under
/// the value name `privacy_screen`. `is_enabled()` returns true only
/// when the stored value points at the running binary; a moved or
/// renamed exe shows as disabled until the user toggles the value
/// again.
class autostart {
public:
    [[nodiscard]] static bool is_enabled() noexcept;

    /// Writes or deletes the Run-key value. Returns true on success.
    static bool set_enabled(bool enabled) noexcept;
};

} // namespace privacy_screen::win::startup
