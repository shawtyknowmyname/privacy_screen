// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/remote_session_detector.hpp"

#include <chrono>
#include <optional>
#include <string>
#include <vector>

namespace privacy_screen::win::remote {

/// Generic remote-session detector that reports `remote_active` when
/// any process in the caller's Windows session matches the watchlist.
/// Matching is case-insensitive on the exe basename. The first match
/// is written to `last_evidence` for the tray tooltip.
///
/// Watchlist is injected at construction (from
/// `settings.auto_detect.processes`) and can be swapped at runtime
/// via `set_watched`. `poll` is cached for `cache_window` so the
/// 100 ms session tick does not re-walk the process table each time.
///
/// Known limitation: a host process that is merely installed and
/// autostarted is reported as a remote session even with no viewer
/// attached. The user can cancel via the hotkey; policy debounce
/// prevents instantaneous false triggers.
class process_detector final : public core::ports::remote_session_detector {
public:
    using clock = std::chrono::steady_clock;

    explicit process_detector(std::vector<std::string>  watched,
                              std::chrono::milliseconds cache_window = std::chrono::milliseconds{
                                  1000});

    [[nodiscard]] state            poll() noexcept override;
    [[nodiscard]] std::string_view last_evidence() const noexcept override;

    /// Replaces the watchlist. Main thread only.
    void set_watched(std::vector<std::string> watched);

private:
    [[nodiscard]] state scan_now() noexcept;

    std::vector<std::wstring>        watched_lower_;
    std::chrono::milliseconds        cache_window_;
    std::optional<clock::time_point> last_poll_{};
    state                            cached_ = state::unknown;
    std::string                      last_evidence_;
};

} // namespace privacy_screen::win::remote
