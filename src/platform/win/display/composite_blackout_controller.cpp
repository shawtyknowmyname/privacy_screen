// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/composite_blackout_controller.hpp"

#include <utility>

namespace privacy_screen::win::display {

composite_blackout_controller::composite_blackout_controller(brightness_controller* brightness,
                                                             overlay_blackout_controller* overlay)
    : brightness_(brightness),
      overlay_(overlay) {}

core::display_report
composite_blackout_controller::reconcile(const core::display_target& target) noexcept {
    const bool nested = std::exchange(reconciling_, true);

    // Dimming comes first so the overlay appears on a dark backlight, and restoring comes last so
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

    if (nested) {
        // The outer call is still inside a brightness call, which can finish after this one and
        // undo what it set.
        backlight_dimmed_.reset();
    } else {
        reconciling_ = false;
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
    if (brightness_ == nullptr || backlight_dimmed_ == dimmed) {
        return;
    }
    // Recorded before the call, which pumps messages, so that a reconcile from inside it does not
    // repeat it.
    backlight_dimmed_ = dimmed;
    if (dimmed) {
        (void)brightness_->dim_to_black();
    } else {
        (void)brightness_->restore();
    }
}

} // namespace privacy_screen::win::display
