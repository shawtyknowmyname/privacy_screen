// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "platform/win/remote/remote_session_detector.hpp"

#include <string>
#include <string_view>

namespace privacy_screen::tests::fakes {

/// Scripted `remote_session_detector`: `poll()` returns the scripted state
/// and counts calls so tests can assert poll volume.
class fake_detector final : public win::remote::remote_session_detector {
public:
    state       next_state    = state::no_remote;
    std::string next_evidence;
    int         poll_count    = 0;

    state poll() noexcept override {
        ++poll_count;
        return next_state;
    }

    std::string_view last_evidence() const noexcept override {
        return next_evidence;
    }
};

} // namespace privacy_screen::tests::fakes
