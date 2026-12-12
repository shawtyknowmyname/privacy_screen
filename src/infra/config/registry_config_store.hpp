// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/settings_store.hpp"

#include <string>

namespace privacy_screen::infra::config {

/// `settings_store` backed by `HKCU\Software\privacy_screen`. Main-thread only.
class registry_config_store final : public core::ports::settings_store {
public:
    registry_config_store();

    /// Test-only: read/write under a custom HKCU subpath.
    explicit registry_config_store(std::wstring hkcu_subpath);

    registry_config_store(const registry_config_store&)            = delete;
    registry_config_store(registry_config_store&&)                 = delete;
    registry_config_store& operator=(const registry_config_store&) = delete;
    registry_config_store& operator=(registry_config_store&&)      = delete;
    ~registry_config_store() override                              = default;

    bool load() override;
    bool save() override;

    [[nodiscard]] const core::settings& current() const noexcept override {
        return settings_;
    }

    bool update(const core::settings& new_settings) override;

private:
    std::wstring   root_subpath_;
    core::settings settings_{};
};

} // namespace privacy_screen::infra::config
