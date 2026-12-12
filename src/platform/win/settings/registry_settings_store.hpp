// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/settings_store.hpp"

#include <string>

namespace privacy_screen::win::settings {

/// `settings_store` backed by `HKCU\Software\privacy_screen`. Main-thread only.
class registry_settings_store final : public core::ports::settings_store {
public:
    registry_settings_store();

    /// Test-only: read/write under a custom HKCU subpath.
    explicit registry_settings_store(std::wstring hkcu_subpath);

    registry_settings_store(const registry_settings_store&)            = delete;
    registry_settings_store(registry_settings_store&&)                 = delete;
    registry_settings_store& operator=(const registry_settings_store&) = delete;
    registry_settings_store& operator=(registry_settings_store&&)      = delete;
    ~registry_settings_store() override                                = default;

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

} // namespace privacy_screen::win::settings
