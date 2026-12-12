// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/system/os_events.hpp"

#include "platform/win/common/hresult.hpp"

namespace privacy_screen::win::system {

namespace {

using core::system_event;

std::optional<system_event> from_session_change(WPARAM reason) noexcept {
    switch (reason) {
        case WTS_SESSION_LOCK:
            return system_event::session_locked;
        case WTS_SESSION_UNLOCK:
            return system_event::session_unlocked;
        case WTS_CONSOLE_CONNECT:
            return system_event::console_connected;
        case WTS_CONSOLE_DISCONNECT:
            return system_event::console_disconnected;
        case WTS_REMOTE_CONNECT:
            return system_event::remote_connected;
        case WTS_REMOTE_DISCONNECT:
            return system_event::remote_disconnected;
        default:
            return std::nullopt;
    }
}

std::optional<system_event> from_power_broadcast(WPARAM event) noexcept {
    switch (event) {
        case PBT_APMSUSPEND:
            return system_event::suspending;
        // Sent on every resume. `PBT_APMRESUMESUSPEND` follows it only when a person woke the
        // machine, so reporting both would count one resume twice.
        case PBT_APMRESUMEAUTOMATIC:
            return system_event::resumed;
        default:
            return std::nullopt;
    }
}

} // namespace

std::expected<unique_session_notification, HRESULT>
subscribe_to_session_changes(HWND window) noexcept {
    if (WTSRegisterSessionNotification(window, NOTIFY_FOR_THIS_SESSION) == FALSE) {
        return std::unexpected(last_error_hresult());
    }
    return unique_session_notification{window};
}

std::optional<system_event> translate_system_message(UINT message, WPARAM wparam) noexcept {
    switch (message) {
        case WM_WTSSESSION_CHANGE:
            return from_session_change(wparam);
        case WM_POWERBROADCAST:
            return from_power_broadcast(wparam);
        case WM_ENDSESSION:
            // FALSE means the log-off or shutdown was cancelled after the query.
            if (wparam == FALSE) {
                return std::nullopt;
            }
            return system_event::session_ending;
        case WM_DISPLAYCHANGE:
            return system_event::display_changed;
        default:
            return std::nullopt;
    }
}

} // namespace privacy_screen::win::system
