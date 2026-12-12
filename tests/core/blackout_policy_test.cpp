// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/policy/blackout_policy.hpp"

#include <gtest/gtest.h>

#include <chrono>

namespace ps = privacy_screen::core;

using det_state = ps::detection_state;

namespace {

ps::settings make_auto_remote_settings(std::uint32_t activate_ms   = 1500,
                                       std::uint32_t deactivate_ms = 5000) {
    ps::settings s;
    s.mode                            = ps::operation_mode::auto_remote;
    s.auto_detect.activate_delay_ms   = activate_ms;
    s.auto_detect.deactivate_delay_ms = deactivate_ms;
    return s;
}

ps::blackout_policy::time_point t0 = ps::blackout_policy::clock::time_point{};

ps::blackout_policy::time_point at_ms(std::uint32_t ms) {
    return t0 + std::chrono::milliseconds(ms);
}

} // namespace

TEST(blackout_policy, manual_mode_never_emits) {
    ps::settings s;
    s.mode = ps::operation_mode::manual;
    ps::blackout_policy p(s);

    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(0)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(10000)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(20000)).has_value());
}

TEST(blackout_policy, always_on_activates_when_idle) {
    ps::settings s;
    s.mode = ps::operation_mode::always_on;
    ps::blackout_policy p(s);

    // The first look is a change of verdict, which the policy only notes.
    auto first = p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(0));
    EXPECT_FALSE(first.has_value());

    auto second = p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(1));
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(second->kind, ps::session_event_kind::activate_requested);
    EXPECT_EQ(second->source, ps::trigger::config);
}

TEST(blackout_policy, auto_remote_debounces_activation) {
    ps::blackout_policy p(make_auto_remote_settings(1500, 5000));

    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(0)).has_value());

    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(1000)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(1499)).has_value());

    auto fire = p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(1500));
    ASSERT_TRUE(fire.has_value());
    EXPECT_EQ(fire->kind, ps::session_event_kind::activate_requested);
    EXPECT_EQ(fire->source, ps::trigger::auto_remote);

    // One event per verdict, however long it holds.
    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(1600)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(3000)).has_value());
}

TEST(blackout_policy, auto_remote_debounces_deactivation) {
    ps::blackout_policy p(make_auto_remote_settings(1500, 5000));

    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(0)).has_value());
    auto activated = p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(1500));
    ASSERT_TRUE(activated.has_value());

    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(2000)).has_value());

    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(5000)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(6999)).has_value());

    auto fire = p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(7000));
    ASSERT_TRUE(fire.has_value());
    EXPECT_EQ(fire->kind, ps::session_event_kind::deactivate_requested);
    EXPECT_EQ(fire->source, ps::trigger::auto_remote);

    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(8000)).has_value());
}

TEST(blackout_policy, auto_remote_flip_before_delay_cancels_activation) {
    ps::blackout_policy p(make_auto_remote_settings(1500, 5000));

    // The session goes away before the activate delay is over.
    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(0)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(1000)).has_value());

    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(1100)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(2500)).has_value());
}

// Arming follows the policy's own event, and the policy still has to end privacy mode once the
// session ends.
TEST(blackout_policy, retains_ownership_through_arming_before_deactivating) {
    ps::blackout_policy p(make_auto_remote_settings(1500, 5000));

    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(0)).has_value());
    auto activated = p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(1500));
    ASSERT_TRUE(activated.has_value());
    EXPECT_EQ(activated->kind, ps::session_event_kind::activate_requested);

    EXPECT_FALSE(
        p.evaluate(ps::session_state::arming, det_state::remote_active, at_ms(1600)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::arming, det_state::remote_active, at_ms(1800)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::remote_active, at_ms(2100)).has_value());

    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(2200)).has_value());

    auto fire = p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(7300));
    ASSERT_TRUE(fire.has_value());
    EXPECT_EQ(fire->kind, ps::session_event_kind::deactivate_requested);
    EXPECT_EQ(fire->source, ps::trigger::auto_remote);
}

// Privacy mode the user turned on stays on, however long no remote session is seen.
TEST(blackout_policy, manual_activate_is_not_auto_deactivated) {
    ps::blackout_policy p(make_auto_remote_settings(1500, 5000));

    EXPECT_FALSE(p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(0)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(5000)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(10000)).has_value());

    // The user turns privacy mode on.
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(10100)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(15000)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(60000)).has_value());
}

// Turned off and on again during the session, privacy mode is still the policy's to end.
TEST(blackout_policy, keeps_ownership_across_manual_toggle_during_remote) {
    ps::blackout_policy p(make_auto_remote_settings(1500, 5000));

    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(0)).has_value());
    auto activated = p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(1500));
    ASSERT_TRUE(activated.has_value());
    EXPECT_EQ(activated->source, ps::trigger::auto_remote);

    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::remote_active, at_ms(2000)).has_value());

    // The user turns privacy mode off and on again while the session goes on.
    EXPECT_FALSE(p.evaluate(ps::session_state::disarming, det_state::remote_active, at_ms(2100))
                     .has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(2400)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(2500)).has_value());

    EXPECT_FALSE(
        p.evaluate(ps::session_state::arming, det_state::remote_active, at_ms(2600)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::remote_active, at_ms(2900)).has_value());

    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(3000)).has_value());

    auto fire = p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(8000));
    ASSERT_TRUE(fire.has_value());
    EXPECT_EQ(fire->kind, ps::session_event_kind::deactivate_requested);
    EXPECT_EQ(fire->source, ps::trigger::auto_remote);
}

// Once its session is over, the policy leaves privacy mode the user turns on later alone.
TEST(blackout_policy, releases_ownership_when_idle_and_remote_gone) {
    ps::blackout_policy p(make_auto_remote_settings(1500, 5000));

    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(0)).has_value());
    auto activated = p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(1500));
    ASSERT_TRUE(activated.has_value());

    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(2000)).has_value());
    auto deact = p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(7000));
    ASSERT_TRUE(deact.has_value());

    // Back at idle with no session, the policy lets go.
    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(7300)).has_value());

    // The user turns privacy mode on; sessions that come and go must not end it.
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(8000)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::remote_active, at_ms(9000)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(10000)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(20000)).has_value());
}

// An arming the user cancelled never made privacy mode the policy's, so a later activation by the
// user is theirs to end.
TEST(blackout_policy, arming_cancel_does_not_claim_ownership) {
    ps::blackout_policy p(make_auto_remote_settings(1500, 5000));

    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(0)).has_value());
    auto emitted = p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(1500));
    ASSERT_TRUE(emitted.has_value());

    // The user cancels while privacy mode is turning on.
    EXPECT_FALSE(
        p.evaluate(ps::session_state::arming, det_state::remote_active, at_ms(1600)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(1700)).has_value());

    // The user turns it on later while the session goes on, and then the session ends.
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::remote_active, at_ms(3000)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(5000)).has_value());

    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(10000)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(30000)).has_value());
}

// Always-on turns privacy mode on once per mode change, so that the user can turn it off.
TEST(blackout_policy, always_on_emits_once_per_settings_period) {
    ps::settings s;
    s.mode = ps::operation_mode::always_on;
    ps::blackout_policy p(s);

    // The first look is a change of verdict, which the policy only notes.
    EXPECT_FALSE(p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(0)).has_value());

    auto emitted = p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(1));
    ASSERT_TRUE(emitted.has_value());
    EXPECT_EQ(emitted->source, ps::trigger::config);

    EXPECT_FALSE(p.evaluate(ps::session_state::arming, det_state::no_remote, at_ms(2)).has_value());
    EXPECT_FALSE(p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(3)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::disarming, det_state::no_remote, at_ms(4)).has_value());
    EXPECT_FALSE(p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(5)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(60000)).has_value());
}

// After a mode switch the policy no longer owns the activation it raised, so it does not end it.
TEST(blackout_policy, update_settings_releases_ownership) {
    ps::blackout_policy p(make_auto_remote_settings(1500, 5000));

    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(0)).has_value());
    auto activated = p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(1500));
    ASSERT_TRUE(activated.has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::remote_active, at_ms(1600)).has_value());

    ps::settings manual = make_auto_remote_settings();
    manual.mode         = ps::operation_mode::manual;
    p.update_settings(manual, at_ms(1700));
    p.update_settings(make_auto_remote_settings(1500, 5000), at_ms(1800));

    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(2000)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(10000)).has_value());
}

TEST(blackout_policy, switching_back_to_always_on_rearms_it) {
    ps::settings s;
    s.mode = ps::operation_mode::always_on;
    ps::blackout_policy p(s);

    EXPECT_FALSE(p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(0)).has_value());
    auto first = p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(1));
    ASSERT_TRUE(first.has_value());

    EXPECT_FALSE(p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(2)).has_value());

    ps::settings manual = s;
    manual.mode         = ps::operation_mode::manual;
    p.update_settings(manual, at_ms(3));
    p.update_settings(s, at_ms(3));
    auto second = p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(4));
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(second->source, ps::trigger::config);
}

// Turning the badge on or off from the tray must not strand an activation the policy raised.
TEST(blackout_policy, a_change_that_keeps_the_mode_keeps_ownership) {
    ps::blackout_policy p(make_auto_remote_settings(1500, 5000));
    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(0)).has_value());
    ASSERT_TRUE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(1500)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::remote_active, at_ms(1600)).has_value());

    auto other_option              = make_auto_remote_settings(1500, 5000);
    other_option.indicator.enabled = false;
    p.update_settings(other_option, at_ms(1700));

    EXPECT_FALSE(
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(2000)).has_value());
    const auto deactivated =
        p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(7000));
    ASSERT_TRUE(deactivated.has_value());
    EXPECT_EQ(deactivated->kind, ps::session_event_kind::deactivate_requested);
}

// The user turned always-on privacy mode off; toggling another option must not bring it back.
TEST(blackout_policy, a_change_that_keeps_the_mode_keeps_the_always_on_latch) {
    ps::settings s;
    s.mode = ps::operation_mode::always_on;
    ps::blackout_policy p(s);
    EXPECT_FALSE(p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(0)).has_value());
    ASSERT_TRUE(p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(1)).has_value());

    s.indicator.enabled = false;
    p.update_settings(s, at_ms(2));

    EXPECT_FALSE(p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(3)).has_value());
}

TEST(blackout_policy, update_settings_takes_effect_on_next_evaluation) {
    ps::blackout_policy p(make_auto_remote_settings(1500, 5000));

    ps::settings s;
    s.mode = ps::operation_mode::manual;
    p.update_settings(s, at_ms(0));

    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(0)).has_value());
    EXPECT_FALSE(
        p.evaluate(ps::session_state::idle, det_state::remote_active, at_ms(10000)).has_value());
}

// Switching to always-on while privacy mode is on must not turn it straight back on once the user
// turns it off.
TEST(blackout_policy, always_on_adopts_privacy_mode_that_is_already_on) {
    ps::settings s;
    s.mode = ps::operation_mode::always_on;
    ps::blackout_policy p(s);

    EXPECT_FALSE(p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(0)).has_value());
    EXPECT_FALSE(p.evaluate(ps::session_state::active, det_state::no_remote, at_ms(1)).has_value());
    EXPECT_FALSE(p.evaluate(ps::session_state::idle, det_state::no_remote, at_ms(2)).has_value());
}
