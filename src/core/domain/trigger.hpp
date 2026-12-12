// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cstdint>
#include <string_view>

namespace privacy_screen::core {

/// Source of a state-change request; tagged onto every activate/deactivate event. `config` is the
/// always-on mode; `settings` is a mode switch that ended what the policy had turned on; `exit` is
/// the app closing or the session ending.
enum class trigger : std::uint8_t {
    hotkey      = 0,
    auto_remote = 1,
    tray_menu   = 2,
    exit        = 3,
    timeout     = 4,
    config      = 5,
    settings    = 6,
};

[[nodiscard]] constexpr std::string_view to_string(trigger t) noexcept {
    switch (t) {
        case trigger::hotkey:
            return "hotkey";
        case trigger::auto_remote:
            return "auto_remote";
        case trigger::tray_menu:
            return "tray_menu";
        case trigger::exit:
            return "exit";
        case trigger::timeout:
            return "timeout";
        case trigger::config:
            return "config";
        case trigger::settings:
            return "settings";
    }
    return "unknown";
}

} // namespace privacy_screen::core
