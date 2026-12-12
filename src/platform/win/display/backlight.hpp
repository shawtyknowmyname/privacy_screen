// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "platform/win/common/background_worker.hpp"
#include "platform/win/display/backlight_device.hpp"

#include <memory>

namespace privacy_screen::win::display {

/// Turns the backlight down for privacy mode and back up to where it was. The device is driven on
/// the background worker, so these calls return at once and a slow driver never holds up the
/// window thread; the owner waits on the worker where the result has to be in place, such as
/// before sleep or exit.
///
/// Call on the owner's thread.
class backlight {
public:
    backlight(background_worker& worker, std::unique_ptr<backlight_device> device);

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

private:
    struct panel;

    void send(bool dimmed) noexcept;

    background_worker&     worker_;
    std::shared_ptr<panel> panel_;
};

} // namespace privacy_screen::win::display
