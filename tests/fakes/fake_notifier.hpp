// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "platform/win/notifier/notifier.hpp"

#include <algorithm>
#include <vector>

namespace privacy_screen::tests::fakes {

/// Records every notification so tests can assert what the user was told.
class fake_notifier final : public win::notifier::notifier {
public:
    std::vector<core::session_state> announced_states;
    int                              blank_failed_count = 0;

    void announce_state(core::session_state new_state,
                        std::string_view /*reason*/) noexcept override {
        announced_states.push_back(new_state);
    }

    void announce_blank_failed() noexcept override {
        ++blank_failed_count;
    }

    void announce(std::string_view /*title*/,
                  std::string_view /*body*/) noexcept override {}

    [[nodiscard]] long count(core::session_state s) const {
        return static_cast<long>(std::count(announced_states.begin(),
                                            announced_states.end(), s));
    }
};

} // namespace privacy_screen::tests::fakes
