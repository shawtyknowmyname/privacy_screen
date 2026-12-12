// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/settings.hpp"

namespace privacy_screen::core::ports {

/// Keeps the settings between runs. Whether the app starts with Windows is not part of what it
/// keeps. Main thread only.
class settings_store {
public:
    settings_store()                                 = default;
    settings_store(const settings_store&)            = delete;
    settings_store(settings_store&&)                 = delete;
    settings_store& operator=(const settings_store&) = delete;
    settings_store& operator=(settings_store&&)      = delete;
    virtual ~settings_store()                        = default;

    /// The saved settings, with the defaults for whatever is missing or out of range.
    [[nodiscard]] virtual settings load() = 0;

    /// Returns false if any part of `values` could not be saved.
    [[nodiscard]] virtual bool save(const settings& values) noexcept = 0;
};

} // namespace privacy_screen::core::ports
