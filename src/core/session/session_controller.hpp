// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/detection.hpp"
#include "core/domain/session_event.hpp"
#include "core/domain/session_snapshot.hpp"
#include "core/domain/session_state.hpp"
#include "core/domain/settings.hpp"
#include "core/domain/trigger.hpp"
#include "core/policy/blackout_policy.hpp"
#include "core/session/session_state_machine.hpp"

#include <optional>
#include <string>

namespace privacy_screen::core {

/// Short English description of the cause for the log, such as "hotkey" or
/// "auto: TeamViewer (window class TV_ControlWin)".
[[nodiscard]] std::string describe_cause(const session_snapshot& snapshot);

/// Decides when privacy mode is on: owns the state machine, the auto-detect policy and the arming
/// and disarming timers. It calls no ports, so no other code can run while it changes state.
///
/// Time is a parameter of every call that can start or end a timer, so that tests control it.
class session_controller {
public:
    using clock      = blackout_policy::clock;
    using time_point = blackout_policy::time_point;

    explicit session_controller(settings initial);

    /// Advances the timers and lets the policy react to what detection reports.
    void tick(time_point now, const detection& detected) noexcept;

    void request_activate(trigger source, time_point now) noexcept;
    void request_deactivate(trigger source, time_point now) noexcept;

    /// Turns privacy mode off while it is on or turning on, and on otherwise.
    void toggle(trigger source, time_point now) noexcept;

    /// Back to idle at once from any state, with both timers stopped, because the app is closing.
    void stop(time_point now) noexcept;

    /// Replaces the live configuration; the policy sees it on the next tick. A switch to manual
    /// mode also turns privacy mode off if the policy turned it on, and a switch to auto-detect
    /// hands it to the auto-detect policy.
    void update_settings(const settings& updated, time_point now) noexcept;

    [[nodiscard]] const session_snapshot& snapshot() const noexcept {
        return snapshot_;
    }

    [[nodiscard]] const settings& current_settings() const noexcept {
        return settings_;
    }

    /// The local display is blanked exactly while privacy mode is fully on.
    [[nodiscard]] bool wants_blank() const noexcept {
        return snapshot_.state == session_state::active;
    }

private:
    void apply(session_event event, time_point now,
               const std::optional<detected_session>& detected = std::nullopt) noexcept;

    // A mode switch makes the policy forget the activation it raised, so nothing else would end
    // it. Always-on keeps it, since that mode wants privacy mode on anyway, auto-detect takes it
    // over and ends it once no remote session is seen, and an activation the user started stays
    // theirs to end.
    void end_orphaned_activation(time_point now) noexcept;

    settings              settings_;
    session_state_machine machine_;
    blackout_policy       policy_;
    session_snapshot      snapshot_;

    // Cleared in `tick()` as soon as the owning state is left, so that a cancelled arming does not
    // leak into a later cycle.
    std::optional<time_point> arming_expiry_;
    std::optional<time_point> disarming_expiry_;
};

} // namespace privacy_screen::core
