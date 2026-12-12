// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/overlay_blackout_controller.hpp"

#include "platform/win/common/window_class.hpp"
#include "platform/win/display/dwm_process.hpp"

namespace privacy_screen::win::display {

namespace {

// WDA_EXCLUDEFROMCAPTURE requires Windows 10 2004; older SDKs lack the define.
#ifndef WDA_EXCLUDEFROMCAPTURE
constexpr DWORD k_wda_exclude_from_capture = 0x00000011;
#else
constexpr DWORD k_wda_exclude_from_capture = WDA_EXCLUDEFROMCAPTURE;
#endif

constexpr wchar_t class_name[] = L"privacy_screen_blackout_overlay";

LRESULT CALLBACK overlay_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_ERASEBKGND: {
            // Solid black so there is no flash during resize.
            RECT rc{};
            GetClientRect(window, &rc);
            const HBRUSH brush = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
            FillRect(reinterpret_cast<HDC>(wparam), &rc, brush);
            return 1;
        }
        case WM_CLOSE:
            // Only destroy_overlay() may tear the window down.
            return 0;
        default:
            break;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

bool register_overlay_class() noexcept {
    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = &overlay_procedure;
    wc.hInstance     = GetModuleHandleW(nullptr);
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = class_name;
    return register_window_class(wc).has_value();
}

RECT virtual_screen_bounds() noexcept {
    RECT r{};
    r.left   = GetSystemMetrics(SM_XVIRTUALSCREEN);
    r.top    = GetSystemMetrics(SM_YVIRTUALSCREEN);
    r.right  = r.left + GetSystemMetrics(SM_CXVIRTUALSCREEN);
    r.bottom = r.top + GetSystemMetrics(SM_CYVIRTUALSCREEN);
    return r;
}

} // namespace

void overlay_blackout_controller::apply_bounds() noexcept {
    const RECT bounds = virtual_screen_bounds();
    SetWindowPos(overlay_.get(), HWND_TOPMOST, bounds.left, bounds.top, bounds.right - bounds.left,
                 bounds.bottom - bounds.top, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void overlay_blackout_controller::apply_window_flags() noexcept {
    // Re-apply: system events like display changes can clobber the styles.
    LONG_PTR ex = GetWindowLongPtrW(overlay_.get(), GWL_EXSTYLE);
    ex |= WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE;
    SetWindowLongPtrW(overlay_.get(), GWL_EXSTYLE, ex);

    // WS_EX_LAYERED windows with unset layered attributes are undefined.
    SetLayeredWindowAttributes(overlay_.get(), 0, 255, LWA_ALPHA);

    capture_excluded_ =
        SetWindowDisplayAffinity(overlay_.get(), k_wda_exclude_from_capture) != FALSE;
}

void overlay_blackout_controller::rearm_after_dwm_restart() noexcept {
    // The PID lookup enumerates the session's processes, too costly for every tick; a DWM restart
    // is a rare, user-visible event, so a 1-second probe cadence is more than enough.
    const auto now = clock::now();
    if (now - last_dwm_pid_probe_ < std::chrono::seconds(1)) {
        return;
    }
    last_dwm_pid_probe_ = now;

    // After a DWM restart the old affinity still reads as set but has no effect; clearing it first
    // makes the next call actually arm it.
    const DWORD pid_now = current_session_dwm_pid();
    if (last_dwm_pid_ != 0 && pid_now != 0 && pid_now != last_dwm_pid_) {
        SetWindowDisplayAffinity(overlay_.get(), 0);
        capture_excluded_ =
            SetWindowDisplayAffinity(overlay_.get(), k_wda_exclude_from_capture) != FALSE;
    }
    if (pid_now != 0) {
        last_dwm_pid_ = pid_now;
    }
}

bool overlay_blackout_controller::create_overlay() noexcept {
    if (!register_overlay_class()) {
        return false;
    }
    const RECT bounds = virtual_screen_bounds();

    overlay_.reset(CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
        class_name, L"privacy_screen_blackout", WS_POPUP, bounds.left, bounds.top,
        bounds.right - bounds.left, bounds.bottom - bounds.top, nullptr, nullptr,
        GetModuleHandleW(nullptr), nullptr));
    if (!overlay_) {
        return false;
    }

    apply_window_flags();
    ShowWindow(overlay_.get(), SW_SHOWNOACTIVATE);
    last_dwm_pid_ = current_session_dwm_pid();
    return true;
}

core::display_report overlay_blackout_controller::cover() noexcept {
    if (!overlay_) {
        if (!create_overlay()) {
            return {};
        }
    } else {
        apply_bounds();
        apply_window_flags();
        rearm_after_dwm_restart();
    }
    return {.covered = true, .capture_excluded = capture_excluded_};
}

void overlay_blackout_controller::uncover() noexcept {
    overlay_.reset();
    capture_excluded_ = false;
    last_dwm_pid_     = 0;
}

} // namespace privacy_screen::win::display
