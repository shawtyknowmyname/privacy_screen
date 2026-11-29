// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "platform/win/remote/remote_session_detector.hpp"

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
inline remote_session_detector::state
decide_rustdesk_state(std::optional<std::size_t> count) noexcept {
    if (!count.has_value()) {
        return remote_session_detector::state::unknown;
    }
    if (*count < rustdesk_active_process_count) {
        return remote_session_detector::state::no_remote;
    }
    return remote_session_detector::state::remote_active;
}

} // namespace privacy_screen::win::remote::detail
