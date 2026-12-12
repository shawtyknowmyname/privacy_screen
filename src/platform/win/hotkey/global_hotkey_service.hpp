// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "platform/win/hotkey/hotkey_service.hpp"

#include <windows.h>

#include <string>
#include <unordered_map>

namespace privacy_screen::win::hotkey {

/// Global hotkey service backed by RegisterHotKey / UnregisterHotKey.
///
/// The owning window passes its WM_HOTKEY messages to `dispatch`. Every hotkey is registered with
/// `MOD_NOREPEAT`: the bindings are toggles, and keyboard auto-repeat on a held chord would flip
/// them on and off until the keys are released.
class global_hotkey_service final : public hotkey_service {
public:
    explicit global_hotkey_service(HWND owner);

    ~global_hotkey_service() override;

    register_result register_hotkey(hotkey_id id, std::uint32_t modifiers,
                                    std::uint32_t virtual_key, hotkey_handler handler) override;

    bool unregister_hotkey(hotkey_id id) noexcept override;

    [[nodiscard]] std::string_view describe(hotkey_id id) const noexcept override;

    /// Called from the window procedure on WM_HOTKEY. Returns true if
    /// a handler was invoked.
    bool dispatch(hotkey_id id) noexcept;

private:
    struct registration {
        hotkey_handler handler;
        std::string    description;
    };

    HWND                                        owner_;
    std::unordered_map<hotkey_id, registration> table_;
};

} // namespace privacy_screen::win::hotkey
