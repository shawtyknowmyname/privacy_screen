// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

namespace privacy_screen::win::display {

/// Blanks the local display while leaving the DWM framebuffer (and so
/// remote-capture APIs) untouched. All methods are idempotent and noexcept.
class screen_controller {
public:
    screen_controller()                                    = default;
    screen_controller(const screen_controller&)            = delete;
    screen_controller(screen_controller&&)                 = delete;
    screen_controller& operator=(const screen_controller&) = delete;
    screen_controller& operator=(screen_controller&&)      = delete;
    virtual ~screen_controller()                           = default;

    virtual bool blank_local() noexcept   = 0;
    virtual bool restore_local() noexcept = 0;

    [[nodiscard]] virtual bool is_blanked() const noexcept = 0;
};

} // namespace privacy_screen::win::display
