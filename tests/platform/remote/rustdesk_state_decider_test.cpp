// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/remote/detail/rustdesk_state_decider.hpp"

#include <gtest/gtest.h>

using privacy_screen::win::remote::detail::decide_rustdesk_state;
using privacy_screen::win::remote::detail::rustdesk_active_process_count;
using state = privacy_screen::win::remote::remote_session_detector::state;

TEST(rustdesk_state_decider, nullopt_is_unknown) {
    EXPECT_EQ(decide_rustdesk_state(std::nullopt), state::unknown);
}

TEST(rustdesk_state_decider, zero_processes_is_no_remote) {
    EXPECT_EQ(decide_rustdesk_state(std::size_t{0}), state::no_remote);
}

TEST(rustdesk_state_decider, one_process_idle_is_no_remote) {
    EXPECT_EQ(decide_rustdesk_state(std::size_t{1}), state::no_remote);
}

TEST(rustdesk_state_decider, two_processes_prompt_is_no_remote) {
    // Regression: prompt baseline (main + `--cm` dialog) must not trigger.
    EXPECT_EQ(decide_rustdesk_state(std::size_t{2}), state::no_remote);
}

TEST(rustdesk_state_decider, threshold_count_is_remote_active) {
    EXPECT_EQ(decide_rustdesk_state(rustdesk_active_process_count),
              state::remote_active);
}

TEST(rustdesk_state_decider, four_processes_is_still_remote_active) {
    EXPECT_EQ(decide_rustdesk_state(std::size_t{4}), state::remote_active);
}

TEST(rustdesk_state_decider, huge_count_is_still_remote_active) {
    EXPECT_EQ(decide_rustdesk_state(std::size_t{100}), state::remote_active);
}
