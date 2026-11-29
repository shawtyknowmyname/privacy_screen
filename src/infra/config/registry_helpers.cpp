// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "infra/config/registry_helpers.hpp"

#include <algorithm>
#include <utility>

namespace privacy_screen::infra::config {

namespace {

std::wstring utf8_to_wide(std::string_view s) {
    if (s.empty()) {
        return {};
    }
    const int need = MultiByteToWideChar(CP_UTF8, 0,
                                         s.data(), static_cast<int>(s.size()),
                                         nullptr, 0);
    if (need <= 0) {
        return {};
    }
    std::wstring out(static_cast<std::size_t>(need), L'\0');
    const int written = MultiByteToWideChar(CP_UTF8, 0,
                                            s.data(), static_cast<int>(s.size()),
                                            out.data(), need);
    if (written <= 0) {
        return {};
    }
    return out;
}

std::string wide_to_utf8(std::wstring_view s) {
    if (s.empty()) {
        return {};
    }
    const int need = WideCharToMultiByte(CP_UTF8, 0,
                                         s.data(), static_cast<int>(s.size()),
                                         nullptr, 0, nullptr, nullptr);
    if (need <= 0) {
        return {};
    }
    std::string out(static_cast<std::size_t>(need), '\0');
    const int written = WideCharToMultiByte(CP_UTF8, 0,
                                            s.data(), static_cast<int>(s.size()),
                                            out.data(), need, nullptr, nullptr);
    if (written <= 0) {
        return {};
    }
    return out;
}

} // namespace

registry_key::~registry_key() {
    if (handle_ != nullptr) {
        RegCloseKey(handle_);
        handle_ = nullptr;
    }
}

registry_key::registry_key(registry_key&& other) noexcept
    : handle_(std::exchange(other.handle_, nullptr)) {}

registry_key& registry_key::operator=(registry_key&& other) noexcept {
    if (this != &other) {
        if (handle_ != nullptr) {
            RegCloseKey(handle_);
        }
        handle_ = std::exchange(other.handle_, nullptr);
    }
    return *this;
}

registry_key registry_key::open_hkcu(const wchar_t* subpath) noexcept {
    HKEY handle = nullptr;
    const LONG r = RegOpenKeyExW(HKEY_CURRENT_USER, subpath, 0,
                                 KEY_READ | KEY_NOTIFY, &handle);
    if (r != ERROR_SUCCESS) {
        return registry_key{};
    }
    return registry_key{handle};
}

registry_key registry_key::create_hkcu(const wchar_t* subpath) noexcept {
    HKEY  handle      = nullptr;
    DWORD disposition = 0;
    const LONG r = RegCreateKeyExW(HKEY_CURRENT_USER,
                                   subpath,
                                   0,
                                   nullptr,
                                   REG_OPTION_NON_VOLATILE,
                                   KEY_READ | KEY_WRITE | KEY_NOTIFY,
                                   nullptr,
                                   &handle,
                                   &disposition);
    if (r != ERROR_SUCCESS) {
        return registry_key{};
    }
    return registry_key{handle};
}

registry_key registry_key::open_subkey(const wchar_t* name) const noexcept {
    if (handle_ == nullptr) {
        return {};
    }
    HKEY sub = nullptr;
    const LONG r = RegOpenKeyExW(handle_, name, 0,
                                 KEY_READ | KEY_NOTIFY, &sub);
    if (r != ERROR_SUCCESS) {
        return {};
    }
    return registry_key{sub};
}

registry_key registry_key::create_subkey(const wchar_t* name) noexcept {
    if (handle_ == nullptr) {
        return {};
    }
    HKEY  sub          = nullptr;
    DWORD disposition  = 0;
    const LONG r = RegCreateKeyExW(handle_,
                                   name,
                                   0,
                                   nullptr,
                                   REG_OPTION_NON_VOLATILE,
                                   KEY_READ | KEY_WRITE | KEY_NOTIFY,
                                   nullptr,
                                   &sub,
                                   &disposition);
    if (r != ERROR_SUCCESS) {
        return {};
    }
    return registry_key{sub};
}

std::uint32_t read_dword(const registry_key& key,
                         const wchar_t*      name,
                         std::uint32_t       default_value) noexcept {
    if (!key.valid()) {
        return default_value;
    }
    DWORD value = 0;
    DWORD size  = sizeof(value);
    DWORD type  = 0;
    const LONG r = RegQueryValueExW(key.handle(), name, nullptr, &type,
                                    reinterpret_cast<LPBYTE>(&value), &size);
    if (r != ERROR_SUCCESS || type != REG_DWORD) {
        return default_value;
    }
    return static_cast<std::uint32_t>(value);
}

std::string read_string(const registry_key& key,
                        const wchar_t*      name,
                        std::string_view    default_value) {
    if (!key.valid()) {
        return std::string{default_value};
    }

    DWORD byte_size = 0;
    DWORD type      = 0;
    if (RegQueryValueExW(key.handle(), name, nullptr, &type, nullptr, &byte_size)
            != ERROR_SUCCESS
     || (type != REG_SZ && type != REG_EXPAND_SZ)
     || byte_size == 0) {
        return std::string{default_value};
    }

    // Round up to a whole wchar_t so a malformed odd-byte REG_SZ cannot
    // overflow the wstring buffer.
    const DWORD wchar_count = (byte_size + sizeof(wchar_t) - 1) / sizeof(wchar_t);
    std::wstring wide(wchar_count, L'\0');
    DWORD capacity = wchar_count * sizeof(wchar_t);

    if (RegQueryValueExW(key.handle(), name, nullptr, &type,
                         reinterpret_cast<LPBYTE>(wide.data()), &capacity)
        != ERROR_SUCCESS) {
        return std::string{default_value};
    }

    // RegQueryValueExW includes the trailing NUL(s) in the returned length.
    while (!wide.empty() && wide.back() == L'\0') {
        wide.pop_back();
    }
    return wide_to_utf8(wide);
}

std::vector<std::string> read_multi_sz(const registry_key& key,
                                       const wchar_t*      name,
                                       std::vector<std::string> default_value) {
    if (!key.valid()) {
        return default_value;
    }

    DWORD byte_size = 0;
    DWORD type      = 0;
    if (RegQueryValueExW(key.handle(), name, nullptr, &type, nullptr, &byte_size)
            != ERROR_SUCCESS
     || type != REG_MULTI_SZ
     || byte_size == 0) {
        return default_value;
    }

    const DWORD wchar_count = (byte_size + sizeof(wchar_t) - 1) / sizeof(wchar_t);
    std::wstring buffer(wchar_count, L'\0');
    DWORD capacity = wchar_count * sizeof(wchar_t);

    if (RegQueryValueExW(key.handle(), name, nullptr, &type,
                         reinterpret_cast<LPBYTE>(buffer.data()), &capacity)
        != ERROR_SUCCESS) {
        return default_value;
    }

    // REG_MULTI_SZ: \0-separated strings terminated by a final \0.
    std::vector<std::string> out;
    const wchar_t* cursor = buffer.c_str();
    const wchar_t* end    = buffer.c_str() + buffer.size();
    while (cursor < end && *cursor != L'\0') {
        std::wstring_view entry{cursor};
        out.emplace_back(wide_to_utf8(entry));
        cursor += entry.size() + 1;
    }
    return out;
}

bool read_bool(const registry_key& key,
               const wchar_t*      name,
               bool                default_value) noexcept {
    return read_dword(key, name, default_value ? 1U : 0U) != 0U;
}

LSTATUS write_dword(const registry_key& key,
                    const wchar_t*      name,
                    std::uint32_t       value) noexcept {
    if (!key.valid()) {
        return ERROR_INVALID_HANDLE;
    }
    return RegSetValueExW(key.handle(), name, 0, REG_DWORD,
                          reinterpret_cast<const BYTE*>(&value), sizeof(value));
}

LSTATUS write_string(const registry_key&  key,
                     const wchar_t*       name,
                     std::string_view     value) {
    if (!key.valid()) {
        return ERROR_INVALID_HANDLE;
    }
    const std::wstring wide = utf8_to_wide(value);
    const DWORD size_bytes  = static_cast<DWORD>((wide.size() + 1) * sizeof(wchar_t));
    return RegSetValueExW(key.handle(), name, 0, REG_SZ,
                          reinterpret_cast<const BYTE*>(wide.c_str()), size_bytes);
}

LSTATUS write_multi_sz(const registry_key&              key,
                       const wchar_t*                   name,
                       const std::vector<std::string>&  values) {
    if (!key.valid()) {
        return ERROR_INVALID_HANDLE;
    }

    // REG_MULTI_SZ requires a final \0\0; enforce it even when every entry
    // was empty, otherwise Windows reads the value as corrupt.
    std::wstring buf;
    for (const auto& s : values) {
        if (s.empty()) {
            continue;
        }
        buf.append(utf8_to_wide(s));
        buf.push_back(L'\0');
    }
    buf.push_back(L'\0');
    if (buf.size() < 2) {
        buf.push_back(L'\0');
    }

    const DWORD size_bytes = static_cast<DWORD>(buf.size() * sizeof(wchar_t));
    return RegSetValueExW(key.handle(), name, 0, REG_MULTI_SZ,
                          reinterpret_cast<const BYTE*>(buf.data()), size_bytes);
}

LSTATUS write_bool(const registry_key& key,
                   const wchar_t*      name,
                   bool                value) noexcept {
    return write_dword(key, name, value ? 1U : 0U);
}

} // namespace privacy_screen::infra::config
