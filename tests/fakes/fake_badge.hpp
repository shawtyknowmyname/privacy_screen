// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/status_indicator.hpp"

namespace privacy_screen::tests::fakes {

/// Keeps the last view it was asked to show.
class fake_badge final : public core::ports::status_indicator {
public:
    core::badge_view shown;

    void reconcile(const core::badge_view& view) noexcept override {
        shown = view;
    }
};

} // namespace privacy_screen::tests::fakes
