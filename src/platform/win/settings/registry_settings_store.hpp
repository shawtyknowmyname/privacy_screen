// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/settings_store.hpp"

#include <string>

namespace privacy_screen::win::settings {

/// `settings_store` backed by a key under `HKEY_CURRENT_USER`. Main thread only.
class registry_settings_store final : public core::ports::settings_store {
public:
    static constexpr const wchar_t* default_key = L"Software\\privacy_screen";

    /// `key` is the path under `HKEY_CURRENT_USER`.
    explicit registry_settings_store(std::wstring key = default_key);

    registry_settings_store(const registry_settings_store&)            = delete;
    registry_settings_store(registry_settings_store&&)                 = delete;
    registry_settings_store& operator=(const registry_settings_store&) = delete;
    registry_settings_store& operator=(registry_settings_store&&)      = delete;
    ~registry_settings_store() override                                = default;

    [[nodiscard]] core::settings load() override;
    [[nodiscard]] bool           save(const core::settings& values) noexcept override;

private:
    std::wstring key_;
};

} // namespace privacy_screen::win::settings
