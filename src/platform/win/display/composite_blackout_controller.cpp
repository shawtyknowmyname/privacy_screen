// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/composite_blackout_controller.hpp"

namespace privacy_screen::win::display {

composite_blackout_controller::composite_blackout_controller(backlight*                   backlight,
                                                             overlay_blackout_controller* overlay)
    : backlight_(backlight),
      overlay_(overlay) {}

core::display_report
composite_blackout_controller::reconcile(const core::display_target& target) noexcept {
    // Dimming is asked for first so the overlay appears on a dark backlight, and restoring last so
    // the backlight never lights the overlay.
    if (target.dimmed) {
        set_backlight(true);
    }
    core::display_report report;
    if (overlay_ != nullptr) {
        if (target.covered) {
            report = overlay_->cover();
        } else {
            overlay_->uncover();
        }
    }
    if (!target.dimmed) {
        set_backlight(false);
    }
    return report;
}

void composite_blackout_controller::invalidate() noexcept {
    // Only a backlight this controller dimmed is in doubt. Forgetting one it never touched would
    // make the next reconcile restore a saved level over the brightness the user chose.
    if (backlight_dimmed_ == true) {
        backlight_dimmed_.reset();
    }
}

void composite_blackout_controller::set_backlight(bool dimmed) noexcept {
    if (backlight_ == nullptr || backlight_dimmed_ == dimmed) {
        return;
    }
    backlight_dimmed_ = dimmed;
    if (dimmed) {
        backlight_->dim();
    } else {
        backlight_->restore();
    }
}

} // namespace privacy_screen::win::display
