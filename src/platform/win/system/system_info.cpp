// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/system/system_info.hpp"

#include <windows.h>

#include <wil/resource.h>
#include <wil/win32_helpers.h>

#include <new>

namespace privacy_screen::win::system {

os_version query_os_version() noexcept {
    // `GetVersionExW` reports whatever the manifest declares support for; `RtlGetVersion` does
    // not, but it is declared only in the driver kit headers, hence the lookup.
    using rtl_get_version = LONG(WINAPI*)(OSVERSIONINFOW*);

    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (ntdll == nullptr) {
        return {};
    }
    const auto get_version =
        reinterpret_cast<rtl_get_version>(GetProcAddress(ntdll, "RtlGetVersion"));
    if (get_version == nullptr) {
        return {};
    }

    OSVERSIONINFOW info{};
    info.dwOSVersionInfoSize = sizeof(info);
    if (get_version(&info) != 0) {
        return {};
    }
    return {
        .major = info.dwMajorVersion, .minor = info.dwMinorVersion, .build = info.dwBuildNumber};
}

bool is_process_elevated() noexcept {
    wil::unique_handle token;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, token.put()) == 0) {
        return false;
    }

    TOKEN_ELEVATION elevation{};
    DWORD           returned = 0;
    return GetTokenInformation(token.get(), TokenElevation, &elevation, sizeof(elevation),
                               &returned)
               != 0
           && elevation.TokenIsElevated != 0;
}

std::uint32_t current_session_id() noexcept {
    DWORD session = 0;
    if (ProcessIdToSessionId(GetCurrentProcessId(), &session) == 0) {
        return 0;
    }
    return session;
}

std::wstring executable_path() noexcept {
    wil::unique_cotaskmem_string path;
    if (FAILED(wil::GetModuleFileNameW(nullptr, path))) {
        return {};
    }
    try {
        return path.get();
    } catch (const std::bad_alloc&) {
        return {};
    }
}

} // namespace privacy_screen::win::system
