// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cstdint>

namespace privacy_screen::win::display {

/// Optional backlight dimming via WMI; no-op on hardware without WmiMonitorBrightness.
///
/// Main-thread only: COM is initialised and released on the constructing thread.
class brightness_controller {
public:
    brightness_controller();
    ~brightness_controller();

    brightness_controller(const brightness_controller&)            = delete;
    brightness_controller(brightness_controller&&)                 = delete;
    brightness_controller& operator=(const brightness_controller&) = delete;
    brightness_controller& operator=(brightness_controller&&)      = delete;

    [[nodiscard]] bool is_supported() const noexcept { return supported_; }

    /// Saves the current brightness and sets backlight to 0.
    bool dim_to_black() noexcept;

    /// Restores the saved brightness (or 80 % if nothing was saved).
    bool restore() noexcept;

private:
    bool          initialise_wmi() noexcept;
    void          release_wmi() noexcept;
    [[nodiscard]] std::int32_t query_current_brightness() noexcept;
    bool          call_set_brightness(std::uint32_t level,
                                      std::uint32_t timeout_seconds) noexcept;

    bool         com_initialised_ = false;
    bool         supported_       = false;
    std::int32_t saved_level_     = -1;

    // Void pointers so the public header does not drag in wbemidl.h.
    void* locator_  = nullptr;
    void* services_ = nullptr;
};

} // namespace privacy_screen::win::display
