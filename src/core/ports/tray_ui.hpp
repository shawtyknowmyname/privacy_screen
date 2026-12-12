// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/session_state.hpp"

#include <functional>
#include <string_view>

namespace privacy_screen::core::ports {

/// Tray icon and its context menu.
class tray_ui {
public:
    /// Menu actions must not throw; the dispatcher wraps each call in try/catch.
    using menu_action = std::function<void()>;

    struct bindings {
        menu_action activate_now;
        menu_action toggle_auto_detect;
        menu_action toggle_status_indicator;
        menu_action toggle_start_with_windows;
        menu_action open_settings;
        menu_action show_about;
        menu_action quit;
    };

    tray_ui()                          = default;
    tray_ui(const tray_ui&)            = delete;
    tray_ui(tray_ui&&)                 = delete;
    tray_ui& operator=(const tray_ui&) = delete;
    tray_ui& operator=(tray_ui&&)      = delete;
    virtual ~tray_ui()                 = default;

    virtual bool install(const bindings& b) = 0;
    virtual void remove() noexcept          = 0;

    /// Reflects session state in the tooltip. `reason` is a short free-form
    /// tag ("auto: AnyDesk session", "hotkey", ...) or empty.
    virtual void set_state(session_state s, std::string_view reason) noexcept = 0;

    virtual void set_auto_detect_checked(bool on) noexcept        = 0;
    virtual void set_status_indicator_checked(bool on) noexcept   = 0;
    virtual void set_start_with_windows_checked(bool on) noexcept = 0;

    /// Shows a short message next to the tray icon.
    virtual void show_balloon(std::string_view title, std::string_view body) noexcept = 0;
};

} // namespace privacy_screen::core::ports
