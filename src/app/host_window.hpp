// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/system_event.hpp"
#include "platform/win/common/message_window.hpp"
#include "platform/win/system/os_events.hpp"

#include <windows.h>

#include <cstdint>
#include <expected>
#include <memory>

namespace privacy_screen::app {

/// Hidden window that receives the app's timer, hotkey, tray, shell, session, power and display
/// messages and passes them to a `handler`. Closing it ends the message loop.
///
/// A top-level window rather than a message-only one, because `HWND_MESSAGE` windows never
/// receive broadcasts such as `TaskbarCreated`, `WM_ENDSESSION` or `WM_DISPLAYCHANGE`.
/// `WS_EX_TOOLWINDOW` keeps it out of Alt+Tab.
class host_window final : public win::message_window {
public:
    /// What the app does with the messages. Called on the thread that runs the message loop.
    class handler {
    public:
        handler()                          = default;
        handler(const handler&)            = delete;
        handler(handler&&)                 = delete;
        handler& operator=(const handler&) = delete;
        handler& operator=(handler&&)      = delete;
        virtual ~handler()                 = default;

        virtual void on_tick() noexcept                                     = 0;
        virtual void on_hotkey(std::uint16_t id) noexcept                   = 0;
        virtual void on_tray_message(WPARAM wparam, LPARAM lparam) noexcept = 0;
        virtual bool on_menu_command(UINT command_id) noexcept              = 0;
        virtual void on_taskbar_created() noexcept                          = 0;

        /// The background worker has results waiting (`worker_results_message`).
        virtual void on_worker_results() noexcept = 0;

        /// Runs before the message is answered, so for `suspending` and `session_ending` the work
        /// is done before Windows goes ahead.
        virtual void on_system_event(core::system_event event) noexcept = 0;

        /// The window is being destroyed and the message loop is about to end.
        virtual void on_shutdown() noexcept = 0;
    };

    /// What the background worker posts here when it has results for the window thread.
    static constexpr UINT worker_results_message = WM_APP + 2;

    [[nodiscard]] static std::expected<std::unique_ptr<host_window>, HRESULT> create(HICON icon);

    /// Messages are ignored until a handler is attached. `target` must stay valid while the message
    /// loop runs.
    void attach(handler& target) noexcept {
        handler_ = &target;
    }

    /// Starts the periodic `on_tick`. Returns false if Windows refused the timer.
    bool start_ticking() noexcept;

private:
    host_window() = default;

    LRESULT handle_message(UINT message, WPARAM wparam, LPARAM lparam) noexcept override;

    handler*                                 handler_                 = nullptr;
    UINT                                     taskbar_created_message_ = 0;
    win::system::unique_session_notification session_notification_;
};

} // namespace privacy_screen::app
