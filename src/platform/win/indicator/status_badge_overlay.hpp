// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/status_indicator.hpp"

#include <windows.h>

#include <wil/resource.h>

namespace privacy_screen::win::indicator {

/// Watermark badge visible only in the captured frame (not capture-excluded,
/// not raised into the UIAccess band). WS_POPUP + WS_EX_LAYERED +
/// WS_EX_TRANSPARENT + WS_EX_TOOLWINDOW + WS_EX_TOPMOST + WS_EX_NOACTIVATE.
/// `set_enabled(false)` tears down any displayed badge and makes `show()` a no-op.
class status_badge_overlay final : public core::ports::status_indicator {
public:
    status_badge_overlay()           = default;
    ~status_badge_overlay() override = default;

    status_badge_overlay(const status_badge_overlay&)            = delete;
    status_badge_overlay(status_badge_overlay&&)                 = delete;
    status_badge_overlay& operator=(const status_badge_overlay&) = delete;
    status_badge_overlay& operator=(status_badge_overlay&&)      = delete;

    void               set_enabled(bool enabled) noexcept override;
    [[nodiscard]] bool is_enabled() const noexcept override;

    void show(core::session_state s) noexcept override;
    void hide() noexcept override;

private:
    bool create_badge() noexcept;
    void destroy_badge() noexcept;
    void position_at_top_center() noexcept;

    wil::unique_hwnd window_;
    bool             enabled_ = true;
    bool             shown_   = false;
};

} // namespace privacy_screen::win::indicator
