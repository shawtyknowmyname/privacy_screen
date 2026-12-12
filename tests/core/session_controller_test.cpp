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

void tick_without_remote(ps::session_controller& session, ps::session_controller::time_point at) {
    session.tick(at, ps::detection_state::no_remote, {});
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

TEST(session_controller, reset_stops_a_running_timer) {
    ps::session_controller session{ps::settings{}};
    session.request_activate(ps::trigger::hotkey, t0);
    session.reset();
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

TEST(session_controller, auto_detect_records_what_the_detector_saw) {
    ps::session_controller session{auto_remote_settings()};
    session.tick(t0, ps::detection_state::remote_active, "AnyDesk session");
    session.tick(t0 + milliseconds(1000), ps::detection_state::remote_active, "AnyDesk session");

    EXPECT_EQ(session.snapshot().state, ps::session_state::arming);
    EXPECT_EQ(session.snapshot().cause, ps::trigger::auto_remote);
    EXPECT_EQ(session.snapshot().evidence, "AnyDesk session");
    EXPECT_EQ(ps::describe_cause(session.snapshot()), "auto: AnyDesk session");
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
