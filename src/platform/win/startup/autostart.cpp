// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/startup/autostart.hpp"

#include <windows.h>

#include <string>

namespace privacy_screen::win::startup {

namespace {

constexpr wchar_t run_key_subpath[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t value_name[]      = L"privacy_screen";

std::wstring current_exe_path() {
    std::wstring buf(MAX_PATH, L'\0');
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, buf.data(),
                                           static_cast<DWORD>(buf.size()));
        if (n == 0) {
            return {};
        }
        if (n < buf.size()) {
            buf.resize(n);
            return buf;
        }
        buf.resize(buf.size() * 2);
        if (buf.size() > 32 * 1024U) {
            return {};
        }
    }
}

// Quote the value so paths with spaces survive the shell autorun parser.
std::wstring quoted_exe_path() {
    const auto exe = current_exe_path();
    if (exe.empty()) {
        return {};
    }
    std::wstring out;
    out.reserve(exe.size() + 2);
    out.push_back(L'"');
    out.append(exe);
    out.push_back(L'"');
    return out;
}

} // namespace

bool autostart::is_enabled() noexcept {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, run_key_subpath, 0,
                      KEY_QUERY_VALUE, &key)
        != ERROR_SUCCESS) {
        return false;
    }

    DWORD type       = 0;
    DWORD size_bytes = 0;
    LONG probe = RegQueryValueExW(key, value_name, nullptr, &type,
                                  nullptr, &size_bytes);
    if (probe != ERROR_SUCCESS
     || (type != REG_SZ && type != REG_EXPAND_SZ)
     || size_bytes == 0) {
        RegCloseKey(key);
        return false;
    }

    // Compare the stored path against the current exe; a stale entry
    // for a moved or renamed binary is not "enabled" for this exe.
    const DWORD wchar_count = (size_bytes + sizeof(wchar_t) - 1)
                              / sizeof(wchar_t);
    std::wstring value(wchar_count, L'\0');
    DWORD capacity = wchar_count * sizeof(wchar_t);
    probe = RegQueryValueExW(key, value_name, nullptr, &type,
                             reinterpret_cast<LPBYTE>(value.data()),
                             &capacity);
    RegCloseKey(key);
    if (probe != ERROR_SUCCESS) {
        return false;
    }
    while (!value.empty() && value.back() == L'\0') {
        value.pop_back();
    }

    if (value.size() >= 2 && value.front() == L'"' && value.back() == L'"') {
        value = value.substr(1, value.size() - 2);
    }

    const auto expected = current_exe_path();
    return !expected.empty()
        && _wcsicmp(value.c_str(), expected.c_str()) == 0;
}

bool autostart::set_enabled(bool enabled) noexcept {
    HKEY  key    = nullptr;
    DWORD disp   = 0;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, run_key_subpath, 0, nullptr,
                        REG_OPTION_NON_VOLATILE,
                        KEY_READ | KEY_WRITE, nullptr, &key, &disp)
        != ERROR_SUCCESS) {
        return false;
    }

    bool ok = false;
    if (enabled) {
        const std::wstring payload = quoted_exe_path();
        if (!payload.empty()) {
            const DWORD bytes = static_cast<DWORD>((payload.size() + 1)
                                                   * sizeof(wchar_t));
            ok = RegSetValueExW(key, value_name, 0, REG_SZ,
                                reinterpret_cast<const BYTE*>(payload.c_str()),
                                bytes) == ERROR_SUCCESS;
        }
    } else {
        const LONG r = RegDeleteValueW(key, value_name);
        ok = (r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND);
    }

    RegCloseKey(key);
    return ok;
}

} // namespace privacy_screen::win::startup
