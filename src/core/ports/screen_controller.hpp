// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/display.hpp"

namespace privacy_screen::core::ports {

/// Blanks the local display while leaving what remote capture sees untouched.
class screen_controller {
public:
    screen_controller()                                    = default;
    screen_controller(const screen_controller&)            = delete;
    screen_controller(screen_controller&&)                 = delete;
    screen_controller& operator=(const screen_controller&) = delete;
    screen_controller& operator=(screen_controller&&)      = delete;
    virtual ~screen_controller()                           = default;

    /// Brings the display to `target` and reports what is in place. Meant to be called on every
    /// tick: it retries what failed and re-applies what Windows can undo, such as the overlay's
    /// bounds and its capture exclusion. A call made from inside another, while a COM call pumps
    /// messages, leaves the display at its own target; the outer call may then overshoot, and the
    /// next call corrects it.
    virtual display_report reconcile(const display_target& target) noexcept = 0;

    /// Something other than this controller may have brightened a dimmed backlight, such as the
    /// firmware on resume or the user on the lock screen; the next reconcile dims it again.
    virtual void invalidate() noexcept = 0;
};

} // namespace privacy_screen::core::ports
