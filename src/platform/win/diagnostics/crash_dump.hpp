// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <windows.h>

#include <expected>
#include <filesystem>

namespace privacy_screen::win::diagnostics {

/// Writes a minidump of this process to `path`. With `exception`, the dump records it as the crash
/// of thread `thread_id`; without, it holds every thread's stack as it is right now.
[[nodiscard]] std::expected<void, HRESULT> write_minidump(const std::filesystem::path& path,
                                                          EXCEPTION_POINTERS* exception = nullptr,
                                                          DWORD thread_id = 0) noexcept;

/// Makes an unhandled exception or `std::terminate` write
/// `privacy_screen_<date>_<time>_<pid>.dmp` into `directory` and log it before the process ends.
/// Windows Error Reporting still runs afterwards. Call once, as early as possible.
void install_crash_handler(const std::filesystem::path& directory) noexcept;

} // namespace privacy_screen::win::diagnostics
