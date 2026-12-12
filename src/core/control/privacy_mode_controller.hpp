// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/session_state.hpp"
#include "core/domain/settings.hpp"
#include "core/domain/trigger.hpp"
#include "core/ports/notifier.hpp"
#include "core/ports/remote_session_detector.hpp"
#include "core/ports/screen_controller.hpp"
#include "core/ports/status_indicator.hpp"
#include "core/ports/tray_ui.hpp"
#include "core/session/session_controller.hpp"

namespace privacy_screen::core {

/// Runs privacy mode end to end: feeds the detector and the user's requests to the session, then
/// brings the display, the tray, the badge and the notifications in line with it.
///
/// Every method must be called on the main thread, because the display and the tray use window
/// APIs bound to it.
class privacy_mode_controller {
public:
    struct dependencies {
        ports::screen_controller*       screen    = nullptr;
        ports::remote_session_detector* detector  = nullptr;
        ports::notifier*                notifier  = nullptr;
        ports::tray_ui*                 tray      = nullptr;
        ports::status_indicator*        indicator = nullptr;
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

    void request_deactivate(trigger source, time_point now) noexcept;

    /// Restores the display before returning and goes back to idle. Safe to call while another
    /// call on this object is still running further up the stack.
    void panic() noexcept;

    /// Replaces the live configuration; the policy sees it on the next tick.
    void update_settings(const settings& updated) noexcept;

    [[nodiscard]] session_state current_state() const noexcept {
        return session_.snapshot().state;
    }

private:
    void sync() noexcept;
    void sync_display() noexcept;
    void sync_presentation() noexcept;

    dependencies       deps_;
    session_controller session_;

    // The display was asked to blank and has not been asked to restore since.
    bool blank_applied_ = false;

    // The last blank failed. The screen controller retries on its own, and the `active`
    // notification waits until the display really is blank.
    bool blank_pending_ = false;

    session_state presented_state_ = session_state::idle;

    // Restoring the brightness is a COM call that pumps messages, so a tick, a request or a panic
    // can arrive in the middle of `sync`. It only updates the session and marks the sync as stale;
    // the outer `sync` then goes round again.
    bool syncing_    = false;
    bool sync_stale_ = false;
};

} // namespace privacy_screen::core
