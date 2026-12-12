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

/// Decides when auto-detect and always-on turn privacy mode on and off. In auto-detect mode a new
/// verdict has to last for the activate or deactivate delay before it counts, so that a session
/// that drops and reconnects does not toggle the display.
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

    /// Called on every tick. Returns the event to post, if any.
    [[nodiscard]] std::optional<session_event>
    evaluate(session_state current, detection_state detector_state, time_point now) noexcept;

private:
    settings settings_;

    detection_state last_detector_state_ = detection_state::unknown;
    time_point      last_detector_change_{};

    // Set once the current verdict has produced its event, so that a verdict that holds yields one
    // event. A new verdict clears it.
    bool emitted_for_current_change_ = false;

    // Whether the policy turned on the current privacy mode. When the remote session ends, the
    // policy turns off only privacy mode it turned on; what the user turned on stays.
    bool we_activated_ = false;

    // Whether privacy mode has been fully on since the policy turned it on. Back at idle without
    // that, the arming was cancelled rather than the session ended.
    bool saw_active_since_emit_ = false;

    // Set once always-on has turned privacy mode on, so that the user can turn it off until the
    // mode changes.
    bool always_on_emitted_ = false;
};

} // namespace privacy_screen::core
