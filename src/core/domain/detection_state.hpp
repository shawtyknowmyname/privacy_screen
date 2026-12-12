// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cstdint>

namespace privacy_screen::core {

/// What remote-session detection concluded on its latest poll.
enum class detection_state : std::uint8_t {
    unknown       = 0, ///< too early, or detection has not run yet
    no_remote     = 1, ///< confident: no remote session attached
    remote_active = 2, ///< confident: at least one remote session attached
};

} // namespace privacy_screen::core
