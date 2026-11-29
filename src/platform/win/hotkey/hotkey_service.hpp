// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cstdint>
#include <functional>
#include <string_view>

namespace privacy_screen::win::hotkey {

/// Registers global hotkeys with Windows and dispatches them to callbacks.
class hotkey_service {
public:
    using hotkey_id = std::uint16_t;
    /// Handlers must not throw; the dispatcher wraps the invocation
    /// in a try/catch.
    using hotkey_handler = std::function<void()>;

    static constexpr hotkey_id toggle_id = 1;

    enum class register_result : std::uint8_t {
        ok                 = 0,
        already_registered = 1, ///< another process owns the combination
        invalid_argument   = 2, ///< bad modifiers / virtual key / id
        failed             = 3, ///< other OS error
    };

    hotkey_service()                                 = default;
    hotkey_service(const hotkey_service&)            = delete;
    hotkey_service(hotkey_service&&)                 = delete;
    hotkey_service& operator=(const hotkey_service&) = delete;
    hotkey_service& operator=(hotkey_service&&)      = delete;
    virtual ~hotkey_service()                        = default;

    /// Register a key combination with modifiers (MOD_CONTROL | MOD_ALT | ...)
    /// and a virtual key (VK_* or an ASCII code). On `already_registered`
    /// the chord is owned by another process; the caller can surface a
    /// specific error to the user.
    virtual register_result register_hotkey(hotkey_id       id,
                                            std::uint32_t   modifiers,
                                            std::uint32_t   virtual_key,
                                            hotkey_handler  handler) = 0;

    virtual bool unregister_hotkey(hotkey_id id) noexcept = 0;

    /// Human-readable representation of a currently registered hotkey
    /// (e.g. "Ctrl + Alt + B"), used in the tray menu and the About box.
    [[nodiscard]] virtual std::string_view describe(hotkey_id id) const noexcept = 0;
};

} // namespace privacy_screen::win::hotkey
