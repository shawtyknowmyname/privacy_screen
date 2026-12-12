// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/tray/tray_ui_impl.hpp"

#include "core/logging/log.hpp"
#include "platform/win/common/unicode.hpp"

#include <windowsx.h>

#include <cstring>
#include <string>

namespace privacy_screen::win::tray {

namespace {

void write_tip(NOTIFYICONDATAW& nid, std::wstring_view text) noexcept {
    const std::size_t max = (sizeof(nid.szTip) / sizeof(nid.szTip[0])) - 1;
    const std::size_t n   = (text.size() < max) ? text.size() : max;
    std::memcpy(nid.szTip, text.data(), n * sizeof(wchar_t));
    nid.szTip[n] = L'\0';
}

std::wstring tooltip_for(core::session_state state, std::string_view reason) {
    std::wstring tip = L"Privacy Screen - ";
    switch (state) {
        case core::session_state::idle:
            tip += L"idle";
            break;
        case core::session_state::arming:
            tip += L"arming";
            break;
        case core::session_state::active:
            tip += L"ACTIVE";
            break;
        case core::session_state::disarming:
            tip += L"disarming";
            break;
    }
    if (!reason.empty()) {
        tip += L" (";
        tip += utf8_to_wide(reason);
        tip += L")";
    }
    return tip;
}

} // namespace

tray_ui_impl::tray_ui_impl(HWND owner, HICON icon)
    : owner_(owner),
      icon_(icon) {}

tray_ui_impl::~tray_ui_impl() {
    remove();
}

bool tray_ui_impl::install(const bindings& b) {
    bindings_             = b;
    nid_.cbSize           = sizeof(nid_);
    nid_.hWnd             = owner_;
    nid_.uID              = tray_uid;
    nid_.uCallbackMessage = wm_tray_icon;
    nid_.hIcon            = icon_;

    const auto tip = tooltip_for(core::session_state::idle, {});
    write_tip(nid_, tip);

    installed_ = add_icon();
    if (!installed_) {
        core::logging::error("Tray icon could not be added");
    }
    return installed_;
}

bool tray_ui_impl::add_icon() noexcept {
    // `set_state` and `show_balloon` narrow `uFlags` for their updates, so the full set is
    // restored here.
    nid_.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    if (Shell_NotifyIconW(NIM_ADD, &nid_) == FALSE) {
        return false;
    }
    // Focus Assist silently drops balloons on pre-v4 notifications.
    nid_.uVersion = NOTIFYICON_VERSION_4;
    version_4_    = Shell_NotifyIconW(NIM_SETVERSION, &nid_) == TRUE;
    return true;
}

void tray_ui_impl::remove() noexcept {
    if (!installed_) {
        return;
    }
    Shell_NotifyIconW(NIM_DELETE, &nid_);
    installed_ = false;
}

void tray_ui_impl::on_taskbar_created() noexcept {
    installed_ = add_icon();
    if (!installed_) {
        core::logging::error("Tray icon could not be added back after Explorer restarted");
    }
}

void tray_ui_impl::set_state(core::session_state s, std::string_view reason) noexcept {
    // Kept even without an icon, so that one added back later shows the current state.
    const auto tip = tooltip_for(s, reason);
    write_tip(nid_, tip);
    if (!installed_) {
        return;
    }
    nid_.uFlags = NIF_TIP;
    Shell_NotifyIconW(NIM_MODIFY, &nid_);
}

void tray_ui_impl::show_balloon(std::string_view title, std::string_view body) noexcept {
    if (!installed_) {
        return;
    }

    const auto wtitle = utf8_to_wide(title);
    const auto wbody  = utf8_to_wide(body);

    constexpr std::size_t title_max = (sizeof(nid_.szInfoTitle) / sizeof(nid_.szInfoTitle[0])) - 1;
    constexpr std::size_t body_max  = (sizeof(nid_.szInfo) / sizeof(nid_.szInfo[0])) - 1;
    const std::size_t     title_n   = (wtitle.size() < title_max) ? wtitle.size() : title_max;
    const std::size_t     body_n    = (wbody.size() < body_max) ? wbody.size() : body_max;

    std::memcpy(nid_.szInfoTitle, wtitle.data(), title_n * sizeof(wchar_t));
    nid_.szInfoTitle[title_n] = L'\0';
    std::memcpy(nid_.szInfo, wbody.data(), body_n * sizeof(wchar_t));
    nid_.szInfo[body_n] = L'\0';

    nid_.uFlags      = NIF_INFO;
    nid_.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;

    if (Shell_NotifyIconW(NIM_MODIFY, &nid_) == FALSE) {
        core::logging::warning("Notification \"{}\" could not be shown", title);
    }

    // Later tooltip updates reuse `nid_`; without `NIF_INFO` they ignore the stale info buffers
    // instead of showing this balloon again.
    nid_.uFlags = NIF_TIP;
}

void tray_ui_impl::set_auto_detect_checked(bool on) noexcept {
    auto_detect_checked_ = on;
}

void tray_ui_impl::set_status_indicator_checked(bool on) noexcept {
    status_indicator_checked_ = on;
}

void tray_ui_impl::set_start_with_windows_checked(bool on) noexcept {
    start_with_windows_checked_ = on;
}

void tray_ui_impl::on_tray_message(WPARAM wparam, LPARAM lparam) noexcept {
    const UINT event = LOWORD(lparam);
    if (version_4_) {
        // Version 4 sends WM_CONTEXTMENU for a right-click and for the keyboard, next to the raw
        // mouse messages, so it alone opens the menu. Its anchor is the icon, not the cursor.
        if (event == WM_CONTEXTMENU) {
            show_context_menu(POINT{GET_X_LPARAM(wparam), GET_Y_LPARAM(wparam)});
        }
        return;
    }
    if (event == WM_RBUTTONUP) {
        POINT cursor{};
        GetCursorPos(&cursor);
        show_context_menu(cursor);
    }
}

bool tray_ui_impl::on_menu_command(UINT command_id) noexcept {
    try {
        switch (command_id) {
            case cmd_activate_now:
                if (bindings_.activate_now) {
                    bindings_.activate_now();
                }
                return true;
            case cmd_toggle_auto_detect:
                if (bindings_.toggle_auto_detect) {
                    bindings_.toggle_auto_detect();
                }
                return true;
            case cmd_toggle_status_indicator:
                if (bindings_.toggle_status_indicator) {
                    bindings_.toggle_status_indicator();
                }
                return true;
            case cmd_toggle_start_with_windows:
                if (bindings_.toggle_start_with_windows) {
                    bindings_.toggle_start_with_windows();
                }
                return true;
            case cmd_open_settings:
                if (bindings_.open_settings) {
                    bindings_.open_settings();
                }
                return true;
            case cmd_show_about:
                if (bindings_.show_about) {
                    bindings_.show_about();
                }
                return true;
            case cmd_quit:
                if (bindings_.quit) {
                    bindings_.quit();
                }
                return true;
            default:
                return false;
        }
    } catch (...) {
        return true;
    }
}

void tray_ui_impl::show_context_menu(POINT anchor) noexcept {
    HMENU menu = CreatePopupMenu();
    if (menu == nullptr) {
        return;
    }
    const auto flag_for = [](bool wired, bool checked) -> UINT {
        UINT f = MF_STRING;
        if (checked) {
            f |= MF_CHECKED;
        }
        if (!wired) {
            f |= MF_GRAYED | MF_DISABLED;
        }
        return f;
    };

    AppendMenuW(menu, flag_for(bindings_.activate_now != nullptr, false), cmd_activate_now,
                L"&Activate now");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, flag_for(bindings_.toggle_auto_detect != nullptr, auto_detect_checked_),
                cmd_toggle_auto_detect, L"Auto-detect remote sessions");
    AppendMenuW(menu,
                flag_for(bindings_.toggle_status_indicator != nullptr, status_indicator_checked_),
                cmd_toggle_status_indicator, L"Show status indicator");
    AppendMenuW(
        menu, flag_for(bindings_.toggle_start_with_windows != nullptr, start_with_windows_checked_),
        cmd_toggle_start_with_windows, L"Start with Windows");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, flag_for(bindings_.open_settings != nullptr, false), cmd_open_settings,
                L"&Settings...");
    AppendMenuW(menu, flag_for(bindings_.show_about != nullptr, false), cmd_show_about, L"&About");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, flag_for(bindings_.quit != nullptr, false), cmd_quit, L"E&xit");

    // A notification icon menu only closes on a click elsewhere if its owner is in the foreground,
    // and the next menu can vanish as soon as it opens unless a message follows this one.
    SetForegroundWindow(owner_);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_RIGHTALIGN, anchor.x, anchor.y, 0,
                   owner_, nullptr);
    PostMessageW(owner_, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

} // namespace privacy_screen::win::tray
