// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <windows.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace privacy_screen::win::settings {

/// A registry key under `HKEY_CURRENT_USER`, closed with the object. The functions below read and
/// write typed values through it.
///
/// `open_*` never creates a key, so loading leaves nothing behind, and `create_*` is for writing. A
/// read from an invalid key returns the default; a write to one fails. Strings are UTF-8 on the C++
/// side.
class registry_key {
public:
    registry_key() = default;
    ~registry_key();

    registry_key(const registry_key&) = delete;
    registry_key(registry_key&&) noexcept;
    registry_key& operator=(const registry_key&) = delete;
    registry_key& operator=(registry_key&&) noexcept;

    /// Opens `subpath` for reading. The key is invalid if it does not exist.
    static registry_key open_hkcu(const wchar_t* subpath) noexcept;

    /// Opens `subpath` for writing, creating it if needed.
    static registry_key create_hkcu(const wchar_t* subpath) noexcept;

    /// Opens the subkey `name` for reading. The key is invalid if it does not exist.
    [[nodiscard]] registry_key open_subkey(const wchar_t* name) const noexcept;

    /// Opens the subkey `name` for writing, creating it if needed.
    [[nodiscard]] registry_key create_subkey(const wchar_t* name) noexcept;

    [[nodiscard]] HKEY handle() const noexcept {
        return handle_;
    }
    [[nodiscard]] bool valid() const noexcept {
        return handle_ != nullptr;
    }

private:
    explicit registry_key(HKEY handle)
        : handle_(handle) {}

    HKEY handle_ = nullptr;
};

std::uint32_t read_dword(const registry_key& key, const wchar_t* name,
                         std::uint32_t default_value) noexcept;

std::string read_string(const registry_key& key, const wchar_t* name,
                        std::string_view default_value);

std::vector<std::string> read_multi_sz(const registry_key& key, const wchar_t* name,
                                       std::vector<std::string> default_value);

bool read_bool(const registry_key& key, const wchar_t* name, bool default_value) noexcept;

/// The writes return `ERROR_SUCCESS` or the error `RegSetValueExW` reported. An invalid key gives
/// `ERROR_INVALID_HANDLE`, so a write that never happened cannot pass for one that did.
LSTATUS write_dword(const registry_key& key, const wchar_t* name, std::uint32_t value) noexcept;

LSTATUS write_string(const registry_key& key, const wchar_t* name, std::string_view value);

LSTATUS write_multi_sz(const registry_key& key, const wchar_t* name,
                       const std::vector<std::string>& values);

LSTATUS write_bool(const registry_key& key, const wchar_t* name, bool value) noexcept;

/// Reads an enum stored as a DWORD. A value above `max_inclusive` gives `default_value`, so an
/// edited registry cannot produce an unknown enumerator.
template <typename E>
    requires std::is_enum_v<E>
E read_enum_in_range(const registry_key& key, const wchar_t* name, E default_value,
                     E max_inclusive) noexcept {
    const auto raw     = read_dword(key, name, static_cast<std::uint32_t>(default_value));
    const auto max_raw = static_cast<std::uint32_t>(max_inclusive);
    if (raw > max_raw) {
        return default_value;
    }
    return static_cast<E>(raw);
}

template <typename E>
    requires std::is_enum_v<E>
LSTATUS write_enum(const registry_key& key, const wchar_t* name, E value) noexcept {
    return write_dword(key, name, static_cast<std::uint32_t>(value));
}

} // namespace privacy_screen::win::settings
