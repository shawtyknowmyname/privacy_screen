// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/control/privacy_mode_controller.hpp"

#include "fakes/fake_notifier.hpp"
#include "fakes/fake_screen.hpp"
#include "fakes/fake_tray.hpp"
#include "fakes/recording_log_sink.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <optional>
#include <string_view>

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
    ps::privacy_mode_controller controller{
        {.screen = &screen, .notifier = &notifier, .tray = &tray}, ps::settings{}};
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

bool checked(const ps::tray_view& view, ps::tray_command command) {
    const auto item = std::ranges::find(view.menu, std::optional{command}, &ps::menu_item::command);
    return item != view.menu.end() && item->checked;
}

} // namespace

TEST(privacy_mode_controller, announces_privacy_mode_on_when_the_display_blanks) {
    harness h;
    h.activate();

    EXPECT_EQ(h.controller.current_state(), ps::session_state::active);
    EXPECT_TRUE(h.screen.blanked);
    EXPECT_EQ(h.notifier.count(privacy_on), 1);
    EXPECT_EQ(h.notifier.count(not_blanked), 0);
}

TEST(privacy_mode_controller, restores_the_display_when_turned_off) {
    harness h;
    h.activate();
    h.controller.toggle(ps::trigger::hotkey, h.now);

    EXPECT_EQ(h.controller.current_state(), ps::session_state::disarming);
    EXPECT_FALSE(h.screen.blanked);
    EXPECT_EQ(h.screen.restore_calls, 1);
}

// The remote operator relies on the toast to know the room cannot see the screen, so privacy mode
// must never be announced as on while the display is visible.
TEST(privacy_mode_controller, announces_failure_instead_of_on_when_blank_fails) {
    harness h;
    h.screen.blank_succeeds = false;
    h.activate();
    for (int i = 0; i < 5; ++i) {
        h.tick();
    }

    EXPECT_EQ(h.controller.current_state(), ps::session_state::active);
    EXPECT_EQ(h.notifier.count(not_blanked), 1);
    EXPECT_EQ(h.notifier.count(privacy_on), 0);
}

TEST(privacy_mode_controller, announces_privacy_mode_on_once_a_failed_blank_recovers) {
    harness h;
    h.screen.blank_succeeds = false;
    h.activate();

    h.screen.blanked = true;
    h.tick();
    h.tick();

    EXPECT_EQ(h.notifier.count(not_blanked), 1);
    EXPECT_EQ(h.notifier.count(privacy_on), 1);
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
    EXPECT_EQ(h.notifier.count(privacy_on), 0);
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
    h.controller.update_settings(updated);
    ASSERT_FALSE(h.tray.rendered.empty());
    EXPECT_FALSE(checked(h.tray.rendered.back(), ps::tray_command::toggle_auto_detect));

    updated.mode = ps::operation_mode::auto_remote;
    h.controller.update_settings(updated);
    EXPECT_TRUE(checked(h.tray.rendered.back(), ps::tray_command::toggle_auto_detect));
}
