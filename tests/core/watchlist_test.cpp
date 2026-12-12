// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/settings/watchlist.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

namespace watchlist = privacy_screen::core::watchlist;

TEST(watchlist, adds_the_executable_suffix_when_it_is_missing) {
    EXPECT_EQ(watchlist::entry_for("parsecd"), "parsecd.exe");
    EXPECT_EQ(watchlist::entry_for("parsecd.exe"), "parsecd.exe");
    EXPECT_EQ(watchlist::entry_for("Parsecd.EXE"), "Parsecd.EXE");
}

TEST(watchlist, keeps_only_the_file_name_of_a_path) {
    EXPECT_EQ(watchlist::entry_for("  \"C:\\Program Files\\Parsec\\parsecd.exe\" "), "parsecd.exe");
    EXPECT_EQ(watchlist::entry_for("/opt/tools/winvnc.exe"), "winvnc.exe");
}

TEST(watchlist, keeps_names_outside_ascii) {
    // UTF-8 for Cyrillic "privet".
    EXPECT_EQ(watchlist::entry_for("\xd0\xbf\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82"),
              "\xd0\xbf\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82.exe");
}

TEST(watchlist, turns_down_what_cannot_be_an_executable_name) {
    EXPECT_EQ(watchlist::entry_for(""), std::nullopt);
    EXPECT_EQ(watchlist::entry_for(" \t "), std::nullopt);
    EXPECT_EQ(watchlist::entry_for("\"\""), std::nullopt);
    EXPECT_EQ(watchlist::entry_for("C:\\Tools\\"), std::nullopt);
    EXPECT_EQ(watchlist::entry_for("remote?.exe"), std::nullopt);
    EXPECT_EQ(watchlist::entry_for("tool|other"), std::nullopt);
    EXPECT_EQ(watchlist::entry_for("parsecd."), std::nullopt);
    EXPECT_EQ(watchlist::entry_for(".."), std::nullopt);
}

TEST(watchlist, finds_an_entry_whatever_its_case) {
    const std::vector<std::string> entries{"parsecd.exe", "MeshAgent.exe"};

    EXPECT_EQ(watchlist::position_of(entries, "meshagent.EXE"), 1U);
    EXPECT_EQ(watchlist::position_of(entries, "PARSECD.exe"), 0U);
    EXPECT_EQ(watchlist::position_of(entries, "winvnc.exe"), std::nullopt);
}
