// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cstdint>

namespace privacy_screen::app::uiaccess {

/// Outcome of a UIAccess bootstrap attempt.
enum class bootstrap_result {
    /// Token already has UIAccess; proceed with startup.
    already_granted,

    /// A UIAccess-enabled clone was launched; the caller must return from
    /// `wWinMain` so the child takes over.
    restarted_with_uiaccess,

    /// Elevation failed; the overlay still works but system UI (Alt+Tab,
    /// Start Menu) renders above it.
    failed,
};

struct bootstrap_report {
    bootstrap_result result      = bootstrap_result::failed;
    std::uint32_t    win32_error = 0;
};

/// Ensures the current process has `TokenUIAccess=TRUE` by borrowing
/// `SE_TCB_NAME` from Winlogon, setting the flag on a duplicated token,
/// and relaunching via `CreateProcessAsUser`.
[[nodiscard]] bootstrap_report prepare() noexcept;

/// True iff our process token reports `TokenUIAccess=TRUE`.
[[nodiscard]] bool is_uiaccess_enabled() noexcept;

} // namespace privacy_screen::app::uiaccess
