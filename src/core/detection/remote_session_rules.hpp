// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/detection.hpp"
#include "core/domain/system_snapshot.hpp"

#include <cstddef>
#include <span>
#include <string>

namespace privacy_screen::core {

/// How many `rustdesk.exe` processes the session has while RustDesk serves an incoming session:
/// the main process, the connection manager and the stream worker. It runs one while idle and two
/// while asking the user to accept.
inline constexpr std::size_t rustdesk_session_process_count = 3;

/// Looks for a remote session in `snapshot`: Remote Desktop, AnyDesk, RustDesk, TeamViewer, then
/// the processes in `watched_processes`, whose names match without regard to case. The first rule
/// that finds a session decides, so a tool with its own rule is named as such even when its
/// executable is also on the watch list.
[[nodiscard]] detection
detect_remote_session(const system_snapshot&       snapshot,
                      std::span<const std::string> watched_processes) noexcept;

} // namespace privacy_screen::core
