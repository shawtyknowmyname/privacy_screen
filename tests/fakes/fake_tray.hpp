// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/tray_ui.hpp"

#include <vector>

namespace privacy_screen::tests::fakes {

/// Records every view it is asked to render.
class fake_tray final : public core::ports::tray_ui {
public:
    std::vector<core::tray_view> rendered;

    bool install(command_handler /*on_command*/) override {
        return true;
    }

    void remove() noexcept override {}

    void render(const core::tray_view& view) noexcept override {
        rendered.push_back(view);
    }
};

} // namespace privacy_screen::tests::fakes
