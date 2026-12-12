// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/control/privacy_mode_controller.hpp"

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
    fakes::fake_screen                      screen;
    fakes::fake_notifier                    notifier;
    ps::privacy_mode_controller             controller{{.screen = &screen, .notifier = &notifier},
                                           ps::settings{}};
    ps::privacy_mode_controller::time_point now{};

    // Each step outlasts the arming and disarming windows.
    void tick() {
        now += std::chrono::seconds(1);
        controller.tick(now);
    }

    void activate() {
        controller.toggle(ps::trigger::hotkey, now);
        tick();
    }
};

} // namespace

TEST(privacy_mode_controller, announces_active_when_the_display_blanks) {
    harness h;
    h.activate();

    EXPECT_EQ(h.controller.current_state(), ps::session_state::active);
    EXPECT_TRUE(h.screen.blanked);
    EXPECT_EQ(h.notifier.count(ps::session_state::active), 1);
    EXPECT_EQ(h.notifier.blank_failed_count, 0);
}

TEST(privacy_mode_controller, restores_the_display_when_turned_off) {
    harness h;
    h.activate();
    h.controller.toggle(ps::trigger::hotkey, h.now);

    EXPECT_EQ(h.controller.current_state(), ps::session_state::disarming);
    EXPECT_FALSE(h.screen.blanked);
    EXPECT_EQ(h.screen.restore_calls, 1);
}

// The remote operator relies on the toast to know the room cannot see the
// screen, so "active" must never be announced while the display is visible.
TEST(privacy_mode_controller, announces_failure_instead_of_active_when_blank_fails) {
    harness h;
    h.screen.blank_succeeds = false;
    h.activate();
    for (int i = 0; i < 5; ++i) {
        h.tick();
    }

    EXPECT_EQ(h.controller.current_state(), ps::session_state::active);
    EXPECT_EQ(h.notifier.blank_failed_count, 1);
    EXPECT_EQ(h.notifier.count(ps::session_state::active), 0);
}

TEST(privacy_mode_controller, announces_active_once_a_failed_blank_recovers) {
    harness h;
    h.screen.blank_succeeds = false;
    h.activate();

    h.screen.blanked = true;
    h.tick();
    h.tick();

    EXPECT_EQ(h.notifier.blank_failed_count, 1);
    EXPECT_EQ(h.notifier.count(ps::session_state::active), 1);
}

// The controller must not rely on the screen withdrawing its retry: a
// success reported after privacy mode was turned off is not news.
TEST(privacy_mode_controller, deactivating_drops_a_pending_blank) {
    harness h;
    h.screen.blank_succeeds = false;
    h.activate();

    h.controller.toggle(ps::trigger::hotkey, h.now);
    h.tick();
    h.screen.blanked = true;
    h.tick();

    EXPECT_EQ(h.controller.current_state(), ps::session_state::idle);
    EXPECT_EQ(h.notifier.count(ps::session_state::active), 0);
}

// The log is read after the fact to explain why the screen stayed visible, so a failed blank is
// recorded once, not on every retry.
TEST(privacy_mode_controller, logs_a_failed_blank_once_and_then_its_recovery) {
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

// Restoring the brightness pumps messages, so a request can arrive while the display is being
// blanked. The display must end up matching the request, with no call repeated or interleaved.
TEST(privacy_mode_controller, a_request_during_a_blank_is_applied_after_it) {
    harness h;
    h.screen.while_blanking = [&h] {
        h.controller.toggle(ps::trigger::hotkey, h.now);
    };
    h.activate();

    EXPECT_EQ(h.controller.current_state(), ps::session_state::disarming);
    EXPECT_EQ(h.screen.blank_calls, 1);
    EXPECT_EQ(h.screen.restore_calls, 1);
    EXPECT_FALSE(h.screen.blanked);
}

// Windows can end the session while a blank is in flight; the blank finishing after the panic
// must not leave the display covered.
TEST(privacy_mode_controller, a_panic_during_a_blank_leaves_the_display_restored) {
    harness h;
    h.screen.while_blanking = [&h] {
        h.controller.panic();
    };
    h.activate();

    EXPECT_EQ(h.controller.current_state(), ps::session_state::idle);
    EXPECT_FALSE(h.screen.blanked);
}
