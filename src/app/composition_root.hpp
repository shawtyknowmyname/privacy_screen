// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "app/host_window.hpp"
#include "core/events/event_bus.hpp"
#include "core/session/blackout_session.hpp"
#include "platform/win/display/brightness_controller.hpp"
#include "platform/win/display/composite_blackout_controller.hpp"
#include "platform/win/display/overlay_blackout_controller.hpp"
#include "platform/win/hotkey/global_hotkey_service.hpp"
#include "platform/win/indicator/status_badge_overlay.hpp"
#include "platform/win/notifier/tray_notifier.hpp"
#include "platform/win/remote/anydesk_session_detector.hpp"
#include "platform/win/remote/composite_detector.hpp"
#include "platform/win/remote/process_detector.hpp"
#include "platform/win/remote/rdp_session_detector.hpp"
#include "platform/win/remote/rustdesk_session_detector.hpp"
#include "platform/win/remote/teamviewer_session_detector.hpp"
#include "platform/win/settings/registry_settings_store.hpp"
#include "platform/win/settings/settings_dialog.hpp"
#include "platform/win/startup/autostart.hpp"
#include "platform/win/tray/tray_ui_impl.hpp"

#include <windows.h>

#include <memory>

namespace privacy_screen::app {

/// Owns every concrete collaborator, wires them into `blackout_session` and routes the host
/// window's messages to the subsystem that handles them.
class composition_root final : public host_window::handler {
public:
    /// `owner` is the host window. `app_icon` is a shared icon (from `LoadIcon`) shown by the tray
    /// and the settings dialog.
    composition_root(HWND owner, HICON app_icon);

    /// Adds the tray icon and registers the toggle hotkey. Call once the host window passes its
    /// messages here. Returns false if the tray icon could not be added.
    bool bootstrap();

    void on_tick() noexcept override;
    void on_hotkey(std::uint16_t id) noexcept override;
    void on_tray_message(WPARAM wparam, LPARAM lparam) noexcept override;
    bool on_menu_command(UINT command_id) noexcept override;

    /// Re-adds the tray icon after an Explorer `TaskbarCreated` broadcast.
    void on_taskbar_created() noexcept override;

    /// Records the event in the log. When the session is ending, also restores the display,
    /// removes the tray icon and closes the app.
    void on_system_event(core::system_event event) noexcept override;

    /// Restores the display, unregisters the hotkey and removes the tray icon. Safe to call more
    /// than once.
    void on_shutdown() noexcept override;

private:
    /// Turns privacy mode off if the policy raised it and, after the switch, no longer owns it.
    void tear_down_if_orphaned_after_mode_switch(core::operation_mode before,
                                                 core::operation_mode after) noexcept;

    HWND  owner_;
    HICON app_icon_;

    core::event_bus                        events_;
    win::settings::registry_settings_store settings_store_;

    win::display::brightness_controller         brightness_;
    win::display::overlay_blackout_controller   overlay_;
    win::display::composite_blackout_controller screen_;

    win::remote::process_detector            process_detector_;
    win::remote::anydesk_session_detector    anydesk_detector_;
    win::remote::rustdesk_session_detector   rustdesk_detector_;
    win::remote::teamviewer_session_detector teamviewer_detector_;
    win::remote::rdp_session_detector        rdp_detector_;
    win::remote::composite_detector          detector_;

    win::tray::tray_ui_impl              tray_;
    win::notifier::tray_notifier         notifier_;
    win::indicator::status_badge_overlay indicator_;

    win::hotkey::global_hotkey_service hotkeys_;

    std::unique_ptr<core::blackout_session> session_;

    bool booted_ = false;
};

} // namespace privacy_screen::app
