// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <windows.h>

#include <cstdint>
#include <expected>
#include <functional>
#include <string>

namespace privacy_screen::win::hotkey {

/// The chord as the user reads it, such as "Ctrl + Alt + B".
[[nodiscard]] std::string describe_chord(std::uint32_t modifiers, std::uint32_t virtual_key);

/// Registers global hotkeys with Windows and dispatches them to callbacks.
class hotkey_service {
public:
    using hotkey_id = std::uint16_t;
    /// Handlers must not throw; the dispatcher wraps the invocation
    /// in a try/catch.
    using hotkey_handler = std::function<void()>;

    static constexpr hotkey_id toggle_id = 1;

    hotkey_service()                                 = default;
    hotkey_service(const hotkey_service&)            = delete;
    hotkey_service(hotkey_service&&)                 = delete;
    hotkey_service& operator=(const hotkey_service&) = delete;
    hotkey_service& operator=(hotkey_service&&)      = delete;
    virtual ~hotkey_service()                        = default;

    /// Registers a key combination with modifiers (MOD_CONTROL | MOD_ALT | ...) and a virtual key
    /// (VK_* or an ASCII code). Fails with `HRESULT_FROM_WIN32(ERROR_HOTKEY_ALREADY_REGISTERED)`
    /// while another window owns the combination. Logs nothing, so that a caller can retry
    /// without flooding the log.
    virtual std::expected<void, HRESULT> register_hotkey(hotkey_id id, std::uint32_t modifiers,
                                                         std::uint32_t  virtual_key,
                                                         hotkey_handler handler) = 0;

    virtual bool unregister_hotkey(hotkey_id id) noexcept = 0;

    [[nodiscard]] virtual bool is_registered(hotkey_id id) const noexcept = 0;
};

} // namespace privacy_screen::win::hotkey
