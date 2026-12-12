// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/screen_controller.hpp"
#include "platform/win/display/brightness_controller.hpp"
#include "platform/win/display/overlay_blackout_controller.hpp"

namespace privacy_screen::win::display {

/// Runs the capture-excluded overlay and, where available, drops the backlight.
///
/// Both collaborators are non-owning; the composition root owns their lifetime.
class composite_blackout_controller final : public core::ports::screen_controller {
public:
    composite_blackout_controller(brightness_controller*       brightness,
                                  overlay_blackout_controller* overlay);

    bool               blank_local() noexcept override;
    bool               restore_local() noexcept override;
    [[nodiscard]] bool is_blanked() const noexcept override;

    /// Delegated to the overlay; call periodically while blanked to catch
    /// DWM restart and display-topology changes.
    void refresh() noexcept;

private:
    brightness_controller*       brightness_;
    overlay_blackout_controller* overlay_;
};

} // namespace privacy_screen::win::display
