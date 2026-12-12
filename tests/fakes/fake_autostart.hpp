// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/ports/autostart.hpp"

#include <deque>
#include <optional>
#include <utility>

namespace privacy_screen::tests::fakes {

/// Holds every request until the test answers it, the way the real port answers later.
class fake_autostart final : public core::ports::autostart {
public:
    struct request {
        /// Empty for a query.
        std::optional<bool> enable;
        result_handler      done;
    };

    std::deque<request> pending;
    bool                refuse_requests = false;

    bool query(result_handler done) noexcept override {
        return add({.enable = std::nullopt, .done = std::move(done)});
    }

    bool set_enabled(bool enabled, result_handler done) noexcept override {
        return add({.enable = enabled, .done = std::move(done)});
    }

    /// Answers the oldest request still waiting.
    void answer(std::optional<bool> enabled) {
        auto oldest = std::move(pending.front());
        pending.pop_front();
        oldest.done(enabled);
    }

private:
    bool add(request next) noexcept {
        if (refuse_requests) {
            return false;
        }
        pending.push_back(std::move(next));
        return true;
    }
};

} // namespace privacy_screen::tests::fakes
