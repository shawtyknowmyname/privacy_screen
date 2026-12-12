// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/display.hpp"

#include <windows.h>

#include <wil/resource.h>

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
/// Main-thread only (the thread that created the window).
class overlay_blackout_controller {
public:
    overlay_blackout_controller()  = default;
    ~overlay_blackout_controller() = default;

    overlay_blackout_controller(const overlay_blackout_controller&)            = delete;
    overlay_blackout_controller(overlay_blackout_controller&&)                 = delete;
    overlay_blackout_controller& operator=(const overlay_blackout_controller&) = delete;
    overlay_blackout_controller& operator=(overlay_blackout_controller&&)      = delete;

    /// Creates the window if it is missing, then re-applies its bounds, styles and capture
    /// affinity. Call it on every tick while the display is covered: creation fails while the
    /// process is out of USER objects, display changes reset the bounds and styles, and a DWM
    /// restart disarms the capture exclusion although win32k still reports it as set.
    core::display_report cover() noexcept;

    void uncover() noexcept;

    /// The overlay window while the display is covered, otherwise null.
    [[nodiscard]] HWND window() const noexcept {
        return overlay_.get();
    }

private:
    bool create_overlay() noexcept;
    void apply_window_flags() noexcept;
    void apply_bounds() noexcept;
    void rearm_after_dwm_restart() noexcept;

    using clock = std::chrono::steady_clock;

    wil::unique_hwnd  overlay_;
    bool              capture_excluded_ = false;
    DWORD             last_dwm_pid_     = 0;
    clock::time_point last_dwm_pid_probe_{};
};

} // namespace privacy_screen::win::display
