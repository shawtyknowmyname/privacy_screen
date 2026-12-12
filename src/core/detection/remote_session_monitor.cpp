// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/detection/remote_session_monitor.hpp"

#include "core/detection/remote_session_rules.hpp"

namespace privacy_screen::core {

const detection& remote_session_monitor::poll(time_point now, const settings& current) noexcept {
    if (probe_ == nullptr || current.mode != operation_mode::auto_remote) {
        // A verdict from before a mode switch would be stale by the time auto-detect resumes.
        next_look_.reset();
        verdict_ = {};
        return verdict_;
    }
    if (!next_look_.has_value() || now >= *next_look_) {
        next_look_          = now + interval;
        const auto snapshot = probe_->capture();
        verdict_            = snapshot.has_value()
                                  ? detect_remote_session(*snapshot, current.auto_detect.processes)
                                  : detection{};
    }
    return verdict_;
}

} // namespace privacy_screen::core
