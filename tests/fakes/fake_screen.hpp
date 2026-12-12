// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/screen_controller.hpp"

#include <functional>

namespace privacy_screen::tests::fakes {

/// Scripted `screen_controller` that keeps the display state itself. Covering succeeds per
/// `cover_succeeds` and is retried by every reconcile, like the real overlay. `while_covering` runs
/// inside the attempt, the way a message pumped during a COM call would.
class fake_screen final : public core::ports::screen_controller {
public:
    bool                  cover_succeeds   = true;
    bool                  capture_excluded = true;
    bool                  covered          = false;
    bool                  dimmed           = false;
    int                   reconciles       = 0;
    int                   invalidations    = 0;
    int                   cover_attempts   = 0;
    int                   uncover_calls    = 0;
    std::function<void()> while_covering;

    core::display_report reconcile(const core::display_target& target) noexcept override {
        ++reconciles;
        dimmed = target.dimmed;
        if (target.covered && !covered) {
            ++cover_attempts;
            if (while_covering) {
                while_covering();
            }
            covered = cover_succeeds;
        } else if (!target.covered && covered) {
            ++uncover_calls;
            covered = false;
        }
        return {.covered = covered, .capture_excluded = covered && capture_excluded};
    }

    void invalidate() noexcept override {
        ++invalidations;
    }
};

} // namespace privacy_screen::tests::fakes
