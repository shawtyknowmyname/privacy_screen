// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/system/system_probe_impl.hpp"

#include "platform/win/common/unicode.hpp"
#include "platform/win/system/session_processes.hpp"

#include <windows.h>

#include <iterator>
#include <new>
#include <vector>

namespace privacy_screen::win::system {

namespace {

struct window_collection {
    std::vector<core::window_entry>* windows = nullptr;
    bool                             failed  = false;
};

BOOL CALLBACK collect_window(HWND window, LPARAM context) noexcept {
    auto& collection = *reinterpret_cast<window_collection*>(context);

    DWORD owner = 0;
    if (GetWindowThreadProcessId(window, &owner) == 0) {
        return TRUE;
    }
    // 256 characters is the longest class name Windows registers.
    wchar_t   class_name[257]{};
    const int length = GetClassNameW(window, class_name, static_cast<int>(std::size(class_name)));
    if (length <= 0) {
        return TRUE;
    }

    // The callback runs inside `EnumWindows`, so an exception must not leave it.
    try {
        collection.windows->push_back(
            {.owner_pid  = owner,
             .class_name = wide_to_utf8({class_name, static_cast<std::size_t>(length)})});
    } catch (const std::bad_alloc&) {
        collection.failed = true;
        return FALSE;
    }
    return TRUE;
}

} // namespace

std::optional<core::system_snapshot> system_probe_impl::capture() noexcept {
    try {
        const auto processes = enumerate_session_processes();
        if (!processes.has_value()) {
            return std::nullopt;
        }

        core::system_snapshot snapshot;
        snapshot.remote_session = GetSystemMetrics(SM_REMOTESESSION) != 0;
        snapshot.processes.reserve(processes->entries().size());
        for (const auto& process : processes->entries()) {
            if (process.pProcessName != nullptr) {
                snapshot.processes.push_back(
                    {.pid = process.ProcessId, .name = wide_to_utf8(process.pProcessName)});
            }
        }

        // `EnumWindows` returns `FALSE` both when the walk fails and when the callback gives up;
        // the list is incomplete either way.
        window_collection collection{.windows = &snapshot.windows};
        if (EnumWindows(&collect_window, reinterpret_cast<LPARAM>(&collection)) == 0
            || collection.failed) {
            return std::nullopt;
        }
        return snapshot;
    } catch (const std::bad_alloc&) {
        return std::nullopt;
    }
}

} // namespace privacy_screen::win::system
