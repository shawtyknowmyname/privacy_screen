// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/settings.hpp"

namespace privacy_screen::infra::config {

/// Persists `core::settings`. Main-thread only.
class config_store {
public:
    config_store()                               = default;
    config_store(const config_store&)            = delete;
    config_store(config_store&&)                 = delete;
    config_store& operator=(const config_store&) = delete;
    config_store& operator=(config_store&&)      = delete;
    virtual ~config_store()                      = default;

    virtual bool load() = 0;
    virtual bool save() = 0;

    [[nodiscard]] virtual const core::settings& current() const noexcept = 0;

    /// Replaces settings and persists; returns false on persistence failure
    /// (the in-memory snapshot is updated regardless).
    virtual bool update(const core::settings& new_settings) = 0;
};

} // namespace privacy_screen::infra::config
