// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "platform/win/display/screen_controller.hpp"

namespace privacy_screen::tests::fakes {

/// Scripted `screen_controller`: `blank_local()` succeeds or fails per
/// `blank_succeeds`; tests set `blanked` directly to simulate the controller
/// recovering on its own.
class fake_screen final : public win::display::screen_controller {
public:
    bool blank_succeeds = true;
    bool blanked        = false;

    bool blank_local() noexcept override {
        blanked = blank_succeeds;
        return blanked;
    }

    bool restore_local() noexcept override {
        blanked = false;
        return true;
    }

    [[nodiscard]] bool is_blanked() const noexcept override {
        return blanked;
    }
};

} // namespace privacy_screen::tests::fakes
