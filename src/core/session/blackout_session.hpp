// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/session_event.hpp"
#include "core/domain/session_state.hpp"
#include "core/domain/settings.hpp"
#include "core/policy/blackout_policy.hpp"
#include "core/ports/notifier.hpp"
#include "core/ports/remote_session_detector.hpp"
#include "core/ports/screen_controller.hpp"
#include "core/ports/status_indicator.hpp"
#include "core/ports/tray_ui.hpp"
#include "core/session/session_state_machine.hpp"

#include <deque>
#include <optional>
#include <string>

namespace privacy_screen::core {

/// Runs privacy mode: owns the state machine and the policy, and drives the platform collaborators
/// it is given without owning them.
///
/// Every public method, `panic` included, must be called on the main thread, because restoring the
/// display uses window APIs bound to it.
class blackout_session {
public:
    struct dependencies {
        ports::screen_controller*       screen    = nullptr;
        ports::remote_session_detector* detector  = nullptr;
        ports::notifier*                notifier  = nullptr;
        ports::tray_ui*                 tray      = nullptr;
        ports::status_indicator*        indicator = nullptr;
    };

    using clock      = blackout_policy::clock;
    using time_point = blackout_policy::time_point;

    blackout_session(dependencies deps, settings initial);

    blackout_session(const blackout_session&)            = delete;
    blackout_session(blackout_session&&)                 = delete;
    blackout_session& operator=(const blackout_session&) = delete;
    blackout_session& operator=(blackout_session&&)      = delete;
    ~blackout_session()                                  = default;

    /// Advances the timers, evaluates the policy and applies the resulting transitions. `now` is a
    /// parameter here and in the requests so that tests control time.
    void tick(time_point now) noexcept;

    /// Applied before returning, unless the session is already applying an earlier event further up
    /// the stack; then it runs right after that one.
    void request_activate(trigger t, time_point now) noexcept;
    void request_deactivate(trigger t, time_point now) noexcept;

    /// Restores the display synchronously, drops pending events and resets the state machine to
    /// idle.
    void panic() noexcept;

    /// Replaces live configuration; takes effect on the next `tick`.
    void update_settings(const settings& updated) noexcept;

    [[nodiscard]] session_state current_state() const noexcept {
        return machine_.current();
    }

private:
    void enqueue(session_event event) noexcept;
    void apply_pending(time_point now) noexcept;
    void dispatch_effects(transition_effects fx) noexcept;
    void confirm_pending_blank() noexcept;

    dependencies          deps_;
    settings              settings_;
    session_state_machine machine_;
    blackout_policy       policy_;

    // Restoring the brightness is a COM call that pumps messages, so a tick or a request can arrive
    // while an event is being applied. It waits here and runs once that event is done.
    std::deque<session_event> pending_;
    bool                      applying_ = false;

    // Cleared in `tick()` as soon as the owning state is left, so that a cancelled arming does not
    // leak into a later cycle.
    std::optional<time_point> arming_expiry_{};
    std::optional<time_point> disarming_expiry_{};

    // Shown in the tray tooltip and toast subtitles.
    std::string last_reason_;

    // Entering active failed to blank the display. Only set in `active`:
    // every way out of it restores the display, which clears the flag.
    bool blank_pending_ = false;
};

} // namespace privacy_screen::core
