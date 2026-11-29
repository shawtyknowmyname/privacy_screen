// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <windows.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace privacy_screen::infra::config {

/// Thin RAII + typed-get/set layer over the Win32 registry API.
///
/// `open_*` never create (load paths leave no footprint); `create_*` are
/// write-only. Readers return the default on an invalid key; writers no-op.
/// Strings cross the UTF-8 / UTF-16 boundary inside the helpers.
class registry_key {
public:
    registry_key() = default;
    ~registry_key();

    registry_key(const registry_key&)            = delete;
    registry_key(registry_key&&) noexcept;
    registry_key& operator=(const registry_key&) = delete;
    registry_key& operator=(registry_key&&) noexcept;

    /// Read-only HKCU open; invalid key if the subpath is missing.
    static registry_key open_hkcu(const wchar_t* subpath) noexcept;

    /// Create-or-open HKCU; write paths only.
    static registry_key create_hkcu(const wchar_t* subpath) noexcept;

    /// Read-only subkey open; invalid key if missing.
    [[nodiscard]] registry_key open_subkey(const wchar_t* name) const noexcept;

    /// Create-or-open subkey; write paths only.
    [[nodiscard]] registry_key create_subkey(const wchar_t* name) noexcept;

    [[nodiscard]] HKEY handle() const noexcept { return handle_; }
    [[nodiscard]] bool valid()  const noexcept { return handle_ != nullptr; }

private:
    explicit registry_key(HKEY handle) : handle_(handle) {}

    HKEY handle_ = nullptr;
};

std::uint32_t read_dword(const registry_key& key,
                         const wchar_t*      name,
                         std::uint32_t       default_value) noexcept;

std::string read_string(const registry_key& key,
                        const wchar_t*      name,
                        std::string_view    default_value);

std::vector<std::string> read_multi_sz(const registry_key& key,
                                       const wchar_t*      name,
                                       std::vector<std::string> default_value);

bool read_bool(const registry_key& key,
               const wchar_t*      name,
               bool                default_value) noexcept;

/// Returns ERROR_SUCCESS on success or the Win32 error code reported by
/// RegSetValueExW. An invalid key short-circuits to ERROR_INVALID_HANDLE
/// instead of silently no-op'ing, so a broken write cannot masquerade as a
/// successful one.
LSTATUS write_dword(const registry_key& key,
                    const wchar_t*      name,
                    std::uint32_t       value) noexcept;

LSTATUS write_string(const registry_key&  key,
                     const wchar_t*       name,
                     std::string_view     value);

LSTATUS write_multi_sz(const registry_key&              key,
                       const wchar_t*                   name,
                       const std::vector<std::string>&  values);

LSTATUS write_bool(const registry_key& key,
                   const wchar_t*      name,
                   bool                value) noexcept;

/// Reads an enum stored as DWORD; values outside [0, max_inclusive] fall
/// back to the default so a corrupted registry edit cannot produce an
/// unknown enumerator.
template <typename E>
    requires std::is_enum_v<E>
E read_enum_in_range(const registry_key& key,
                     const wchar_t*      name,
                     E                   default_value,
                     E                   max_inclusive) noexcept {
    const auto raw     = read_dword(key, name, static_cast<std::uint32_t>(default_value));
    const auto max_raw = static_cast<std::uint32_t>(max_inclusive);
    if (raw > max_raw) {
        return default_value;
    }
    return static_cast<E>(raw);
}

template <typename E>
    requires std::is_enum_v<E>
LSTATUS write_enum(const registry_key& key,
                   const wchar_t*      name,
                   E                   value) noexcept {
    return write_dword(key, name, static_cast<std::uint32_t>(value));
}

} // namespace privacy_screen::infra::config
