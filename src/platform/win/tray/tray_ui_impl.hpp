// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/tray_ui.hpp"

#include <windows.h>
#include <shellapi.h>

namespace privacy_screen::win::tray {

/// Shell_NotifyIcon-based tray. The owning window passes the `wm_tray_icon` callbacks to
/// `on_tray_message` and the menu's WM_COMMAND ids to `on_menu_command`.
class tray_ui_impl final : public core::ports::tray_ui {
public:
    static constexpr UINT wm_tray_icon = WM_APP + 1;
    static constexpr UINT tray_uid     = 1;

    /// `icon` must stay valid while the tray icon is shown.
    tray_ui_impl(HWND owner, HICON icon);
    ~tray_ui_impl() override;

    bool install(const bindings& b) override;
    void remove() noexcept override;

    void set_state(core::session_state s, std::string_view reason) noexcept override;
    void set_auto_detect_checked(bool on) noexcept override;
    void set_status_indicator_checked(bool on) noexcept override;
    void set_start_with_windows_checked(bool on) noexcept override;
    void show_balloon(std::string_view title, std::string_view body) noexcept override;

    /// Opens the context menu when the icon asks for it. `wparam` and `lparam` are those of the
    /// `wm_tray_icon` callback.
    void on_tray_message(WPARAM wparam, LPARAM lparam) noexcept;

    /// Dispatches a WM_COMMAND id from the tray menu range; true if handled.
    bool on_menu_command(UINT command_id) noexcept;

    /// Re-adds the icon after Explorer broadcasts "TaskbarCreated"
    /// (Explorer restart or user log-on).
    void on_taskbar_created() noexcept;

private:
    enum : UINT {
        cmd_activate_now              = 1001,
        cmd_toggle_auto_detect        = 1002,
        cmd_toggle_status_indicator   = 1003,
        cmd_toggle_start_with_windows = 1004,
        cmd_open_settings             = 1005,
        cmd_show_about                = 1006,
        cmd_quit                      = 1007,
    };

    [[nodiscard]] bool add_icon() noexcept;

    void show_context_menu(POINT anchor) noexcept;

    HWND            owner_;
    HICON           icon_;
    NOTIFYICONDATAW nid_{};
    bindings        bindings_{};
    bool            installed_ = false;
    bool            version_4_ = false;

    bool auto_detect_checked_        = false;
    bool status_indicator_checked_   = true;
    bool start_with_windows_checked_ = false;
};

} // namespace privacy_screen::win::tray
