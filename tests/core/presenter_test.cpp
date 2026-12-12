// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/presentation/presenter.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace ps           = privacy_screen::core;
namespace presentation = privacy_screen::core::presentation;

using presentation::privacy_status;

namespace {

ps::session_snapshot snapshot(ps::trigger cause) {
    return {.state = ps::session_state::active, .cause = cause};
}

ps::session_snapshot detected(ps::remote_tool tool, std::string evidence = {}) {
    return {.state    = ps::session_state::active,
            .cause    = ps::trigger::auto_remote,
            .detected = ps::detected_session{.tool = tool, .evidence = std::move(evidence)}};
}

std::optional<ps::menu_item> item_for(const ps::tray_view& view, ps::tray_command command) {
    const auto item = std::ranges::find(view.menu, std::optional{command}, &ps::menu_item::command);
    if (item == view.menu.end()) {
        return std::nullopt;
    }
    return *item;
}

} // namespace

TEST(presenter, active_is_on_only_while_the_display_is_blank) {
    EXPECT_EQ(presentation::status_of(ps::session_state::active, true), privacy_status::on);
    EXPECT_EQ(presentation::status_of(ps::session_state::active, false),
              privacy_status::not_blanked);
}

TEST(presenter, the_other_states_ignore_the_display) {
    for (const bool blanked : {false, true}) {
        EXPECT_EQ(presentation::status_of(ps::session_state::idle, blanked), privacy_status::off);
        EXPECT_EQ(presentation::status_of(ps::session_state::arming, blanked),
                  privacy_status::turning_on);
        EXPECT_EQ(presentation::status_of(ps::session_state::disarming, blanked),
                  privacy_status::turning_off);
    }
}

TEST(presenter, the_tooltip_names_the_detected_tool) {
    const auto view = presentation::tray(
        privacy_status::on, detected(ps::remote_tool::anydesk, "window class ad_watermark#48"),
        ps::settings{});
    EXPECT_EQ(view.tooltip, "Privacy mode on (AnyDesk session)");
}

// Process counts and window classes are for the log; the user only needs the tool.
TEST(presenter, the_reason_names_each_tool_without_technical_detail) {
    const std::pair<ps::remote_tool, std::string_view> names[] = {
        {ps::remote_tool::remote_desktop, "Remote Desktop session"},
        {ps::remote_tool::anydesk, "AnyDesk session"},
        {ps::remote_tool::rustdesk, "RustDesk session"},
        {ps::remote_tool::teamviewer, "TeamViewer session"},
    };
    for (const auto& [tool, name] : names) {
        const auto view = presentation::tray(
            privacy_status::on, detected(tool, "3 rustdesk.exe processes"), ps::settings{});
        EXPECT_EQ(view.tooltip, std::format("Privacy mode on ({})", name));
    }
}

// The user put the executable on the watch list, so its name is the reason they recognise.
TEST(presenter, a_watched_process_is_named_by_its_executable) {
    const auto view = presentation::tray(
        privacy_status::on, detected(ps::remote_tool::watched_process, "remoting_desktop.exe"),
        ps::settings{});
    EXPECT_EQ(view.tooltip, "Privacy mode on (remoting_desktop.exe)");
}

// Taken over from always-on, privacy mode may cover no session at all until auto-detect ends it.
TEST(presenter, the_tooltip_names_no_reason_before_auto_detect_names_a_session) {
    const auto view =
        presentation::tray(privacy_status::on, snapshot(ps::trigger::auto_remote), ps::settings{});
    EXPECT_EQ(view.tooltip, "Privacy mode on");
}

TEST(presenter, the_tooltip_explains_always_on) {
    const auto view =
        presentation::tray(privacy_status::on, snapshot(ps::trigger::config), ps::settings{});
    EXPECT_EQ(view.tooltip, "Privacy mode on (always on)");
}

// The user knows why privacy mode is on when they turned it on themselves.
TEST(presenter, the_tooltip_has_no_reason_for_a_manual_toggle) {
    const auto view =
        presentation::tray(privacy_status::on, snapshot(ps::trigger::hotkey), ps::settings{});
    EXPECT_EQ(view.tooltip, "Privacy mode on");
}

// The cause of the last activation outlives it, but is no reason for privacy mode being off.
TEST(presenter, the_off_tooltip_has_no_reason) {
    const auto view =
        presentation::tray(privacy_status::off, detected(ps::remote_tool::anydesk), ps::settings{});
    EXPECT_EQ(view.tooltip, "Privacy mode off");
}

TEST(presenter, the_tooltip_admits_a_failed_blank) {
    const auto view = presentation::tray(privacy_status::not_blanked, snapshot(ps::trigger::hotkey),
                                         ps::settings{});
    EXPECT_EQ(view.tooltip, "Screen not blanked, retrying");
}

// The label has to say what choosing it does, which is what the toggle would do in that status.
TEST(presenter, the_first_item_says_which_way_privacy_mode_toggles) {
    const auto label_for = [](privacy_status status) {
        return presentation::tray(status, snapshot(ps::trigger::hotkey), ps::settings{})
            .menu.front()
            .label;
    };
    EXPECT_EQ(label_for(privacy_status::off), "&Turn privacy mode on");
    EXPECT_EQ(label_for(privacy_status::turning_off), "&Turn privacy mode on");
    EXPECT_EQ(label_for(privacy_status::turning_on), "&Turn privacy mode off");
    EXPECT_EQ(label_for(privacy_status::on), "&Turn privacy mode off");
    EXPECT_EQ(label_for(privacy_status::not_blanked), "&Turn privacy mode off");
}

TEST(presenter, the_menu_offers_every_command_once) {
    const auto view =
        presentation::tray(privacy_status::off, snapshot(ps::trigger::hotkey), ps::settings{});
    for (std::size_t i = 0; i < ps::tray_command_count; ++i) {
        const auto command = static_cast<ps::tray_command>(i);
        EXPECT_EQ(std::ranges::count(view.menu, std::optional{command}, &ps::menu_item::command), 1)
            << "command " << i;
    }
}

TEST(presenter, check_marks_follow_the_settings) {
    ps::settings current;
    current.mode                       = ps::operation_mode::manual;
    current.indicator.enabled          = false;
    current.startup.start_with_windows = true;

    const auto view =
        presentation::tray(privacy_status::off, snapshot(ps::trigger::hotkey), current);

    EXPECT_FALSE(item_for(view, ps::tray_command::toggle_auto_detect)->checked);
    EXPECT_FALSE(item_for(view, ps::tray_command::toggle_status_badge)->checked);
    EXPECT_TRUE(item_for(view, ps::tray_command::toggle_start_with_windows)->checked);
}

TEST(presenter, the_badge_shows_only_while_the_display_is_blank) {
    const ps::settings current;
    EXPECT_TRUE(presentation::badge(privacy_status::on, current).visible);
    EXPECT_FALSE(presentation::badge(privacy_status::not_blanked, current).visible);
    EXPECT_FALSE(presentation::badge(privacy_status::turning_on, current).visible);
    EXPECT_FALSE(presentation::badge(privacy_status::turning_off, current).visible);
    EXPECT_FALSE(presentation::badge(privacy_status::off, current).visible);
}

TEST(presenter, the_badge_stays_hidden_when_the_user_turned_it_off) {
    ps::settings current;
    current.indicator.enabled = false;
    EXPECT_FALSE(presentation::badge(privacy_status::on, current).visible);
}

TEST(presenter, turning_on_and_off_are_not_announced) {
    const auto cause = snapshot(ps::trigger::hotkey);
    EXPECT_FALSE(presentation::notification_for_change(privacy_status::off,
                                                       privacy_status::turning_on, cause)
                     .has_value());
    EXPECT_FALSE(presentation::notification_for_change(privacy_status::on,
                                                       privacy_status::turning_off, cause)
                     .has_value());
}

TEST(presenter, an_unchanged_status_is_not_announced) {
    EXPECT_FALSE(presentation::notification_for_change(privacy_status::on, privacy_status::on,
                                                       snapshot(ps::trigger::hotkey))
                     .has_value());
}

TEST(presenter, privacy_mode_on_names_the_reason) {
    const auto message = presentation::notification_for_change(
        privacy_status::turning_on, privacy_status::on, detected(ps::remote_tool::remote_desktop));
    ASSERT_TRUE(message.has_value());
    EXPECT_EQ(message->title, "Privacy mode on");
    EXPECT_EQ(message->body, "The local display is blank (Remote Desktop session).");
}

// The remote operator reads this toast to learn that the room can still see the screen.
TEST(presenter, a_failed_blank_is_announced_as_such) {
    const auto message = presentation::notification_for_change(
        privacy_status::turning_on, privacy_status::not_blanked, snapshot(ps::trigger::hotkey));
    ASSERT_TRUE(message.has_value());
    EXPECT_EQ(message->title, "Screen not blanked");
}

TEST(presenter, a_recovered_blank_is_announced_as_on) {
    const auto message = presentation::notification_for_change(
        privacy_status::not_blanked, privacy_status::on, snapshot(ps::trigger::hotkey));
    ASSERT_TRUE(message.has_value());
    EXPECT_EQ(message->title, "Privacy mode on");
}

TEST(presenter, privacy_mode_off_is_announced) {
    const auto message = presentation::notification_for_change(
        privacy_status::turning_off, privacy_status::off, snapshot(ps::trigger::hotkey));
    ASSERT_TRUE(message.has_value());
    EXPECT_EQ(message->title, "Privacy mode off");
}

TEST(presenter, stopping_before_privacy_mode_was_on_is_not_announced) {
    EXPECT_FALSE(presentation::notification_for_change(
                     privacy_status::turning_on, privacy_status::off, snapshot(ps::trigger::hotkey))
                     .has_value());
}

TEST(presenter, every_notice_has_a_title_and_a_full_sentence) {
    for (std::uint8_t i = 0; i <= std::to_underlying(presentation::notice::settings_not_saved);
         ++i) {
        const auto message = presentation::notification_for(static_cast<presentation::notice>(i));
        EXPECT_FALSE(message.title.empty()) << "notice " << int{i};
        EXPECT_TRUE(message.body.ends_with('.')) << "notice " << int{i};
    }
}

TEST(presenter, hotkey_notifications_name_the_chord) {
    EXPECT_TRUE(presentation::hotkey_unavailable("Ctrl + Alt + B").body.contains("Ctrl + Alt + B"));
    EXPECT_TRUE(presentation::hotkey_available("Ctrl + Alt + B").body.contains("Ctrl + Alt + B"));
    EXPECT_TRUE(presentation::hotkey_unavailable("Ctrl + Alt + B").body.ends_with('.'));
    EXPECT_TRUE(presentation::hotkey_available("Ctrl + Alt + B").body.ends_with('.'));
}
