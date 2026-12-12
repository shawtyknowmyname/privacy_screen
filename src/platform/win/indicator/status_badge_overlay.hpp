// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/status_indicator.hpp"

#include <windows.h>

#include <wil/resource.h>

#include <functional>
#include <string>

namespace privacy_screen::win::indicator {

/// Watermark badge at the top centre of the primary monitor, visible only in the captured frame:
/// it is not excluded from capture and stays right under the overlay, which hides it locally.
/// WS_POPUP + WS_EX_LAYERED + WS_EX_TRANSPARENT + WS_EX_TOOLWINDOW + WS_EX_TOPMOST +
/// WS_EX_NOACTIVATE. The text is the window title, which the paint handler reads.
class status_badge_overlay final : public core::ports::status_indicator {
public:
    /// `overlay_window` returns the window the badge has to stay under, or null if there is none.
    explicit status_badge_overlay(std::function<HWND()> overlay_window);
    ~status_badge_overlay() override = default;

    status_badge_overlay(const status_badge_overlay&)            = delete;
    status_badge_overlay(status_badge_overlay&&)                 = delete;
    status_badge_overlay& operator=(const status_badge_overlay&) = delete;
    status_badge_overlay& operator=(status_badge_overlay&&)      = delete;

    void reconcile(const core::badge_view& view) noexcept override;

private:
    bool create_badge(const std::string& text) noexcept;
    void destroy_badge() noexcept;
    void set_text(const std::string& text) noexcept;
    void place() noexcept;

    std::function<HWND()> overlay_window_;
    wil::unique_hwnd      window_;
    std::string           text_;
    RECT                  placed_{};
};

} // namespace privacy_screen::win::indicator
