// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/system_event.hpp"

#include <windows.h>
#include <wtsapi32.h>

#include <wil/resource.h>

#include <expected>
#include <optional>

namespace privacy_screen::win::system {

using unique_session_notification =
    wil::unique_any<HWND, decltype(&::WTSUnRegisterSessionNotification),
                    ::WTSUnRegisterSessionNotification>;

/// Asks Windows to send `WM_WTSSESSION_CHANGE` to `window` for the session the process runs in.
/// Windows requires the subscription to end before the window is destroyed.
[[nodiscard]] std::expected<unique_session_notification, HRESULT>
subscribe_to_session_changes(HWND window) noexcept;

/// The event a top-level window message stands for, or nothing if the message is not one of them
/// or carries no change the app cares about.
[[nodiscard]] std::optional<core::system_event> translate_system_message(UINT   message,
                                                                         WPARAM wparam) noexcept;

} // namespace privacy_screen::win::system
