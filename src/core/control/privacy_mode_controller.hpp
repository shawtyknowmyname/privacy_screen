// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/detection/remote_session_monitor.hpp"
#include "core/domain/display.hpp"
#include "core/domain/session_state.hpp"
#include "core/domain/settings.hpp"
#include "core/domain/system_event.hpp"
#include "core/domain/trigger.hpp"
#include "core/ports/notifier.hpp"
#include "core/ports/screen_controller.hpp"
#include "core/ports/status_indicator.hpp"
#include "core/ports/system_probe.hpp"
#include "core/ports/tray_ui.hpp"
#include "core/presentation/presenter.hpp"
#include "core/presentation/views.hpp"
#include "core/session/session_controller.hpp"

#include <optional>

namespace privacy_screen::core {

/// Runs privacy mode end to end: feeds detection and the user's requests to the session, then
/// brings the display, the tray, the badge and the notifications in line with it. Every tick
/// reconciles the display and the badge again, which retries what failed and repairs what Windows
/// changed.
///
/// Every method must be called on the main thread, because the display and the tray use window
/// APIs bound to it.
class privacy_mode_controller {
public:
    struct dependencies {
        ports::screen_controller* screen    = nullptr;
        ports::system_probe*      probe     = nullptr;
        ports::notifier*          notifier  = nullptr;
        ports::tray_ui*           tray      = nullptr;
        ports::status_indicator*  indicator = nullptr;
    };

    using clock      = session_controller::clock;
    using time_point = session_controller::time_point;

    privacy_mode_controller(dependencies deps, settings initial);

    privacy_mode_controller(const privacy_mode_controller&)            = delete;
    privacy_mode_controller(privacy_mode_controller&&)                 = delete;
    privacy_mode_controller& operator=(const privacy_mode_controller&) = delete;
    privacy_mode_controller& operator=(privacy_mode_controller&&)      = delete;
    ~privacy_mode_controller()                                         = default;

    void tick(time_point now) noexcept;

    /// Turns privacy mode off while it is on or turning on, and on otherwise.
    void toggle(trigger source, time_point now) noexcept;

    /// Asks the screen to show again and goes back to idle. Safe to call while another call on
    /// this object is still running further up the stack.
    void panic() noexcept;

    /// Reacts to a change of the session, the power state or the display layout. `session_ending`
    /// is left to the caller, which shuts down with `panic()`.
    void on_system_event(system_event event) noexcept;

    /// Replaces the live configuration. The policy sees it on the next tick, the tray menu at once.
    void update_settings(const settings& updated, time_point now) noexcept;

    [[nodiscard]] session_state current_state() const noexcept {
        return session_.snapshot().state;
    }

    [[nodiscard]] const settings& current_settings() const noexcept {
        return session_.current_settings();
    }

private:
    void sync() noexcept;
    void sync_display() noexcept;
    void sync_presentation() noexcept;
    void on_status_changed(presentation::privacy_status before,
                           presentation::privacy_status after) noexcept;

    dependencies           deps_;
    session_controller     session_;
    remote_session_monitor monitor_;

    // What the screen controller reported last; the user is told privacy mode is on only once it
    // says the display is covered.
    display_report display_;

    // Between `suspending` and `resumed`, while the backlight is restored so that the machine does
    // not wake to a dark screen, or stay dark if the app never resumes.
    bool suspended_ = false;

    presentation::privacy_status presented_status_ = presentation::privacy_status::off;
    std::optional<tray_view>     rendered_tray_;

    // A port can wait on another process, as the tray does on Explorer, and Windows delivers sent
    // messages such as `WM_POWERBROADCAST` meanwhile, so an event, a request or a panic can arrive
    // in the middle of `sync`. It only updates the session and marks the sync as stale; the outer
    // `sync` then goes round again.
    bool syncing_    = false;
    bool sync_stale_ = false;
};

} // namespace privacy_screen::core
