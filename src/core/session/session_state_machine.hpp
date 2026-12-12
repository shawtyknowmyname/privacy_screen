// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/session_event.hpp"
#include "core/domain/session_state.hpp"

namespace privacy_screen::core {

/// Timers the owner of the state machine starts after a transition. What the display shows follows
/// from the state alone, so it is not part of the effects.
struct transition_effects {
    bool start_arming_timer    = false;
    bool start_disarming_timer = false;
};

/// The transitions between the states of privacy mode. Timers and their expiry belong to the owner.
class session_state_machine {
public:
    session_state_machine() = default;

    [[nodiscard]] session_state current() const noexcept {
        return current_;
    }

    /// Applies an event and returns the timers to start. The state is already updated on return.
    transition_effects apply(session_event ev) noexcept;

private:
    session_state current_ = session_state::idle;
};

} // namespace privacy_screen::core
