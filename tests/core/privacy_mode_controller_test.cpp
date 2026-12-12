// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/control/privacy_mode_controller.hpp"

#include "fakes/fake_badge.hpp"
#include "fakes/fake_notifier.hpp"
#include "fakes/fake_probe.hpp"
#include "fakes/fake_screen.hpp"
#include "fakes/fake_tray.hpp"
#include "fakes/recording_log_sink.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <optional>
#include <string_view>
#include <vector>

namespace ps      = privacy_screen::core;
namespace fakes   = privacy_screen::tests::fakes;
namespace logging = privacy_screen::core::logging;

namespace {

constexpr std::string_view privacy_on  = "Privacy mode on";
constexpr std::string_view not_blanked = "Screen not blanked";

struct harness {
    fakes::fake_screen          screen;
    fakes::fake_notifier        notifier;
    fakes::fake_tray            tray;
    fakes::fake_badge           badge;
    ps::privacy_mode_controller controller{
        {.screen = &screen, .notifier = &notifier, .tray = &tray, .indicator = &badge},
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

// Auto-detect sees what the test puts in `probe.next`.
struct detecting_harness {
    fakes::fake_probe           probe;
    fakes::fake_screen          screen;
    fakes::fake_notifier        notifier;
    fakes::fake_tray            tray;
    fakes::fake_badge           badge;
    ps::privacy_mode_controller controller{{.screen    = &screen,
                                            .probe     = &probe,
                                            .notifier  = &notifier,
                                            .tray      = &tray,
                                            .indicator = &badge},
                                           ps::settings{}};

    ps::privacy_mode_controller::time_point now{};

    void run_for(int seconds) {
        for (int second = 0; second < seconds; ++second) {
            now += std::chrono::seconds(1);
            controller.tick(now);
        }
    }
};

const ps::system_snapshot remote_desktop{.remote_session = true};

bool checked(const ps::tray_view& view, ps::tray_command command) {
    const auto item = std::ranges::find(view.menu, std::optional{command}, &ps::menu_item::command);
    return item != view.menu.end() && item->checked;
}

long count(const std::vector<fakes::recording_log_sink::record>& records, logging::level level) {
    return static_cast<long>(
        std::ranges::count(records, level, &fakes::recording_log_sink::record::level));
}

} // namespace

// Auto-detect reaches the session through the probe, and the tray says what it found.
TEST(privacy_mode_controller, turns_on_for_a_detected_session_and_names_it) {
    detecting_harness h;
    h.probe.next = remote_desktop;

    h.run_for(4);

    EXPECT_EQ(h.controller.current_state(), ps::session_state::active);
    ASSERT_FALSE(h.tray.rendered.empty());
    EXPECT_EQ(h.tray.rendered.back().tooltip, "Privacy mode on (Remote Desktop session)");
}

// The session never ended, so a look that failed in between must not make it a new one.
TEST(privacy_mode_controller, a_failed_look_does_not_undo_turning_off_during_a_session) {
    detecting_harness h;
    h.probe.next = remote_desktop;
    h.run_for(4);
    h.controller.toggle(ps::trigger::hotkey, h.now);
    h.run_for(1);
    ASSERT_EQ(h.controller.current_state(), ps::session_state::idle);

    h.probe.next.reset();
    h.run_for(1);
    h.probe.next = remote_desktop;
    h.run_for(5);

    EXPECT_EQ(h.controller.current_state(), ps::session_state::idle);
}

TEST(privacy_mode_controller, covers_and_dims_the_display_while_on) {
    harness h;
    h.activate();

    EXPECT_EQ(h.controller.current_state(), ps::session_state::active);
    EXPECT_TRUE(h.screen.covered);
    EXPECT_TRUE(h.screen.dimmed);
    EXPECT_EQ(h.notifier.count(privacy_on), 1);
    EXPECT_EQ(h.notifier.count(not_blanked), 0);
}

TEST(privacy_mode_controller, restores_the_display_when_turned_off) {
    harness h;
    h.activate();
    h.controller.toggle(ps::trigger::hotkey, h.now);

    EXPECT_EQ(h.controller.current_state(), ps::session_state::disarming);
    EXPECT_FALSE(h.screen.covered);
    EXPECT_FALSE(h.screen.dimmed);
    EXPECT_EQ(h.screen.uncover_calls, 1);
}

// The remote operator relies on the toast to know the room cannot see the screen, so privacy mode
// must never be announced as on while the display is visible.
TEST(privacy_mode_controller, announces_failure_instead_of_on_when_blank_fails) {
    harness h;
    h.screen.cover_succeeds = false;
    h.activate();
    for (int i = 0; i < 5; ++i) {
        h.tick();
    }

    EXPECT_EQ(h.controller.current_state(), ps::session_state::active);
    EXPECT_EQ(h.notifier.count(not_blanked), 1);
    EXPECT_EQ(h.notifier.count(privacy_on), 0);
}

TEST(privacy_mode_controller, retries_a_failed_blank_on_every_tick) {
    harness h;
    h.screen.cover_succeeds = false;
    h.activate();
    const int attempts = h.screen.cover_attempts;

    h.tick();
    h.tick();

    EXPECT_EQ(h.screen.cover_attempts, attempts + 2);
}

TEST(privacy_mode_controller, announces_privacy_mode_on_once_a_failed_blank_recovers) {
    harness h;
    h.screen.cover_succeeds = false;
    h.activate();

    h.screen.cover_succeeds = true;
    h.tick();
    h.tick();

    EXPECT_TRUE(h.screen.covered);
    EXPECT_EQ(h.notifier.count(not_blanked), 1);
    EXPECT_EQ(h.notifier.count(privacy_on), 1);
}

TEST(privacy_mode_controller, stops_retrying_a_failed_blank_once_turned_off) {
    harness h;
    h.screen.cover_succeeds = false;
    h.activate();

    h.controller.toggle(ps::trigger::hotkey, h.now);
    h.tick();
    const int attempts      = h.screen.cover_attempts;
    h.screen.cover_succeeds = true;
    h.tick();

    EXPECT_EQ(h.controller.current_state(), ps::session_state::idle);
    EXPECT_EQ(h.screen.cover_attempts, attempts);
    EXPECT_EQ(h.notifier.count(privacy_on), 0);
}

// The log is read after the fact to explain why the screen stayed visible, so a failed blank is
// recorded once, not on every retry.
TEST(privacy_mode_controller, logs_a_failed_blank_once_and_then_its_recovery) {
    const fakes::scoped_recording_log log;
    harness                           h;
    h.screen.cover_succeeds = false;
    h.activate();
    for (int i = 0; i < 5; ++i) {
        h.tick();
    }
    h.screen.cover_succeeds = true;
    h.tick();

    const auto records = log.records();
    EXPECT_EQ(count(records, logging::level::error), 1);
    EXPECT_EQ(records.back().message, "Display blanked after retrying");
}

TEST(privacy_mode_controller, warns_once_when_the_overlay_is_not_excluded_from_capture) {
    const fakes::scoped_recording_log log;
    harness                           h;
    h.screen.capture_excluded = false;
    h.activate();
    for (int i = 0; i < 5; ++i) {
        h.tick();
    }

    EXPECT_EQ(count(log.records(), logging::level::warning), 1);
}

// Restoring the brightness pumps messages, so a request can arrive while the display is being
// blanked. The display must end up matching the request, with no call repeated or interleaved.
TEST(privacy_mode_controller, a_request_during_a_blank_is_applied_after_it) {
    harness h;
    h.screen.while_covering = [&h] {
        h.controller.toggle(ps::trigger::hotkey, h.now);
    };
    h.activate();

    EXPECT_EQ(h.controller.current_state(), ps::session_state::disarming);
    EXPECT_EQ(h.screen.cover_attempts, 1);
    EXPECT_EQ(h.screen.uncover_calls, 1);
    EXPECT_FALSE(h.screen.covered);
}

// Windows can end the session while a blank is in flight; the blank finishing after the stop
// must not leave the display covered.
TEST(privacy_mode_controller, a_stop_during_a_blank_leaves_the_display_restored) {
    harness h;
    h.screen.while_covering = [&h] {
        h.controller.stop(h.now);
    };
    h.activate();

    EXPECT_EQ(h.controller.current_state(), ps::session_state::idle);
    EXPECT_FALSE(h.screen.covered);
    EXPECT_FALSE(h.screen.dimmed);
}

// The badge tells the remote side the room cannot see the screen.
TEST(privacy_mode_controller, shows_the_badge_only_while_the_display_is_blank) {
    harness h;
    h.screen.cover_succeeds = false;
    h.activate();
    EXPECT_FALSE(h.badge.shown.visible);

    h.screen.cover_succeeds = true;
    h.tick();
    EXPECT_TRUE(h.badge.shown.visible);

    h.controller.toggle(ps::trigger::hotkey, h.now);
    EXPECT_FALSE(h.badge.shown.visible);
}

TEST(privacy_mode_controller, the_badge_follows_the_indicator_setting) {
    harness h;
    h.activate();
    ps::settings updated;
    updated.indicator.enabled = false;

    h.controller.update_settings(updated, h.now);
    EXPECT_FALSE(h.badge.shown.visible);

    updated.indicator.enabled = true;
    h.controller.update_settings(updated, h.now);
    EXPECT_TRUE(h.badge.shown.visible);
}

// The tooltip is a call into Explorer, so a tick that changes nothing must not repeat it.
TEST(privacy_mode_controller, renders_the_tray_only_when_its_view_changes) {
    harness h;
    h.activate();
    const auto renders = h.tray.rendered.size();

    h.tick();
    h.tick();

    EXPECT_EQ(h.tray.rendered.size(), renders);
    EXPECT_EQ(h.tray.rendered.back().tooltip, privacy_on);
}

TEST(privacy_mode_controller, the_tray_menu_follows_updated_settings) {
    harness      h;
    ps::settings updated;
    updated.mode = ps::operation_mode::manual;
    h.controller.update_settings(updated, h.now);
    ASSERT_FALSE(h.tray.rendered.empty());
    EXPECT_FALSE(checked(h.tray.rendered.back(), ps::tray_command::toggle_auto_detect));

    updated.mode = ps::operation_mode::auto_remote;
    h.controller.update_settings(updated, h.now);
    EXPECT_TRUE(checked(h.tray.rendered.back(), ps::tray_command::toggle_auto_detect));
}

// The backlight is restored for the sleep so the machine does not wake to a dark screen, while the
// overlay keeps the desktop covered.
TEST(privacy_mode_controller, restores_the_backlight_for_sleep_and_dims_it_after) {
    harness h;
    h.activate();

    h.controller.on_system_event(ps::system_event::suspending);
    EXPECT_TRUE(h.screen.covered);
    EXPECT_FALSE(h.screen.dimmed);

    h.controller.on_system_event(ps::system_event::resumed);
    EXPECT_TRUE(h.screen.covered);
    EXPECT_TRUE(h.screen.dimmed);
}

TEST(privacy_mode_controller, dims_the_backlight_again_after_unlock) {
    harness h;
    h.activate();

    h.controller.on_system_event(ps::system_event::session_unlocked);

    EXPECT_EQ(h.screen.invalidations, 1);
    EXPECT_TRUE(h.screen.dimmed);
}

TEST(privacy_mode_controller, reconciles_the_display_at_once_when_it_changes) {
    harness h;
    h.activate();
    const int reconciles = h.screen.reconciles;

    h.controller.on_system_event(ps::system_event::display_changed);

    EXPECT_EQ(h.screen.reconciles, reconciles + 1);
}

TEST(privacy_mode_controller, leaves_the_display_alone_on_a_lock) {
    harness h;
    h.activate();
    const int reconciles = h.screen.reconciles;

    h.controller.on_system_event(ps::system_event::session_locked);

    EXPECT_EQ(h.screen.reconciles, reconciles);
    EXPECT_EQ(h.screen.invalidations, 0);
}
