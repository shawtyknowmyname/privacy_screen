// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/common/session_event.hpp"
#include "core/common/session_state.hpp"

namespace privacy_screen::core {

/// Side effects the surrounding session must enact after an event. Flags
/// are additive; a single transition can set several.
struct transition_effects {
    bool enter_blank           = false;
    bool enter_restore         = false;
    bool start_arming_timer    = false;
    bool start_disarming_timer = false;
    bool notify                = false;
};

/// Pure state machine. No Windows, no I/O, fully deterministic.
class session_state_machine {
public:
    session_state_machine() = default;

    [[nodiscard]] session_state current() const noexcept {
        return current_;
    }

    /// Applies an event and returns the side effects to enact. State is
    /// already updated on return.
    transition_effects apply(session_event ev) noexcept;

    /// Hard reset used by the panic path.
    void reset_to_idle() noexcept {
        current_ = session_state::idle;
    }

private:
    session_state current_ = session_state::idle;
};

} // namespace privacy_screen::core
