// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/session/blackout_session.hpp"

#include "fakes/fake_notifier.hpp"
#include "fakes/fake_screen.hpp"
#include "fakes/recording_log_sink.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>

namespace ps      = privacy_screen::core;
namespace fakes   = privacy_screen::tests::fakes;
namespace logging = privacy_screen::core::logging;

namespace {

struct harness {
    fakes::fake_screen   screen;
    fakes::fake_notifier notifier;
    ps::blackout_session session{
        ps::blackout_session::dependencies{.screen = &screen, .notifier = &notifier},
        ps::settings{}};
    ps::blackout_session::time_point now{};

    // Each step outlasts the arming and disarming windows.
    void tick() {
        now += std::chrono::seconds(1);
        session.tick(now);
    }

    void activate() {
        session.request_activate(ps::trigger::hotkey, now);
        tick();
    }
};

} // namespace

TEST(blackout_session, applies_a_request_before_returning) {
    harness h;
    h.session.request_activate(ps::trigger::hotkey, h.now);

    EXPECT_EQ(h.session.current_state(), ps::session_state::arming);
}

// Restoring the brightness pumps messages, so a request can arrive while a transition is half
// applied. It has to wait for that transition instead of interleaving with it.
TEST(blackout_session, applies_a_nested_request_after_the_current_transition) {
    const fakes::scoped_recording_log log;
    harness                           h;
    h.screen.while_blanking = [&h] {
        h.session.request_deactivate(ps::trigger::hotkey, h.now);
        EXPECT_EQ(h.session.current_state(), ps::session_state::active);
    };
    h.activate();

    EXPECT_EQ(h.session.current_state(), ps::session_state::disarming);
    const auto records = log.records();
    ASSERT_EQ(records.size(), 3U);
    EXPECT_EQ(records[1].message, "State arming -> active (hotkey)");
    EXPECT_EQ(records[2].message, "State active -> disarming (hotkey)");
}

TEST(blackout_session, announces_active_when_the_display_blanks) {
    harness h;
    h.activate();

    EXPECT_EQ(h.session.current_state(), ps::session_state::active);
    EXPECT_EQ(h.notifier.count(ps::session_state::active), 1);
    EXPECT_EQ(h.notifier.blank_failed_count, 0);
}

// The remote operator relies on the toast to know the room cannot see the
// screen, so "active" must never be announced while the display is visible.
TEST(blackout_session, announces_failure_instead_of_active_when_blank_fails) {
    harness h;
    h.screen.blank_succeeds = false;
    h.activate();
    for (int i = 0; i < 5; ++i) {
        h.tick();
    }

    EXPECT_EQ(h.session.current_state(), ps::session_state::active);
    EXPECT_EQ(h.notifier.blank_failed_count, 1);
    EXPECT_EQ(h.notifier.count(ps::session_state::active), 0);
}

TEST(blackout_session, announces_active_once_a_failed_blank_recovers) {
    harness h;
    h.screen.blank_succeeds = false;
    h.activate();

    h.screen.blanked = true;
    h.tick();
    h.tick();

    EXPECT_EQ(h.notifier.blank_failed_count, 1);
    EXPECT_EQ(h.notifier.count(ps::session_state::active), 1);
}

// The session must not rely on the controller withdrawing its retry: a
// success reported after privacy mode was turned off is not news.
TEST(blackout_session, deactivating_drops_a_pending_blank) {
    harness h;
    h.screen.blank_succeeds = false;
    h.activate();

    h.session.request_deactivate(ps::trigger::hotkey, h.now);
    h.tick();
    h.screen.blanked = true;
    h.tick();

    EXPECT_EQ(h.session.current_state(), ps::session_state::idle);
    EXPECT_EQ(h.notifier.count(ps::session_state::active), 0);
}

TEST(blackout_session, logs_each_state_change_with_its_reason) {
    const fakes::scoped_recording_log log;
    harness                           h;
    h.activate();

    const auto records = log.records();
    ASSERT_EQ(records.size(), 2U);
    EXPECT_EQ(records[0].message, "State idle -> arming (hotkey)");
    EXPECT_EQ(records[1].message, "State arming -> active (hotkey)");
}

// The log is read after the fact to explain why the screen stayed visible, so a failed blank is
// recorded once, not on every retry.
TEST(blackout_session, logs_a_failed_blank_once_and_then_its_recovery) {
    const fakes::scoped_recording_log log;
    harness                           h;
    h.screen.blank_succeeds = false;
    h.activate();
    for (int i = 0; i < 5; ++i) {
        h.tick();
    }
    h.screen.blanked = true;
    h.tick();

    const auto records = log.records();
    EXPECT_EQ(std::ranges::count(records, logging::level::error,
                                 &fakes::recording_log_sink::record::level),
              1);
    EXPECT_EQ(records.back().message, "Display blanked after retrying");
}
