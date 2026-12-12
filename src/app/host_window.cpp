// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "app/host_window.hpp"

#include "core/logging/log.hpp"
#include "platform/win/common/hresult.hpp"
#include "platform/win/tray/tray_ui_impl.hpp"

#include <utility>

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

    if (auto subscribed = win::system::subscribe_to_session_changes(window->handle())) {
        window->session_notification_ = std::move(*subscribed);
    } else {
        core::logging::warning("Lock and remote connection changes will not be seen ({})",
                               win::hresult_text{subscribed.error()});
    }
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
        session_notification_.reset();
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

    // The default procedure still gives each of these messages the reply Windows expects.
    if (const auto event = win::system::translate_system_message(message, wparam)) {
        handler_->on_system_event(*event);
        return message_window::handle_message(message, wparam, lparam);
    }

    switch (message) {
        case win::tray::tray_ui_impl::wm_tray_icon:
            handler_->on_tray_message(wparam, lparam);
            return 0;

        case worker_results_message:
            handler_->on_worker_results();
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
