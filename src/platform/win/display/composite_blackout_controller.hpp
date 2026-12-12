// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/screen_controller.hpp"
#include "platform/win/display/brightness_controller.hpp"
#include "platform/win/display/overlay_blackout_controller.hpp"

#include <optional>

namespace privacy_screen::win::display {

/// Runs the capture-excluded overlay and, where available, drops the backlight.
///
/// Both collaborators are non-owning; the composition root owns their lifetime.
class composite_blackout_controller final : public core::ports::screen_controller {
public:
    composite_blackout_controller(brightness_controller*       brightness,
                                  overlay_blackout_controller* overlay);

    core::display_report reconcile(const core::display_target& target) noexcept override;
    void                 invalidate() noexcept override;

private:
    void set_backlight(bool dimmed) noexcept;

    brightness_controller*       brightness_;
    overlay_blackout_controller* overlay_;

    // What the backlight was last set to. Empty when a call that pumped messages may have
    // overtaken it, so that the next reconcile sets it again.
    std::optional<bool> backlight_dimmed_ = false;

    bool reconciling_ = false;
};

} // namespace privacy_screen::win::display
