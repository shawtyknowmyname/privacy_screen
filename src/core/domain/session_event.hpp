// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/trigger.hpp"

#include <cstdint>

namespace privacy_screen::core {

/// Events that drive the session state machine.
enum class session_event_kind : std::uint8_t {
    none                 = 0,
    activate_requested   = 1,
    deactivate_requested = 2,
    arming_elapsed       = 3,
    disarming_elapsed    = 4,
    panic                = 5,
};

struct session_event {
    session_event_kind kind   = session_event_kind::none;
    trigger            source = trigger::hotkey;
};

} // namespace privacy_screen::core
