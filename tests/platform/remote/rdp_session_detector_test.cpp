// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

// Smoke test assumes the test runs in a local user session, not over
// Remote Desktop. CI runners and a dev's own console both satisfy that;
// running the test suite over an active RDP session would legitimately
// report `remote_active` and fail these cases.

#include "platform/win/remote/rdp_session_detector.hpp"

#include <gtest/gtest.h>

using privacy_screen::win::remote::rdp_session_detector;
using privacy_screen::win::remote::remote_session_detector;

TEST(rdp_session_detector, reports_no_remote_in_local_session) {
    rdp_session_detector det;
    EXPECT_EQ(det.poll(), remote_session_detector::state::no_remote);
}

TEST(rdp_session_detector, evidence_is_empty_when_idle) {
    rdp_session_detector det;
    (void)det.poll();
    EXPECT_TRUE(det.last_evidence().empty());
}

TEST(rdp_session_detector, repeated_polls_are_stable) {
    rdp_session_detector det;
    const auto           first  = det.poll();
    const auto           second = det.poll();
    const auto           third  = det.poll();
    EXPECT_EQ(first, second);
    EXPECT_EQ(second, third);
}
