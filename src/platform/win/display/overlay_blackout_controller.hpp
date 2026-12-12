// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "platform/win/display/screen_controller.hpp"

#include <windows.h>

#include <chrono>

namespace privacy_screen::win::display {

/// Fullscreen topmost black click-through window excluded from screen capture.
///
/// WS_POPUP + WS_EX_TOPMOST + WS_EX_LAYERED + WS_EX_TRANSPARENT + WS_EX_TOOLWINDOW,
/// plus SetWindowDisplayAffinity(WDA_EXCLUDEFROMCAPTURE). Local user sees black;
/// DXGI Desktop Duplication / Graphics Capture (AnyDesk, RustDesk, OBS, ...) see
/// the real desktop. Click-through means there are no input hooks, so the tray
/// icon stays usable. RDP remotes the composed session and is handled upstream.
///
/// Z-order comes from the token: the window manager places topmost windows of
/// a process with TokenUIAccess in the UIAccess band, above Alt+Tab, Task View
/// and the Start menu. SetWindowBand is deliberately not used: outside the
/// shell it fails with ERROR_ACCESS_DENIED and leaks one USER object per call.
///
/// `refresh()` must run periodically while blanking is requested: it creates
/// the window if an earlier attempt failed, re-applies topology after display
/// changes, and re-arms the capture-exclusion flag after a DWM restart (win32k
/// still reports the old flag as set but it has no effect). `is_blanked()`
/// reports whether the window exists, not whether blanking was requested.
class overlay_blackout_controller final : public screen_controller {
public:
    overlay_blackout_controller();
    ~overlay_blackout_controller() override;

    overlay_blackout_controller(const overlay_blackout_controller&)            = delete;
    overlay_blackout_controller(overlay_blackout_controller&&)                 = delete;
    overlay_blackout_controller& operator=(const overlay_blackout_controller&) = delete;
    overlay_blackout_controller& operator=(overlay_blackout_controller&&)      = delete;

    bool blank_local() noexcept override;
    bool restore_local() noexcept override;
    [[nodiscard]] bool is_blanked() const noexcept override;

    /// Creates the window if it is missing, then re-applies topology and
    /// capture affinity. Main-thread only (the thread that created the window).
    void refresh() noexcept;

private:
    static constexpr wchar_t class_name_[] = L"privacy_screen_blackout_overlay";

    bool ensure_class_registered() noexcept;
    bool create_overlay() noexcept;
    void destroy_overlay() noexcept;
    void apply_window_flags() noexcept;
    void apply_bounds() noexcept;

    static DWORD current_dwm_pid() noexcept;
    static RECT virtual_screen_bounds() noexcept;

    static LRESULT CALLBACK wnd_proc(HWND, UINT, WPARAM, LPARAM);

    using clock = std::chrono::steady_clock;

    HWND              overlay_      = nullptr;
    DWORD             last_dwm_pid_ = 0;
    clock::time_point last_dwm_pid_probe_{};
    bool              blank_requested_  = false;
    bool              class_registered_ = false;
};

} // namespace privacy_screen::win::display
