// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/events/event_bus.hpp"
#include "core/session/blackout_session.hpp"
#include "infra/config/registry_config_store.hpp"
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
#include "platform/win/settings/settings_dialog.hpp"
#include "platform/win/startup/autostart.hpp"
#include "platform/win/tray/tray_ui_impl.hpp"

#include <windows.h>

#include <memory>

namespace privacy_screen::app {

/// Owns every concrete collaborator, wires them into `blackout_session`,
/// and dispatches Win32 messages back into the right subsystem.
class composition_root {
public:
    explicit composition_root(HWND owner);

    composition_root(const composition_root&)            = delete;
    composition_root(composition_root&&)                 = delete;
    composition_root& operator=(const composition_root&) = delete;
    composition_root& operator=(composition_root&&)      = delete;
    ~composition_root()                                  = default;

    /// Installs the tray icon and registers the default toggle hotkey;
    /// call after the owning window's WNDPROC is attached.
    bool bootstrap();

    void on_tick() noexcept;
    void on_hotkey(std::uint16_t id) noexcept;
    void on_tray_message(LPARAM event) noexcept;
    bool on_menu_command(UINT command_id) noexcept;

    /// Re-adds the tray icon after an Explorer `TaskbarCreated` broadcast.
    void on_taskbar_created() noexcept;

    /// Idempotent shutdown; releases hooks, closes tray.
    void shutdown() noexcept;

private:
    /// If the just-applied mode change would strand a policy-raised
    /// overlay (new mode cannot auto-deactivate it), tear it down.
    void tear_down_if_orphaned_after_mode_switch(
        infra::config::operation_mode before,
        infra::config::operation_mode after) noexcept;

    HWND owner_;

    core::event_bus                              events_;
    infra::config::registry_config_store          config_;

    // Overlay-based blackout (WDA_EXCLUDEFROMCAPTURE, click-through) plus
    // optional backlight drop on laptops.
    win::display::brightness_controller          brightness_;
    win::display::overlay_blackout_controller    overlay_;
    win::display::composite_blackout_controller  screen_;

    // Dedicated detectors plus a generic process watchlist, combined
    // through `composite_detector`; the session sees only the composite.
    win::remote::process_detector                process_detector_;
    win::remote::anydesk_session_detector        anydesk_detector_;
    win::remote::rustdesk_session_detector       rustdesk_detector_;
    win::remote::teamviewer_session_detector     teamviewer_detector_;
    win::remote::rdp_session_detector            rdp_detector_;
    win::remote::composite_detector              detector_;

    win::tray::tray_ui_impl                      tray_;
    win::notifier::tray_notifier                 notifier_;
    win::indicator::status_badge_overlay         indicator_;

    win::hotkey::global_hotkey_service           hotkeys_;

    std::unique_ptr<core::blackout_session>      session_;

    bool booted_ = false;
};

} // namespace privacy_screen::app
