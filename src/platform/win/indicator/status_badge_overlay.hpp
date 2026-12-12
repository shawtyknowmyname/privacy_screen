// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/status_indicator.hpp"

#include <windows.h>

namespace privacy_screen::win::indicator {

/// Watermark badge visible only in the captured frame (not capture-excluded,
/// not raised into the UIAccess band). WS_POPUP + WS_EX_LAYERED +
/// WS_EX_TRANSPARENT + WS_EX_TOOLWINDOW + WS_EX_TOPMOST + WS_EX_NOACTIVATE.
/// `set_enabled(false)` tears down any displayed badge and makes `show()` a no-op.
class status_badge_overlay final : public core::ports::status_indicator {
public:
    status_badge_overlay();
    ~status_badge_overlay() override;

    status_badge_overlay(const status_badge_overlay&)            = delete;
    status_badge_overlay(status_badge_overlay&&)                 = delete;
    status_badge_overlay& operator=(const status_badge_overlay&) = delete;
    status_badge_overlay& operator=(status_badge_overlay&&)      = delete;

    void               set_enabled(bool enabled) noexcept override;
    [[nodiscard]] bool is_enabled() const noexcept override;

    void show(core::session_state s) noexcept override;
    void hide() noexcept override;

private:
    static constexpr wchar_t class_name_[] = L"privacy_screen_status_badge";
    static constexpr int     width_px_     = 260;
    static constexpr int     height_px_    = 44;
    static constexpr int     margin_px_    = 20;
    static constexpr int     corner_px_    = 10;

    bool ensure_class_registered() noexcept;
    bool create_badge() noexcept;
    void destroy_badge() noexcept;
    void position_at_top_center() noexcept;

    static LRESULT CALLBACK wnd_proc(HWND, UINT, WPARAM, LPARAM);

    HWND overlay_          = nullptr;
    bool class_registered_ = false;
    bool enabled_          = true;
    bool shown_            = false;
};

} // namespace privacy_screen::win::indicator
