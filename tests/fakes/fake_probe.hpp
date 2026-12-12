// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/system_probe.hpp"

#include <optional>

namespace privacy_screen::tests::fakes {

/// Returns the scripted snapshot, or a failure when `next` is empty, and counts the captures.
class fake_probe final : public core::ports::system_probe {
public:
    std::optional<core::system_snapshot> next     = core::system_snapshot{};
    int                                  captures = 0;

    std::optional<core::system_snapshot> capture() noexcept override {
        ++captures;
        return next;
    }
};

} // namespace privacy_screen::tests::fakes
