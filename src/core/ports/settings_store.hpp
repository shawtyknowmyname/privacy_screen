// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/settings.hpp"

namespace privacy_screen::core::ports {

/// Persists `settings` and keeps the last loaded or saved copy.
/// Main-thread only.
class settings_store {
public:
    settings_store()                                 = default;
    settings_store(const settings_store&)            = delete;
    settings_store(settings_store&&)                 = delete;
    settings_store& operator=(const settings_store&) = delete;
    settings_store& operator=(settings_store&&)      = delete;
    virtual ~settings_store()                        = default;

    virtual bool load() = 0;
    virtual bool save() = 0;

    [[nodiscard]] virtual const settings& current() const noexcept = 0;

    /// Replaces settings and persists; returns false on persistence failure
    /// (the in-memory snapshot is updated regardless).
    virtual bool update(const settings& new_settings) = 0;
};

} // namespace privacy_screen::core::ports
