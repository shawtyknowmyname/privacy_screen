// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/screen_controller.hpp"

#include <functional>

namespace privacy_screen::tests::fakes {

/// Scripted `screen_controller`: `blank_local()` succeeds or fails per
/// `blank_succeeds`; tests set `blanked` directly to simulate the controller
/// recovering on its own. `while_blanking` runs inside `blank_local()`, the way
/// a message pumped during a COM call would.
class fake_screen final : public core::ports::screen_controller {
public:
    bool                  blank_succeeds = true;
    bool                  blanked        = false;
    int                   blank_calls    = 0;
    int                   restore_calls  = 0;
    std::function<void()> while_blanking;

    bool blank_local() noexcept override {
        ++blank_calls;
        if (while_blanking) {
            while_blanking();
        }
        blanked = blank_succeeds;
        return blanked;
    }

    bool restore_local() noexcept override {
        ++restore_calls;
        blanked = false;
        return true;
    }

    [[nodiscard]] bool is_blanked() const noexcept override {
        return blanked;
    }
};

} // namespace privacy_screen::tests::fakes
