// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cstdint>
#include <string>

namespace privacy_screen::win::system {

struct os_version {
    std::uint32_t major = 0;
    std::uint32_t minor = 0;
    std::uint32_t build = 0;
};

/// The real Windows version, unaffected by compatibility shims. All zeros if it cannot be read.
[[nodiscard]] os_version query_os_version() noexcept;

/// True if the process token is elevated (UAC "Run as administrator").
[[nodiscard]] bool is_process_elevated() noexcept;

/// Session the process runs in, as shown in Task Manager; 0 if it cannot be read.
[[nodiscard]] std::uint32_t current_session_id() noexcept;

/// Full path of the process's exe; empty if it cannot be read.
[[nodiscard]] std::wstring executable_path() noexcept;

} // namespace privacy_screen::win::system
