// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/remote/composite_detector.hpp"

namespace privacy_screen::win::remote {

void composite_detector::add(core::ports::remote_session_detector* inner) {
    if (inner != nullptr) {
        inner_.push_back(inner);
    }
}

core::detection_state composite_detector::poll() noexcept {
    state best = state::no_remote;
    for (auto* d : inner_) {
        if (d == nullptr) {
            continue;
        }
        const auto s = d->poll();
        if (s == state::remote_active) {
            last_evidence_ = std::string{d->last_evidence()};
            return state::remote_active;
        }
        if (s == state::unknown && best == state::no_remote) {
            best = state::unknown;
        }
    }
    last_evidence_.clear();
    return best;
}

std::string_view composite_detector::last_evidence() const noexcept {
    return last_evidence_;
}

} // namespace privacy_screen::win::remote
