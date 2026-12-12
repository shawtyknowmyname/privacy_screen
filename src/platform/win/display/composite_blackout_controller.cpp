// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/composite_blackout_controller.hpp"

namespace privacy_screen::win::display {

composite_blackout_controller::composite_blackout_controller(brightness_controller* brightness,
                                                             overlay_blackout_controller* overlay)
    : brightness_(brightness),
      overlay_(overlay) {}

bool composite_blackout_controller::blank_local() noexcept {
    // Dim first so the overlay comes up on an already-dark backlight.
    if (brightness_ != nullptr) {
        (void)brightness_->dim_to_black();
    }
    if (overlay_ != nullptr) {
        return overlay_->blank_local();
    }
    return false;
}

bool composite_blackout_controller::restore_local() noexcept {
    bool ok = true;
    // Overlay first so the restored backlight does not briefly illuminate it.
    if (overlay_ != nullptr) {
        ok = overlay_->restore_local() && ok;
    }
    if (brightness_ != nullptr) {
        (void)brightness_->restore();
    }
    return ok;
}

bool composite_blackout_controller::is_blanked() const noexcept {
    return overlay_ != nullptr && overlay_->is_blanked();
}

void composite_blackout_controller::refresh() noexcept {
    if (overlay_ != nullptr) {
        overlay_->refresh();
    }
}

} // namespace privacy_screen::win::display
