// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/common/session_event.hpp"
#include "core/common/session_state.hpp"
#include "core/events/event_bus.hpp"
#include "core/policy/blackout_policy.hpp"
#include "core/session/session_state_machine.hpp"
#include "infra/config/config_store.hpp"
#include "platform/win/display/screen_controller.hpp"
#include "platform/win/hotkey/hotkey_service.hpp"
#include "platform/win/indicator/status_indicator.hpp"
#include "platform/win/notifier/notifier.hpp"
#include "platform/win/remote/remote_session_detector.hpp"
#include "platform/win/tray/tray_ui.hpp"

#include <optional>
#include <string>

namespace privacy_screen::core {

/// Orchestrator. Owns the state machine and the policy; holds non-owning
/// pointers to every platform-side collaborator.
///
/// Threading: all public methods (including `panic`) are main-thread only;
/// `panic` restores the display via WinAPI calls that require it.
class blackout_session {
public:
    struct dependencies {
        win::display::screen_controller*         screen     = nullptr;
        win::remote::remote_session_detector*    detector   = nullptr;
        win::notifier::notifier*                 notifier   = nullptr;
        win::tray::tray_ui*                      tray       = nullptr;
        win::indicator::status_indicator*        indicator  = nullptr;
        win::hotkey::hotkey_service*             hotkeys    = nullptr;
        infra::config::config_store*             config     = nullptr;
        event_bus*                               events     = nullptr;
    };

    using clock      = blackout_policy::clock;
    using time_point = blackout_policy::time_point;

    blackout_session(dependencies deps, infra::config::settings initial);

    blackout_session(const blackout_session&)            = delete;
    blackout_session(blackout_session&&)                 = delete;
    blackout_session& operator=(const blackout_session&) = delete;
    blackout_session& operator=(blackout_session&&)      = delete;
    ~blackout_session()                                  = default;

    /// Drains the event queue, advances timers, evaluates the policy,
    /// applies transitions and fans state out. Called ~every 100 ms.
    /// `now` is injected so tests can advance virtual time.
    void tick(time_point now) noexcept;

    void request_activate(trigger t) noexcept;
    void request_deactivate(trigger t) noexcept;

    /// Emergency restore. Synchronously restores the display and resets
    /// the machine to idle. Main-thread only.
    void panic() noexcept;

    /// Replaces live configuration; takes effect on the next `tick`.
    void update_settings(const infra::config::settings& updated) noexcept;

    [[nodiscard]] session_state current_state() const noexcept {
        return machine_.current();
    }

private:
    void dispatch_effects(transition_effects fx, trigger source) noexcept;
    void confirm_pending_blank() noexcept;

    dependencies          deps_;
    infra::config::settings settings_;
    session_state_machine machine_;
    blackout_policy       policy_;

    // Cleared in tick() as soon as the owning state is left, so a
    // cancelled arming does not leak into a later cycle.
    std::optional<time_point> arming_expiry_{};
    std::optional<time_point> disarming_expiry_{};

    // Shown in the tray tooltip and toast subtitles.
    std::string last_reason_;

    // Entering active failed to blank the display. Only set in `active`:
    // every way out of it restores the display, which clears the flag.
    bool blank_pending_ = false;
};

} // namespace privacy_screen::core
