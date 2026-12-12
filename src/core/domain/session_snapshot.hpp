// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/detection.hpp"
#include "core/domain/session_state.hpp"
#include "core/domain/trigger.hpp"

#include <optional>

namespace privacy_screen::core {

/// Privacy mode as the rest of the app sees it.
struct session_snapshot {
    session_state state = session_state::idle;

    /// Source of the request that last changed the state. Timer events keep the previous cause, so
    /// that a transition reads as one step.
    trigger cause = trigger::hotkey;

    /// The remote session that auto-detect found when `cause` is `auto_remote`.
    std::optional<detected_session> detected;
};

} // namespace privacy_screen::core
