// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <functional>
#include <optional>

namespace privacy_screen::core::ports {

/// Starts the app when the user signs in. Finding out or changing that can take a while, so the
/// answer comes back later, on the main thread.
class autostart {
public:
    /// Whether the app starts with Windows, or empty when that could not be found out or changed.
    using result_handler = std::move_only_function<void(std::optional<bool>) noexcept>;

    autostart()                            = default;
    autostart(const autostart&)            = delete;
    autostart(autostart&&)                 = delete;
    autostart& operator=(const autostart&) = delete;
    autostart& operator=(autostart&&)      = delete;
    virtual ~autostart()                   = default;

    /// Returns false, and never calls `done`, when the request could not be made.
    [[nodiscard]] virtual bool query(result_handler done) noexcept = 0;

    /// Returns false, and never calls `done`, when the request could not be made.
    [[nodiscard]] virtual bool set_enabled(bool enabled, result_handler done) noexcept = 0;
};

} // namespace privacy_screen::core::ports
