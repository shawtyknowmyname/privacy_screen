// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/system_probe.hpp"

namespace privacy_screen::win::system {

/// Takes the snapshot from the terminal services process list, the top-level windows of the
/// calling thread's desktop and `SM_REMOTESESSION`. Main thread only, since the windows are those
/// of the thread's desktop.
class system_probe_impl final : public core::ports::system_probe {
public:
    [[nodiscard]] std::optional<core::system_snapshot> capture() noexcept override;
};

} // namespace privacy_screen::win::system
