// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/detection_state.hpp"

#include <cstddef>
#include <optional>

namespace privacy_screen::win::remote::detail {

/// Threshold for `rustdesk_session_detector`. Three or more
/// `rustdesk.exe` processes in the caller's Windows session indicate
/// an active incoming session (main + `--cm` panel + stream worker).
inline constexpr std::size_t rustdesk_active_process_count = 3;

/// Pure decision: translate an optional process count into the state
/// the detector should report.
///   * `nullopt`          -> `unknown` (snapshot failed)
///   * `count < threshold` -> `no_remote`
///   * `count >= threshold` -> `remote_active`
inline core::detection_state decide_rustdesk_state(std::optional<std::size_t> count) noexcept {
    if (!count.has_value()) {
        return core::detection_state::unknown;
    }
    if (*count < rustdesk_active_process_count) {
        return core::detection_state::no_remote;
    }
    return core::detection_state::remote_active;
}

} // namespace privacy_screen::win::remote::detail
