// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/system/system_probe_impl.hpp"

#include "platform/win/common/message_window.hpp"

#include <windows.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <string_view>

using privacy_screen::core::system_snapshot;
using privacy_screen::win::system::system_probe_impl;

namespace {

constexpr wchar_t marker_class_wide[] = L"privacy_screen_system_probe_test";
constexpr char    marker_class[]      = "privacy_screen_system_probe_test";

class marker_window final : public privacy_screen::win::message_window {
public:
    marker_window() {
        created_ = create({.class_name = marker_class_wide}).has_value();
    }

    [[nodiscard]] bool created() const noexcept {
        return created_;
    }

private:
    bool created_ = false;
};

bool same_name(std::string_view a, std::string_view b) {
    return std::ranges::equal(a, b, [](char x, char y) {
        return std::tolower(static_cast<unsigned char>(x))
               == std::tolower(static_cast<unsigned char>(y));
    });
}

bool has_process(const system_snapshot& snapshot, std::string_view name) {
    return std::ranges::any_of(snapshot.processes,
                               [&](const auto& process) { return same_name(process.name, name); });
}

DWORD current_session() {
    DWORD session = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &session);
    return session;
}

} // namespace

TEST(system_probe_impl, lists_the_calling_process_by_its_file_name) {
    system_probe_impl probe;
    const auto        snapshot = probe.capture();
    ASSERT_TRUE(snapshot.has_value());

    const auto self = std::ranges::find(snapshot->processes, GetCurrentProcessId(),
                                        &privacy_screen::core::process_entry::pid);
    ASSERT_NE(self, snapshot->processes.end());
    EXPECT_TRUE(same_name(self->name, "privacy_screen_tests.exe")) << self->name;
}

// The enumeration filters by session itself; processes of the services session must not leak
// into the user's, or a remote tool's service would read as a session on the console.
TEST(system_probe_impl, leaves_out_processes_of_other_sessions) {
    if (current_session() == 0) {
        GTEST_SKIP() << "running in the services session";
    }
    system_probe_impl probe;
    const auto        snapshot = probe.capture();
    ASSERT_TRUE(snapshot.has_value());

    EXPECT_TRUE(has_process(*snapshot, "winlogon.exe"));
    EXPECT_FALSE(has_process(*snapshot, "services.exe"));
}

TEST(system_probe_impl, lists_a_hidden_top_level_window_with_its_owner_and_class) {
    const marker_window window;
    ASSERT_TRUE(window.created());

    system_probe_impl probe;
    const auto        snapshot = probe.capture();
    ASSERT_TRUE(snapshot.has_value());

    const privacy_screen::core::window_entry expected{.owner_pid  = GetCurrentProcessId(),
                                                      .class_name = marker_class};
    EXPECT_NE(std::ranges::find(snapshot->windows, expected), snapshot->windows.end());
}

TEST(system_probe_impl, reports_whether_the_session_is_remote) {
    system_probe_impl probe;
    const auto        snapshot = probe.capture();
    ASSERT_TRUE(snapshot.has_value());

    EXPECT_EQ(snapshot->remote_session, GetSystemMetrics(SM_REMOTESESSION) != 0);
}
