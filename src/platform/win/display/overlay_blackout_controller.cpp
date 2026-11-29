// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/overlay_blackout_controller.hpp"

#include <tlhelp32.h>

#include <wchar.h>

namespace privacy_screen::win::display {

namespace {

// WDA_EXCLUDEFROMCAPTURE requires Windows 10 2004; older SDKs lack the define.
#ifndef WDA_EXCLUDEFROMCAPTURE
constexpr DWORD k_wda_exclude_from_capture = 0x00000011;
#else
constexpr DWORD k_wda_exclude_from_capture = WDA_EXCLUDEFROMCAPTURE;
#endif

// SetWindowBand is exported from user32.dll but undeclared; resolve by name.
// ZBID_UIACCESS (undocumented value 2) renders above Alt+Tab, Task View and
// Start Menu, and is honoured for processes with TokenUIAccess=TRUE.
constexpr DWORD k_zbid_uiaccess = 2;
using set_window_band_fn = BOOL(WINAPI*)(HWND, HWND, DWORD);

set_window_band_fn resolve_set_window_band() noexcept {
    static set_window_band_fn cached = []() -> set_window_band_fn {
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        if (user32 == nullptr) {
            return nullptr;
        }
        return reinterpret_cast<set_window_band_fn>(GetProcAddress(user32, "SetWindowBand"));
    }();
    return cached;
}

} // namespace

LRESULT CALLBACK overlay_blackout_controller::wnd_proc(HWND hwnd, UINT msg,
                                                       WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ERASEBKGND: {
            // Solid black so there is no flash during resize.
            RECT rc{};
            GetClientRect(hwnd, &rc);
            const HBRUSH brush = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
            FillRect(reinterpret_cast<HDC>(wp), &rc, brush);
            return 1;
        }
        case WM_CLOSE:
            // Only destroy_overlay() may tear the window down.
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

overlay_blackout_controller::overlay_blackout_controller() = default;

overlay_blackout_controller::~overlay_blackout_controller() {
    destroy_overlay();
}

bool overlay_blackout_controller::ensure_class_registered() noexcept {
    if (class_registered_) {
        return true;
    }
    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = 0;
    wc.lpfnWndProc   = &overlay_blackout_controller::wnd_proc;
    wc.hInstance     = GetModuleHandleW(nullptr);
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = class_name_;

    const ATOM atom = RegisterClassExW(&wc);
    if (atom == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }
    class_registered_ = true;
    return true;
}

RECT overlay_blackout_controller::virtual_screen_bounds() noexcept {
    RECT r{};
    r.left   = GetSystemMetrics(SM_XVIRTUALSCREEN);
    r.top    = GetSystemMetrics(SM_YVIRTUALSCREEN);
    r.right  = r.left + GetSystemMetrics(SM_CXVIRTUALSCREEN);
    r.bottom = r.top  + GetSystemMetrics(SM_CYVIRTUALSCREEN);
    return r;
}

DWORD overlay_blackout_controller::current_dwm_pid() noexcept {
    DWORD my_session = 0;
    if (ProcessIdToSessionId(GetCurrentProcessId(), &my_session) == 0) {
        return 0;
    }

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return 0;
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);

    DWORD pid = 0;
    if (Process32FirstW(snap, &entry) != 0) {
        do {
            if (_wcsicmp(entry.szExeFile, L"dwm.exe") != 0) {
                continue;
            }
            DWORD entry_session = 0;
            if (ProcessIdToSessionId(entry.th32ProcessID, &entry_session) == 0) {
                continue;
            }
            if (entry_session == my_session) {
                pid = entry.th32ProcessID;
                break;
            }
        } while (Process32NextW(snap, &entry) != 0);
    }

    CloseHandle(snap);
    return pid;
}

void overlay_blackout_controller::apply_bounds() noexcept {
    if (overlay_ == nullptr) {
        return;
    }
    const RECT bounds = virtual_screen_bounds();
    SetWindowPos(overlay_,
                 HWND_TOPMOST,
                 bounds.left, bounds.top,
                 bounds.right - bounds.left, bounds.bottom - bounds.top,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void overlay_blackout_controller::apply_window_flags() noexcept {
    if (overlay_ == nullptr) {
        return;
    }
    // Re-apply: system events like display changes can clobber the styles.
    LONG_PTR ex = GetWindowLongPtrW(overlay_, GWL_EXSTYLE);
    ex |= WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_TOPMOST
        | WS_EX_NOACTIVATE;
    SetWindowLongPtrW(overlay_, GWL_EXSTYLE, ex);

    // WS_EX_LAYERED windows with unset layered attributes are undefined.
    SetLayeredWindowAttributes(overlay_, 0, 255, LWA_ALPHA);

    SetWindowDisplayAffinity(overlay_, k_wda_exclude_from_capture);
}

bool overlay_blackout_controller::create_overlay() noexcept {
    if (!ensure_class_registered()) {
        return false;
    }
    const RECT bounds = virtual_screen_bounds();

    overlay_ = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
        class_name_,
        L"privacy_screen_blackout",
        WS_POPUP,
        bounds.left, bounds.top,
        bounds.right - bounds.left, bounds.bottom - bounds.top,
        nullptr,
        nullptr,
        GetModuleHandleW(nullptr),
        nullptr);

    if (overlay_ == nullptr) {
        return false;
    }

    apply_window_flags();
    try_raise_to_uiaccess_band();
    ShowWindow(overlay_, SW_SHOWNOACTIVATE);
    last_dwm_pid_ = current_dwm_pid();
    return true;
}

void overlay_blackout_controller::try_raise_to_uiaccess_band() noexcept {
    if (overlay_ == nullptr) {
        return;
    }
    const auto set_window_band = resolve_set_window_band();
    if (set_window_band == nullptr) {
        return;
    }
    // Fails with ERROR_ACCESS_DENIED when the process lacks UIAccess; without
    // it the overlay stays in the normal topmost band (Alt+Tab/Start render above).
    (void)set_window_band(overlay_, nullptr, k_zbid_uiaccess);
}

void overlay_blackout_controller::destroy_overlay() noexcept {
    if (overlay_ != nullptr) {
        DestroyWindow(overlay_);
        overlay_ = nullptr;
    }
    last_dwm_pid_ = 0;
}

bool overlay_blackout_controller::blank_local() noexcept {
    if (blanked_.load(std::memory_order_acquire) && overlay_ != nullptr) {
        refresh();
        return true;
    }
    if (!create_overlay()) {
        return false;
    }
    blanked_.store(true, std::memory_order_release);
    return true;
}

bool overlay_blackout_controller::restore_local() noexcept {
    destroy_overlay();
    blanked_.store(false, std::memory_order_release);
    return true;
}

bool overlay_blackout_controller::is_blanked() const noexcept {
    return blanked_.load(std::memory_order_acquire);
}

void overlay_blackout_controller::refresh() noexcept {
    if (overlay_ == nullptr || !blanked_.load(std::memory_order_acquire)) {
        return;
    }

    apply_bounds();
    apply_window_flags();
    try_raise_to_uiaccess_band();

    // DWM-restart detection. `current_dwm_pid()` walks the full process
    // table (CreateToolhelp32Snapshot), so at the tick rate it would add
    // measurable CPU; a DWM restart is a rare, user-visible event, so a
    // 1-second probe cadence is more than enough.
    const auto now = clock::now();
    if (now - last_dwm_pid_probe_ >= std::chrono::seconds(1)) {
        last_dwm_pid_probe_ = now;

        // After a DWM restart the old affinity still reads as set but
        // has no effect; clear and re-set to actually arm it.
        const DWORD pid_now = current_dwm_pid();
        if (last_dwm_pid_ != 0 && pid_now != 0 && pid_now != last_dwm_pid_) {
            SetWindowDisplayAffinity(overlay_, 0);
            SetWindowDisplayAffinity(overlay_, k_wda_exclude_from_capture);
        }
        if (pid_now != 0) {
            last_dwm_pid_ = pid_now;
        }
    }
}

} // namespace privacy_screen::win::display
