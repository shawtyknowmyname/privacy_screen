// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/remote_session_detector.hpp"

#include <chrono>
#include <optional>
#include <string>

namespace privacy_screen::win::remote {

/// Detects an active incoming TeamViewer session on the controlled
/// side.
///
/// Signal: a top-level window with class `TV_ControlWin` -- the
/// session control panel ("End session" button) that TeamViewer
/// shows while a peer is connected. The class is
/// language-independent; the panel's title ("Панель TeamViewer" /
/// "TeamViewer Panel") is not, so matching keys off the class
/// alone. The `EnumWindows` pass is filtered by owner process
/// name (`TeamViewer.exe` / `TeamViewer_Desktop.exe`) and by the
/// caller's Windows session.
///
/// Scope: user-mode install, incoming session only. Outgoing
/// sessions are a known false-positive surface.
///
/// Thread model: single-thread. `poll()` and `last_evidence()`
/// must be called from the same thread; `last_evidence_` is not
/// synchronised.
class teamviewer_session_detector final : public core::ports::remote_session_detector {
public:
    using clock = std::chrono::steady_clock;

    explicit teamviewer_session_detector(
        std::chrono::milliseconds cache_window = std::chrono::milliseconds{1000});

    [[nodiscard]] state            poll() noexcept override;
    [[nodiscard]] std::string_view last_evidence() const noexcept override;

private:
    [[nodiscard]] state scan_now() noexcept;

    std::chrono::milliseconds        cache_window_;
    std::optional<clock::time_point> last_poll_{};
    state                            cached_ = state::unknown;
    std::string                      last_evidence_;
};

} // namespace privacy_screen::win::remote
