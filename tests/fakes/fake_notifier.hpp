// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/notifier.hpp"

#include <algorithm>
#include <string_view>
#include <vector>

namespace privacy_screen::tests::fakes {

/// Records every notification so tests can assert what the user was told.
class fake_notifier final : public core::ports::notifier {
public:
    std::vector<core::notification> shown;

    void show(const core::notification& message) noexcept override {
        shown.push_back(message);
    }

    [[nodiscard]] long count(std::string_view title) const {
        return static_cast<long>(std::ranges::count(shown, title, &core::notification::title));
    }
};

} // namespace privacy_screen::tests::fakes
