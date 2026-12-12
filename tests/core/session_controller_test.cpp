// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/session/session_controller.hpp"

#include "fakes/recording_log_sink.hpp"

#include <gtest/gtest.h>

#include <chrono>

namespace ps    = privacy_screen::core;
namespace fakes = privacy_screen::tests::fakes;

using std::chrono::milliseconds;

namespace {

constexpr ps::session_controller::time_point t0{};

ps::settings auto_remote_settings() {
    ps::settings s;
    s.mode                            = ps::operation_mode::auto_remote;
    s.auto_detect.activate_delay_ms   = 1000;
    s.auto_detect.deactivate_delay_ms = 1000;
    return s;
}

const ps::detection anydesk_session{
    .state   = ps::detection_state::remote_active,
    .session = ps::detected_session{.tool     = ps::remote_tool::anydesk,
                                    .evidence = "window class ad_watermark#48"}};

void tick_without_remote(ps::session_controller& session, ps::session_controller::time_point at) {
    session.tick(at, {.state = ps::detection_state::no_remote});
}

// Lets detection turn privacy mode on and waits until it is fully on.
void activate_by_detection(ps::session_controller& session) {
    for (const int ms : {0, 1000, 2000}) {
        session.tick(t0 + milliseconds(ms), anydesk_session);
    }
}

ps::settings with_mode(ps::settings s, ps::operation_mode mode) {
    s.mode = mode;
    return s;
}

// Always-on asks for privacy mode once the policy has seen the detector state, on the second tick,
// and the last tick outlasts arming.
void activate_always_on(ps::session_controller& session) {
    for (const int ms : {0, 1, 1000}) {
        tick_without_remote(session, t0 + milliseconds(ms));
    }
}

} // namespace

TEST(session_controller, applies_a_request_before_returning) {
    ps::session_controller session{ps::settings{}};
    session.request_activate(ps::trigger::hotkey, t0);

    EXPECT_EQ(session.snapshot().state, ps::session_state::arming);
    EXPECT_FALSE(session.wants_blank());
}

TEST(session_controller, arming_ends_after_the_configured_time) {
    ps::settings s;
    s.transitions.arming_ms = 300;
    ps::session_controller session{s};
    session.request_activate(ps::trigger::hotkey, t0);

    tick_without_remote(session, t0 + milliseconds(299));
    EXPECT_EQ(session.snapshot().state, ps::session_state::arming);

    tick_without_remote(session, t0 + milliseconds(300));
    EXPECT_EQ(session.snapshot().state, ps::session_state::active);
    EXPECT_TRUE(session.wants_blank());
}

TEST(session_controller, toggle_turns_off_while_arming_and_on_while_disarming) {
    ps::session_controller session{ps::settings{}};
    session.toggle(ps::trigger::hotkey, t0);
    session.toggle(ps::trigger::hotkey, t0);
    EXPECT_EQ(session.snapshot().state, ps::session_state::idle);

    session.toggle(ps::trigger::hotkey, t0);
    tick_without_remote(session, t0 + milliseconds(1000));
    session.toggle(ps::trigger::hotkey, t0 + milliseconds(1000));
    EXPECT_EQ(session.snapshot().state, ps::session_state::disarming);

    session.toggle(ps::trigger::hotkey, t0 + milliseconds(1000));
    EXPECT_EQ(session.snapshot().state, ps::session_state::active);
}

TEST(session_controller, stopping_cancels_a_running_timer) {
    ps::session_controller session{ps::settings{}};
    session.request_activate(ps::trigger::hotkey, t0);
    session.stop(t0);
    tick_without_remote(session, t0 + milliseconds(1000));

    EXPECT_EQ(session.snapshot().state, ps::session_state::idle);
}

TEST(session_controller, timer_events_keep_the_cause_of_the_request) {
    ps::session_controller session{ps::settings{}};
    session.request_activate(ps::trigger::tray_menu, t0);
    tick_without_remote(session, t0 + milliseconds(1000));

    EXPECT_EQ(session.snapshot().state, ps::session_state::active);
    EXPECT_EQ(session.snapshot().cause, ps::trigger::tray_menu);
}

TEST(session_controller, auto_detect_records_what_detection_found) {
    ps::session_controller session{auto_remote_settings()};
    session.tick(t0, anydesk_session);
    session.tick(t0 + milliseconds(1000), anydesk_session);

    EXPECT_EQ(session.snapshot().state, ps::session_state::arming);
    EXPECT_EQ(session.snapshot().cause, ps::trigger::auto_remote);
    EXPECT_EQ(session.snapshot().detected, anydesk_session.session);
    EXPECT_EQ(ps::describe_cause(session.snapshot()),
              "auto: AnyDesk (window class ad_watermark#48)");
}

TEST(session_controller, the_log_names_a_tool_that_needs_no_evidence) {
    ps::session_snapshot snapshot{
        .cause    = ps::trigger::auto_remote,
        .detected = ps::detected_session{.tool = ps::remote_tool::remote_desktop}};

    EXPECT_EQ(ps::describe_cause(snapshot), "auto: Remote Desktop");
}

// Stopping when the session ends is detection's doing, but there is nothing left to name.
TEST(session_controller, the_log_reads_plain_auto_without_a_detected_session) {
    const ps::session_snapshot snapshot{.cause = ps::trigger::auto_remote};

    EXPECT_EQ(ps::describe_cause(snapshot), "auto");
}

TEST(session_controller, logs_each_state_change_with_its_cause) {
    const fakes::scoped_recording_log log;
    ps::session_controller            session{ps::settings{}};
    session.request_activate(ps::trigger::hotkey, t0);
    tick_without_remote(session, t0 + milliseconds(1000));

    const auto records = log.records();
    ASSERT_EQ(records.size(), 2U);
    EXPECT_EQ(records[0].message, "State idle -> arming (hotkey)");
    EXPECT_EQ(records[1].message, "State arming -> active (hotkey)");
}

// Closing the app is routine, so the log must not read like something went wrong.
TEST(session_controller, logs_a_stop_as_the_app_closing) {
    ps::session_controller session{ps::settings{}};
    session.request_activate(ps::trigger::hotkey, t0);
    tick_without_remote(session, t0 + milliseconds(1000));
    const fakes::scoped_recording_log log;

    session.stop(t0 + milliseconds(2000));

    const auto records = log.records();
    ASSERT_EQ(records.size(), 1U);
    EXPECT_EQ(records[0].message, "State active -> idle (exit)");
    EXPECT_EQ(session.snapshot().state, ps::session_state::idle);
}

TEST(session_controller, switching_auto_detect_off_ends_the_activation_it_raised) {
    ps::session_controller session{auto_remote_settings()};
    activate_by_detection(session);
    ASSERT_EQ(session.snapshot().state, ps::session_state::active);

    session.update_settings(with_mode(auto_remote_settings(), ps::operation_mode::manual),
                            t0 + milliseconds(2000));

    EXPECT_EQ(session.snapshot().state, ps::session_state::disarming);
    EXPECT_EQ(session.snapshot().cause, ps::trigger::settings);
}

TEST(session_controller, switching_auto_detect_off_keeps_an_activation_the_user_started) {
    ps::session_controller session{auto_remote_settings()};
    session.request_activate(ps::trigger::hotkey, t0);
    tick_without_remote(session, t0 + milliseconds(1000));

    session.update_settings(with_mode(auto_remote_settings(), ps::operation_mode::manual),
                            t0 + milliseconds(1000));

    EXPECT_EQ(session.snapshot().state, ps::session_state::active);
}

TEST(session_controller, switching_to_always_on_keeps_the_activation) {
    ps::session_controller session{auto_remote_settings()};
    activate_by_detection(session);

    session.update_settings(with_mode(auto_remote_settings(), ps::operation_mode::always_on),
                            t0 + milliseconds(2000));

    EXPECT_EQ(session.snapshot().state, ps::session_state::active);
}

TEST(session_controller, leaving_always_on_ends_its_activation) {
    const auto             always_on = with_mode(ps::settings{}, ps::operation_mode::always_on);
    ps::session_controller session{always_on};
    activate_always_on(session);
    ASSERT_EQ(session.snapshot().state, ps::session_state::active);

    session.update_settings(with_mode(always_on, ps::operation_mode::manual),
                            t0 + milliseconds(1000));

    EXPECT_EQ(session.snapshot().state, ps::session_state::disarming);
}

// Ending the activation first would uncover the display during the session until auto-detect
// turned privacy mode on again.
TEST(session_controller, switching_from_always_on_to_auto_detect_keeps_a_session_covered) {
    ps::session_controller session{
        with_mode(auto_remote_settings(), ps::operation_mode::always_on)};
    activate_always_on(session);
    ASSERT_EQ(session.snapshot().state, ps::session_state::active);

    session.update_settings(auto_remote_settings(), t0 + milliseconds(1000));
    for (int ms = 1000; ms <= 5000; ms += 100) {
        session.tick(t0 + milliseconds(ms), anydesk_session);
        ASSERT_EQ(session.snapshot().state, ps::session_state::active) << ms << " ms";
    }

    EXPECT_EQ(session.snapshot().cause, ps::trigger::auto_remote);
    EXPECT_EQ(session.snapshot().detected, anydesk_session.session);
}

TEST(session_controller, auto_detect_ends_privacy_mode_from_always_on_without_a_session) {
    ps::session_controller session{
        with_mode(auto_remote_settings(), ps::operation_mode::always_on)};
    activate_always_on(session);
    ASSERT_EQ(session.snapshot().state, ps::session_state::active);

    session.update_settings(auto_remote_settings(), t0 + milliseconds(1000));
    tick_without_remote(session, t0 + milliseconds(1100));
    tick_without_remote(session, t0 + milliseconds(1500));
    EXPECT_EQ(session.snapshot().state, ps::session_state::active);

    tick_without_remote(session, t0 + milliseconds(2100));
    EXPECT_EQ(session.snapshot().state, ps::session_state::disarming);
}

TEST(session_controller, a_change_that_keeps_the_mode_keeps_the_activation) {
    ps::session_controller session{auto_remote_settings()};
    activate_by_detection(session);
    auto other_option              = auto_remote_settings();
    other_option.indicator.enabled = false;

    session.update_settings(other_option, t0 + milliseconds(2000));

    EXPECT_EQ(session.snapshot().state, ps::session_state::active);
}
