// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "platform/win/common/background_worker.hpp"
#include "platform/win/display/backlight_device.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace privacy_screen::win::display {

/// Turns the backlight down for privacy mode and back up to where it was. The device is driven on
/// the background worker, so these calls return at once and a slow driver never holds up the
/// window thread; the owner waits on the worker where the result has to be in place, such as
/// before sleep or exit.
///
/// While the backlight is dimmed, the level to restore is kept under `recovery_key` in
/// `HKEY_CURRENT_USER`, so that a later start can bring back a backlight that a crash left dark.
///
/// Call on the owner's thread.
class backlight {
public:
    static constexpr const wchar_t* default_recovery_key = L"Software\\privacy_screen\\Recovery";

    backlight(background_worker& worker, std::unique_ptr<backlight_device> device,
              std::wstring recovery_key = default_recovery_key);

    backlight(const backlight&)            = delete;
    backlight(backlight&&)                 = delete;
    backlight& operator=(const backlight&) = delete;
    backlight& operator=(backlight&&)      = delete;
    ~backlight()                           = default;

    /// Remembers the current level and sets the backlight to 0. Called again while dimmed, it
    /// takes a level someone raised in the meantime as the one to restore.
    void dim() noexcept;

    /// Sets the backlight back to the level found before dimming. Does nothing if it was never
    /// dimmed.
    void restore() noexcept;

    /// Restores a backlight that an earlier run dimmed and never restored, if it is still at 0.
    /// Call at startup, before the first `dim`.
    void recover_from_unclean_exit() noexcept;

private:
    struct panel;

    enum class request : std::uint8_t {
        dim,
        restore,
        recover,
    };

    void send(request what) noexcept;

    background_worker&     worker_;
    std::shared_ptr<panel> panel_;
};

} // namespace privacy_screen::win::display
