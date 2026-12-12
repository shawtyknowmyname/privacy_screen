// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/detection/remote_session_rules.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace ps = privacy_screen::core;

using ps::detection_state;
using ps::remote_tool;

namespace {

constexpr std::uint32_t tool_pid  = 10;
constexpr std::uint32_t other_pid = 20;

ps::system_snapshot session_with(std::vector<ps::process_entry> processes,
                                 std::vector<ps::window_entry>  windows = {}) {
    return {.processes = std::move(processes), .windows = std::move(windows)};
}

ps::system_snapshot tool_with_window(std::string executable, std::string window_class) {
    return session_with({{tool_pid, std::move(executable)}, {other_pid, "notepad.exe"}},
                        {{tool_pid, std::move(window_class)}});
}

ps::system_snapshot rustdesk_processes(std::uint32_t count) {
    std::vector<ps::process_entry> processes;
    for (std::uint32_t i = 0; i < count; ++i) {
        processes.push_back({tool_pid + i, "rustdesk.exe"});
    }
    return session_with(std::move(processes));
}

ps::detection detect(const ps::system_snapshot& snapshot, std::vector<std::string> watched = {}) {
    return ps::detect_remote_session(snapshot, watched);
}

bool finds(remote_tool tool, const ps::detection& result) {
    return result.state == detection_state::remote_active && result.session.has_value()
           && result.session->tool == tool;
}

bool finds_nothing(const ps::detection& result) {
    return result.state == detection_state::no_remote && !result.session.has_value();
}

} // namespace

TEST(remote_session_rules, a_session_without_remote_tools_has_no_remote_session) {
    EXPECT_TRUE(finds_nothing(detect(session_with({{other_pid, "explorer.exe"}}))));
}

TEST(remote_session_rules, a_remote_desktop_session_is_one) {
    auto snapshot           = session_with({});
    snapshot.remote_session = true;

    EXPECT_TRUE(finds(remote_tool::remote_desktop, detect(snapshot)));
}

TEST(remote_session_rules, anydesk_is_in_a_session_while_its_watermark_window_exists) {
    const auto result = detect(tool_with_window("AnyDesk.exe", "ad_watermark#48"));

    ASSERT_TRUE(finds(remote_tool::anydesk, result));
    EXPECT_EQ(result.session->evidence, "window class ad_watermark#48");
}

TEST(remote_session_rules, the_anydesk_watermark_matches_in_any_case_and_with_any_suffix) {
    for (const char* name :
         {"ad_watermark", "ad_watermark#1234", "AD_WATERMARK", "Ad_Watermark#9"}) {
        EXPECT_TRUE(finds(remote_tool::anydesk, detect(tool_with_window("anydesk.exe", name))))
            << name;
    }
}

// AnyDesk shows "ad_win" windows while it asks the user to accept, before any session exists.
TEST(remote_session_rules, anydesk_asking_to_accept_is_not_in_a_session) {
    for (const char* name :
         {"ad_win#3", "ad_win", "ad_watermar", "xad_watermark", " ad_watermark"}) {
        EXPECT_TRUE(finds_nothing(detect(tool_with_window("anydesk.exe", name)))) << name;
    }
}

TEST(remote_session_rules, a_watermark_window_of_another_program_does_not_count) {
    EXPECT_TRUE(finds_nothing(detect(tool_with_window("notepad.exe", "ad_watermark#48"))));
}

// Idle RustDesk runs one process, and two while it asks the user to accept a session.
TEST(remote_session_rules, rustdesk_is_in_a_session_from_three_processes_on) {
    EXPECT_TRUE(finds_nothing(detect(rustdesk_processes(0))));
    EXPECT_TRUE(finds_nothing(detect(rustdesk_processes(1))));
    EXPECT_TRUE(finds_nothing(detect(rustdesk_processes(2))));
    EXPECT_TRUE(finds(remote_tool::rustdesk, detect(rustdesk_processes(3))));
    EXPECT_TRUE(finds(remote_tool::rustdesk, detect(rustdesk_processes(4))));
}

TEST(remote_session_rules, rustdesk_counts_its_processes_in_any_case) {
    auto snapshot = rustdesk_processes(2);
    snapshot.processes.push_back({other_pid, "RustDesk.exe"});

    const auto result = detect(snapshot);
    ASSERT_TRUE(finds(remote_tool::rustdesk, result));
    EXPECT_EQ(result.session->evidence, "3 rustdesk.exe processes");
}

TEST(remote_session_rules, teamviewer_is_in_a_session_while_its_control_panel_exists) {
    for (const char* executable : {"TeamViewer.exe", "TeamViewer_Desktop.exe"}) {
        const auto result = detect(tool_with_window(executable, "TV_ControlWin"));

        ASSERT_TRUE(finds(remote_tool::teamviewer, result)) << executable;
        EXPECT_EQ(result.session->evidence, "window class TV_ControlWin");
    }
}

TEST(remote_session_rules, the_teamviewer_control_panel_class_matches_exactly) {
    EXPECT_TRUE(finds_nothing(detect(tool_with_window("TeamViewer.exe", "tv_controlwin"))));
    EXPECT_TRUE(finds_nothing(detect(tool_with_window("TeamViewer.exe", "TV_ControlWin2"))));
    EXPECT_TRUE(finds_nothing(detect(tool_with_window("notepad.exe", "TV_ControlWin"))));
}

TEST(remote_session_rules, a_watched_process_is_named_as_windows_reports_it) {
    const auto result = detect(session_with({{tool_pid, "Remoting_Desktop.exe"}}),
                               {"parsecd.exe", "remoting_desktop.exe"});

    ASSERT_TRUE(finds(remote_tool::watched_process, result));
    EXPECT_EQ(result.session->evidence, "Remoting_Desktop.exe");
}

TEST(remote_session_rules, an_empty_watch_list_entry_matches_nothing) {
    EXPECT_TRUE(finds_nothing(detect(session_with({{tool_pid, "explorer.exe"}}), {""})));
}

TEST(remote_session_rules, a_tool_with_its_own_rule_wins_over_the_watch_list) {
    const auto result = detect(tool_with_window("AnyDesk.exe", "ad_watermark#48"), {"anydesk.exe"});

    EXPECT_TRUE(finds(remote_tool::anydesk, result));
}

TEST(remote_session_rules, remote_desktop_wins_over_the_tools_running_inside_it) {
    auto snapshot           = tool_with_window("TeamViewer.exe", "TV_ControlWin");
    snapshot.remote_session = true;

    EXPECT_TRUE(finds(remote_tool::remote_desktop, detect(snapshot)));
}
