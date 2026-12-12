// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cstdint>

namespace privacy_screen::app::uiaccess {

enum class bootstrap_result {
    /// The process already has UIAccess; startup continues.
    already_granted,

    /// A copy of the process with UIAccess was started; the caller must return from `wWinMain` so
    /// that the copy takes over.
    restarted_with_uiaccess,

    /// UIAccess could not be obtained. The overlay still works, but system UI such as Alt+Tab and
    /// the Start menu draws above it.
    failed,
};

struct bootstrap_report {
    bootstrap_result result = bootstrap_result::failed;

    /// The Win32 error behind `failed`; 0 otherwise.
    std::uint32_t win32_error = 0;
};

/// Makes sure the process runs with `TokenUIAccess` set. If it does not, borrows `SE_TCB_NAME`
/// from Winlogon to set the flag on a copy of the process token and relaunches the exe with it.
[[nodiscard]] bootstrap_report prepare() noexcept;

/// True if the process token has `TokenUIAccess` set.
[[nodiscard]] bool is_uiaccess_enabled() noexcept;

} // namespace privacy_screen::app::uiaccess
