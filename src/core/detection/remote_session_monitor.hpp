// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/detection.hpp"
#include "core/domain/settings.hpp"
#include "core/ports/system_probe.hpp"

#include <chrono>
#include <optional>

namespace privacy_screen::core {

/// Decides when to look at the system and keeps the verdict in between. It looks only in
/// auto-detect mode, the one mode that acts on the verdict, and at most every `interval`, since the
/// auto-detect delays are much longer than that. A look that fails leaves the verdict as it was;
/// before the first good look it is unknown.
class remote_session_monitor {
public:
    using clock      = std::chrono::steady_clock;
    using time_point = clock::time_point;

    static constexpr std::chrono::milliseconds interval{500};

    /// `probe` may be null, which leaves the verdict unknown.
    explicit remote_session_monitor(ports::system_probe* probe) noexcept
        : probe_(probe) {}

    [[nodiscard]] const detection& poll(time_point now, const settings& current) noexcept;

private:
    ports::system_probe*      probe_;
    std::optional<time_point> next_look_;
    detection                 verdict_;
};

} // namespace privacy_screen::core
