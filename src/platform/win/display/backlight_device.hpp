// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cstdint>
#include <optional>

namespace privacy_screen::win::display {

/// A display backlight that software can read and set, in percent. Calls may block, so they run on
/// the background worker.
class backlight_device {
public:
    backlight_device()                                   = default;
    backlight_device(const backlight_device&)            = delete;
    backlight_device(backlight_device&&)                 = delete;
    backlight_device& operator=(const backlight_device&) = delete;
    backlight_device& operator=(backlight_device&&)      = delete;
    virtual ~backlight_device()                          = default;

    /// Empty when there is no adjustable backlight, as on most desktop monitors, or when it could
    /// not be read.
    [[nodiscard]] virtual std::optional<std::uint8_t> level() noexcept = 0;

    virtual bool set_level(std::uint8_t percent) noexcept = 0;
};

} // namespace privacy_screen::win::display
