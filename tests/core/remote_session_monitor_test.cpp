// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/detection/remote_session_monitor.hpp"

#include "fakes/fake_probe.hpp"

#include <gtest/gtest.h>

#include <chrono>

namespace ps    = privacy_screen::core;
namespace fakes = privacy_screen::tests::fakes;

using ps::detection_state;
using std::chrono::milliseconds;

namespace {

const ps::remote_session_monitor::time_point t0{};

ps::settings in_mode(ps::operation_mode mode) {
    ps::settings settings;
    settings.mode = mode;
    return settings;
}

const ps::settings auto_detect = in_mode(ps::operation_mode::auto_remote);

ps::system_snapshot remote_desktop() {
    return {.remote_session = true};
}

} // namespace

TEST(remote_session_monitor, finds_a_remote_session_in_auto_detect_mode) {
    fakes::fake_probe probe;
    probe.next = remote_desktop();
    ps::remote_session_monitor monitor{&probe};

    const auto& verdict = monitor.poll(t0, auto_detect);
    EXPECT_EQ(verdict.state, detection_state::remote_active);
    ASSERT_TRUE(verdict.session.has_value());
    EXPECT_EQ(verdict.session->tool, ps::remote_tool::remote_desktop);
}

// No other mode acts on the verdict, so looking would only cost CPU.
TEST(remote_session_monitor, does_not_look_outside_auto_detect_mode) {
    fakes::fake_probe          probe;
    ps::remote_session_monitor monitor{&probe};

    for (const auto mode : {ps::operation_mode::manual, ps::operation_mode::always_on}) {
        EXPECT_EQ(monitor.poll(t0, in_mode(mode)).state, detection_state::unknown);
    }
    EXPECT_EQ(probe.captures, 0);
}

TEST(remote_session_monitor, looks_at_most_every_interval_and_keeps_the_verdict_between) {
    fakes::fake_probe          probe;
    ps::remote_session_monitor monitor{&probe};

    (void)monitor.poll(t0, auto_detect);
    probe.next = remote_desktop();
    EXPECT_EQ(monitor.poll(t0 + milliseconds(400), auto_detect).state, detection_state::no_remote);
    EXPECT_EQ(probe.captures, 1);

    EXPECT_EQ(monitor.poll(t0 + ps::remote_session_monitor::interval, auto_detect).state,
              detection_state::remote_active);
    EXPECT_EQ(probe.captures, 2);
}

// "Could not look" must not read as "no remote session", which would end an auto-detected one.
TEST(remote_session_monitor, a_failed_first_look_is_unknown) {
    fakes::fake_probe probe;
    probe.next.reset();
    ps::remote_session_monitor monitor{&probe};

    EXPECT_EQ(monitor.poll(t0, auto_detect).state, detection_state::unknown);
}

// Nor as a change of verdict, which would restart the policy's debounce.
TEST(remote_session_monitor, a_failed_look_keeps_the_last_verdict) {
    fakes::fake_probe probe;
    probe.next = remote_desktop();
    ps::remote_session_monitor monitor{&probe};
    (void)monitor.poll(t0, auto_detect);

    probe.next.reset();
    const auto& verdict = monitor.poll(t0 + ps::remote_session_monitor::interval, auto_detect);

    EXPECT_EQ(probe.captures, 2);
    EXPECT_EQ(verdict.state, detection_state::remote_active);
    ASSERT_TRUE(verdict.session.has_value());
    EXPECT_EQ(verdict.session->tool, ps::remote_tool::remote_desktop);
}

TEST(remote_session_monitor, looks_again_at_once_when_auto_detect_resumes) {
    fakes::fake_probe probe;
    probe.next = remote_desktop();
    ps::remote_session_monitor monitor{&probe};

    (void)monitor.poll(t0, auto_detect);
    EXPECT_EQ(monitor.poll(t0 + milliseconds(100), in_mode(ps::operation_mode::manual)).state,
              detection_state::unknown);
    EXPECT_EQ(monitor.poll(t0 + milliseconds(200), auto_detect).state,
              detection_state::remote_active);
    EXPECT_EQ(probe.captures, 2);
}

TEST(remote_session_monitor, matches_the_watch_list_of_the_current_settings) {
    fakes::fake_probe probe;
    probe.next = ps::system_snapshot{.processes = {{7, "custom_viewer.exe"}}};
    ps::remote_session_monitor monitor{&probe};

    auto settings                  = auto_detect;
    settings.auto_detect.processes = {"custom_viewer.exe"};
    const auto& verdict            = monitor.poll(t0, settings);

    ASSERT_TRUE(verdict.session.has_value());
    EXPECT_EQ(verdict.session->tool, ps::remote_tool::watched_process);
    EXPECT_EQ(verdict.session->evidence, "custom_viewer.exe");
}

TEST(remote_session_monitor, without_a_probe_the_verdict_is_unknown) {
    ps::remote_session_monitor monitor{nullptr};

    EXPECT_EQ(monitor.poll(t0, auto_detect).state, detection_state::unknown);
}
