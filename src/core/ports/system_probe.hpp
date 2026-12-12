// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/domain/system_snapshot.hpp"

#include <optional>

namespace privacy_screen::core::ports {

/// Looks at the processes and windows of the user's session.
class system_probe {
public:
    system_probe()                               = default;
    system_probe(const system_probe&)            = delete;
    system_probe(system_probe&&)                 = delete;
    system_probe& operator=(const system_probe&) = delete;
    system_probe& operator=(system_probe&&)      = delete;
    virtual ~system_probe()                      = default;

    /// Nothing when the system could not be enumerated, which tells "no remote session" apart
    /// from "could not look".
    [[nodiscard]] virtual std::optional<system_snapshot> capture() noexcept = 0;
};

} // namespace privacy_screen::core::ports
