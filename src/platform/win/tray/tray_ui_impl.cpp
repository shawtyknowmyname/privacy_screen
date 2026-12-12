// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/tray/tray_ui_impl.hpp"

#include "core/logging/log.hpp"
#include "platform/win/common/unicode.hpp"
#include "product_info.h"

#include <windowsx.h>

#include <wil/resource.h>

#include <cstddef>
#include <cstring>
#include <utility>

namespace privacy_screen::win::tray {

namespace {

// Version 4 hides the standard tooltip unless an update asks for it, and every update replaces the
// flags of the one before.
constexpr UINT tooltip_flags = NIF_TIP | NIF_SHOWTIP;

template <std::size_t N>
void copy_truncated(wchar_t (&destination)[N], std::wstring_view text) noexcept {
    const std::size_t n = (text.size() < N - 1) ? text.size() : N - 1;
    std::memcpy(destination, text.data(), n * sizeof(wchar_t));
    destination[n] = L'\0';
}

} // namespace

tray_ui_impl::tray_ui_impl(HWND owner, HICON icon, shell_notify_fn notify)
    : owner_(owner),
      icon_(icon),
      notify_(notify) {
    nid_.cbSize           = sizeof(nid_);
    nid_.hWnd             = owner_;
    nid_.uID              = tray_uid;
    nid_.uCallbackMessage = wm_tray_icon;
    nid_.hIcon            = icon_;
    // Shown only until the first `render`.
    copy_truncated(nid_.szTip, PRIVACY_SCREEN_DISPLAY_NAME_W);
}

tray_ui_impl::~tray_ui_impl() {
    remove();
}

bool tray_ui_impl::install(command_handler on_command) {
    on_command_ = std::move(on_command);
    installed_  = add_icon();
    if (!installed_) {
        core::logging::error("Tray icon could not be added");
    }
    return installed_;
}

bool tray_ui_impl::add_icon() noexcept {
    // `render` and `send_balloon` narrow `uFlags` for their updates, so the full set is restored
    // here.
    nid_.uFlags = NIF_MESSAGE | NIF_ICON | tooltip_flags;
    // After a change of display scaling Explorer broadcasts "TaskbarCreated" but keeps its icons,
    // so adding ours again fails. An add that timed out may have gone through as well. Updating
    // the icon tells whether it is there.
    if (notify_(NIM_ADD, &nid_) == FALSE && notify_(NIM_MODIFY, &nid_) == FALSE) {
        return false;
    }
    // Focus Assist silently drops balloons on pre-v4 notifications.
    nid_.uVersion = NOTIFYICON_VERSION_4;
    version_4_    = notify_(NIM_SETVERSION, &nid_) == TRUE;

    if (std::exchange(balloon_pending_, false) && !send_balloon()) {
        core::logging::warning(
            "Notification \"{}\" could not be shown once the tray icon was added",
            wide_to_utf8(nid_.szInfoTitle));
    }
    return true;
}

void tray_ui_impl::remove() noexcept {
    if (!installed_) {
        return;
    }
    notify_(NIM_DELETE, &nid_);
    installed_ = false;
}

bool tray_ui_impl::reinstall() noexcept {
    installed_ = add_icon();
    return installed_;
}

void tray_ui_impl::render(const core::tray_view& view) noexcept {
    // Kept even without an icon, so that one added later shows the current view.
    view_ = view;
    copy_truncated(nid_.szTip, utf8_to_wide(view_.tooltip));
    if (!installed_) {
        return;
    }
    nid_.uFlags = tooltip_flags;
    notify_(NIM_MODIFY, &nid_);
}

void tray_ui_impl::show_balloon(std::string_view title, std::string_view body) noexcept {
    copy_truncated(nid_.szInfoTitle, utf8_to_wide(title));
    copy_truncated(nid_.szInfo, utf8_to_wide(body));
    // The icon is missing while the taskbar is not up yet at sign-in, which is also when the app
    // reports a hotkey it could not take. Only the last balloon waits, since it describes the
    // latest state.
    if (!installed_) {
        balloon_pending_ = true;
        return;
    }
    if (!send_balloon()) {
        core::logging::warning("Notification \"{}\" could not be shown", title);
    }
}

bool tray_ui_impl::send_balloon() noexcept {
    nid_.uFlags      = NIF_INFO | tooltip_flags;
    nid_.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;
    const bool sent  = notify_(NIM_MODIFY, &nid_) == TRUE;
    // Later tooltip updates reuse `nid_`; without `NIF_INFO` they ignore the stale info buffers
    // instead of showing this balloon again.
    nid_.uFlags = tooltip_flags;
    return sent;
}

void tray_ui_impl::on_tray_message(WPARAM wparam, LPARAM lparam) noexcept {
    const UINT event = LOWORD(lparam);
    if (version_4_) {
        // Version 4 sends `WM_CONTEXTMENU` for a right-click and for the keyboard, next to the raw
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
    if (command_id < first_command_id
        || command_id - first_command_id >= core::tray_command_count) {
        return false;
    }
    if (on_command_) {
        on_command_(static_cast<core::tray_command>(command_id - first_command_id));
    }
    return true;
}

void tray_ui_impl::show_context_menu(POINT anchor) noexcept {
    const wil::unique_hmenu menu{CreatePopupMenu()};
    if (!menu) {
        return;
    }
    for (const auto& item : view_.menu) {
        if (!item.command.has_value()) {
            AppendMenuW(menu.get(), MF_SEPARATOR, 0, nullptr);
            continue;
        }
        const UINT flags = MF_STRING | (item.checked ? MF_CHECKED : MF_UNCHECKED);
        const UINT id    = first_command_id + std::to_underlying(*item.command);
        AppendMenuW(menu.get(), flags, id, utf8_to_wide(item.label).c_str());
    }

    // A notification icon menu only closes on a click elsewhere if its owner is in the foreground,
    // and the next menu can vanish as soon as it opens unless a message follows this one.
    SetForegroundWindow(owner_);
    TrackPopupMenu(menu.get(), TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_RIGHTALIGN, anchor.x,
                   anchor.y, 0, owner_, nullptr);
    PostMessageW(owner_, WM_NULL, 0, 0);
}

} // namespace privacy_screen::win::tray
