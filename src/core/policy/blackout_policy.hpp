// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/detection_state.hpp"
#include "core/domain/session_event.hpp"
#include "core/domain/session_state.hpp"
#include "core/domain/settings.hpp"

#include <chrono>
#include <optional>

namespace privacy_screen::core {

/// Decides whether detector + session state justify posting an
/// activate/deactivate event. In auto mode a detector flip must persist
/// for `activate_delay_ms`/`deactivate_delay_ms` to debounce reconnects.
class blackout_policy {
public:
    using clock      = std::chrono::steady_clock;
    using time_point = clock::time_point;

    explicit blackout_policy(settings initial);

    /// Only a change of mode resets the debounce, the ownership of the current activation and the
    /// always-on latch. Anything else, such as new delays, applies to the running debounce.
    void update_settings(const settings& updated, time_point now) noexcept;

    /// Takes over privacy mode that is already on, so that the policy ends it like one it raised
    /// once the detector sees no remote session. Call after `update_settings`.
    void adopt_activation() noexcept;

    /// Called once per tick on the main thread; returns an event to post,
    /// or nullopt.
    [[nodiscard]] std::optional<session_event>
    evaluate(session_state current, detection_state detector_state, time_point now) noexcept;

private:
    settings settings_;

    detection_state last_detector_state_ = detection_state::unknown;
    time_point      last_detector_change_{};

    // Exactly one event per stable detector state; cleared on every flip.
    bool emitted_for_current_change_ = false;

    // True while policy owns the current active state. Only policy-owned
    // sessions are torn down on detector-no-remote; manual stays.
    bool we_activated_ = false;

    // True once the machine has been seen in `active` this cycle. Lets
    // `evaluate` distinguish a completed auto session from an arming-cancel.
    bool saw_active_since_emit_ = false;

    // One-shot for `always_on`; a user deactivate is respected until the mode
    // changes.
    bool always_on_emitted_ = false;
};

} // namespace privacy_screen::core
