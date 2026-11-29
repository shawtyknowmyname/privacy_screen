// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/common/session_event.hpp"
#include "core/common/session_state.hpp"
#include "infra/config/config_store.hpp"
#include "platform/win/remote/remote_session_detector.hpp"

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

    explicit blackout_policy(infra::config::settings initial);

    void update_settings(const infra::config::settings& updated) noexcept;

    /// Called once per tick on the main thread; returns an event to post,
    /// or nullopt.
    [[nodiscard]] std::optional<session_event>
    evaluate(session_state                                  current,
             win::remote::remote_session_detector::state    detector_state,
             time_point                                     now) noexcept;

private:
    infra::config::settings settings_;

    win::remote::remote_session_detector::state last_detector_state_
        = win::remote::remote_session_detector::state::unknown;
    time_point last_detector_change_{};

    // Exactly one event per stable detector state; cleared on every flip.
    bool emitted_for_current_change_ = false;

    // True while policy owns the current active state. Only policy-owned
    // sessions are torn down on detector-no-remote; manual stays.
    bool we_activated_ = false;

    // True once the machine has been seen in `active` this cycle. Lets
    // `evaluate` distinguish a completed auto session from an arming-cancel.
    bool saw_active_since_emit_ = false;

    // One-shot for `always_on` per settings period; a user deactivate is
    // respected until the next settings change.
    bool always_on_emitted_ = false;
};

} // namespace privacy_screen::core
