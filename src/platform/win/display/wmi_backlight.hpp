// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "platform/win/display/backlight_device.hpp"

namespace privacy_screen::win::display {

/// The built-in panel's backlight through the `WmiMonitorBrightness` classes, which laptop
/// drivers provide. Each call connects to WMI anew, so a panel that comes and goes with a docking
/// station or a closed lid is seen as it is now. Needs COM initialised on the calling thread.
class wmi_backlight final : public backlight_device {
public:
    [[nodiscard]] std::optional<std::uint8_t> level() noexcept override;
    bool                                      set_level(std::uint8_t percent) noexcept override;
};

} // namespace privacy_screen::win::display
