// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/session/session_state_machine.hpp"

#include <gtest/gtest.h>

namespace ps = privacy_screen::core;

namespace {

constexpr ps::session_event make_event(ps::session_event_kind k) {
    return {k, ps::trigger::hotkey};
}

} // namespace

TEST(session_state_machine, starts_idle) {
    ps::session_state_machine sm;
    EXPECT_EQ(sm.current(), ps::session_state::idle);
}

TEST(session_state_machine, idle_to_arming_on_activate) {
    ps::session_state_machine sm;
    auto                      fx = sm.apply(make_event(ps::session_event_kind::activate_requested));
    EXPECT_EQ(sm.current(), ps::session_state::arming);
    EXPECT_TRUE(fx.start_arming_timer);
    EXPECT_TRUE(fx.notify);
    EXPECT_FALSE(fx.enter_blank);
    EXPECT_FALSE(fx.enter_restore);
}

TEST(session_state_machine, arming_to_active_on_timer_elapsed) {
    ps::session_state_machine sm;
    sm.apply(make_event(ps::session_event_kind::activate_requested));

    auto fx = sm.apply(make_event(ps::session_event_kind::arming_elapsed));
    EXPECT_EQ(sm.current(), ps::session_state::active);
    EXPECT_TRUE(fx.enter_blank);
    EXPECT_TRUE(fx.notify);
    EXPECT_FALSE(fx.enter_restore);
}

TEST(session_state_machine, arming_cancelled_by_deactivate) {
    ps::session_state_machine sm;
    sm.apply(make_event(ps::session_event_kind::activate_requested));

    auto fx = sm.apply(make_event(ps::session_event_kind::deactivate_requested));
    EXPECT_EQ(sm.current(), ps::session_state::idle);
    EXPECT_TRUE(fx.notify);
    EXPECT_FALSE(fx.enter_restore);
    EXPECT_FALSE(fx.enter_blank);
}

TEST(session_state_machine, active_to_disarming_on_deactivate) {
    ps::session_state_machine sm;
    sm.apply(make_event(ps::session_event_kind::activate_requested));
    sm.apply(make_event(ps::session_event_kind::arming_elapsed));

    auto fx = sm.apply(make_event(ps::session_event_kind::deactivate_requested));
    EXPECT_EQ(sm.current(), ps::session_state::disarming);
    EXPECT_TRUE(fx.enter_restore);
    EXPECT_TRUE(fx.start_disarming_timer);
    EXPECT_TRUE(fx.notify);
}

TEST(session_state_machine, disarming_to_idle_on_timer_elapsed) {
    ps::session_state_machine sm;
    sm.apply(make_event(ps::session_event_kind::activate_requested));
    sm.apply(make_event(ps::session_event_kind::arming_elapsed));
    sm.apply(make_event(ps::session_event_kind::deactivate_requested));

    auto fx = sm.apply(make_event(ps::session_event_kind::disarming_elapsed));
    EXPECT_EQ(sm.current(), ps::session_state::idle);
    EXPECT_TRUE(fx.notify);
    EXPECT_FALSE(fx.enter_restore);
}

TEST(session_state_machine, disarming_then_activate_jumps_straight_to_active) {
    ps::session_state_machine sm;
    sm.apply(make_event(ps::session_event_kind::activate_requested));
    sm.apply(make_event(ps::session_event_kind::arming_elapsed));
    sm.apply(make_event(ps::session_event_kind::deactivate_requested));
    // Disarming; user changes mind inside the disarm window.

    auto fx = sm.apply(make_event(ps::session_event_kind::activate_requested));
    EXPECT_EQ(sm.current(), ps::session_state::active);
    EXPECT_TRUE(fx.enter_blank);
    EXPECT_TRUE(fx.notify);
    EXPECT_FALSE(fx.start_arming_timer);
}

TEST(session_state_machine, panic_from_active_restores_and_idles) {
    ps::session_state_machine sm;
    sm.apply(make_event(ps::session_event_kind::activate_requested));
    sm.apply(make_event(ps::session_event_kind::arming_elapsed));

    auto fx = sm.apply(make_event(ps::session_event_kind::panic));
    EXPECT_EQ(sm.current(), ps::session_state::idle);
    EXPECT_TRUE(fx.enter_restore);
    EXPECT_TRUE(fx.notify);
}

TEST(session_state_machine, panic_from_arming_restores_and_idles) {
    ps::session_state_machine sm;
    sm.apply(make_event(ps::session_event_kind::activate_requested));

    auto fx = sm.apply(make_event(ps::session_event_kind::panic));
    EXPECT_EQ(sm.current(), ps::session_state::idle);
    EXPECT_TRUE(fx.enter_restore);
    EXPECT_TRUE(fx.notify);
}

TEST(session_state_machine, panic_from_idle_is_defensive_noop_state) {
    ps::session_state_machine sm;

    auto fx = sm.apply(make_event(ps::session_event_kind::panic));
    EXPECT_EQ(sm.current(), ps::session_state::idle);
    // Defensive restore + notify: panic from idle means "restore everything now".
    EXPECT_TRUE(fx.enter_restore);
    EXPECT_TRUE(fx.notify);
}

TEST(session_state_machine, unknown_transitions_are_ignored) {
    ps::session_state_machine sm;

    auto fx = sm.apply(make_event(ps::session_event_kind::disarming_elapsed));
    EXPECT_EQ(sm.current(), ps::session_state::idle);
    EXPECT_FALSE(fx.enter_blank);
    EXPECT_FALSE(fx.enter_restore);
    EXPECT_FALSE(fx.notify);
}

TEST(session_state_machine, reset_to_idle_hard_resets_state) {
    ps::session_state_machine sm;
    sm.apply(make_event(ps::session_event_kind::activate_requested));
    sm.apply(make_event(ps::session_event_kind::arming_elapsed));
    EXPECT_EQ(sm.current(), ps::session_state::active);

    sm.reset_to_idle();
    EXPECT_EQ(sm.current(), ps::session_state::idle);
}

TEST(session_state_machine, full_happy_path) {
    ps::session_state_machine sm;
    EXPECT_EQ(sm.current(), ps::session_state::idle);

    sm.apply(make_event(ps::session_event_kind::activate_requested));
    EXPECT_EQ(sm.current(), ps::session_state::arming);

    sm.apply(make_event(ps::session_event_kind::arming_elapsed));
    EXPECT_EQ(sm.current(), ps::session_state::active);

    sm.apply(make_event(ps::session_event_kind::deactivate_requested));
    EXPECT_EQ(sm.current(), ps::session_state::disarming);

    sm.apply(make_event(ps::session_event_kind::disarming_elapsed));
    EXPECT_EQ(sm.current(), ps::session_state::idle);
}
