// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "app/host_window.hpp"

#include "core/logging/log.hpp"
#include "platform/win/common/hresult.hpp"
#include "platform/win/tray/tray_ui_impl.hpp"

namespace privacy_screen::app {

namespace {

constexpr UINT_PTR tick_timer_id    = 1;
constexpr UINT     tick_interval_ms = 100;

// Explorer broadcasts this message after it restarts. Without a new `NIM_ADD` the tray icon stays
// missing for the rest of the session. The process runs elevated and Explorer does not, so UIPI
// drops the broadcast unless the window lets it through.
UINT listen_for_taskbar_created(HWND window) noexcept {
    const UINT message = RegisterWindowMessageW(L"TaskbarCreated");
    if (message == 0
        || ChangeWindowMessageFilterEx(window, message, MSGFLT_ALLOW, nullptr) == FALSE) {
        core::logging::warning("The tray icon will not come back after Explorer restarts ({})",
                               win::hresult_text{win::last_error_hresult()});
    }
    return message;
}

} // namespace

std::expected<std::unique_ptr<host_window>, HRESULT> host_window::create(HICON icon) {
    const creation params{
        .class_name = L"privacy_screen_message_window",
        .title      = L"privacy_screen",
        .style      = WS_POPUP,
        .ex_style   = WS_EX_TOOLWINDOW,
        .icon       = icon,
    };

    std::unique_ptr<host_window> window{new host_window()};
    if (const auto created = window->message_window::create(params); !created) {
        return std::unexpected(created.error());
    }

    window->taskbar_created_message_ = listen_for_taskbar_created(window->handle());
    return window;
}

bool host_window::start_ticking() noexcept {
    return SetTimer(handle(), tick_timer_id, tick_interval_ms, nullptr) != 0;
}

LRESULT host_window::handle_message(UINT message, WPARAM wparam, LPARAM lparam) noexcept {
    if (message == WM_DESTROY) {
        if (handler_ != nullptr) {
            handler_->on_shutdown();
        }
        KillTimer(handle(), tick_timer_id);
        PostQuitMessage(0);
        return 0;
    }
    if (handler_ == nullptr) {
        return message_window::handle_message(message, wparam, lparam);
    }

    if (taskbar_created_message_ != 0 && message == taskbar_created_message_) {
        handler_->on_taskbar_created();
        return 0;
    }

    switch (message) {
        case win::tray::tray_ui_impl::wm_tray_icon:
            handler_->on_tray_message(lparam);
            return 0;

        case WM_COMMAND:
            if (handler_->on_menu_command(LOWORD(wparam))) {
                return 0;
            }
            break;

        case WM_HOTKEY:
            handler_->on_hotkey(static_cast<std::uint16_t>(wparam));
            return 0;

        case WM_TIMER:
            if (wparam == tick_timer_id) {
                handler_->on_tick();
                return 0;
            }
            break;

        default:
            break;
    }
    return message_window::handle_message(message, wparam, lparam);
}

} // namespace privacy_screen::app
