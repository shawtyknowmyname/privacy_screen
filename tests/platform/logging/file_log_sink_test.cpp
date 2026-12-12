// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/logging/file_log_sink.hpp"

#include "support/temp_directory.hpp"

#include <gtest/gtest.h>

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <regex>
#include <string>

namespace win_logging = privacy_screen::win::logging;
namespace logging     = privacy_screen::core::logging;
namespace support     = privacy_screen::tests::support;

using win_logging::file_log_sink;

namespace {

std::string read_file(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

std::filesystem::path current_log(const support::temp_directory& directory) {
    return directory.path() / file_log_sink::current_file_name;
}

std::filesystem::path previous_log(const support::temp_directory& directory) {
    return directory.path() / file_log_sink::previous_file_name;
}

} // namespace

TEST(file_log_sink, writes_timestamp_thread_level_and_message) {
    const support::temp_directory directory;
    auto                          sink = file_log_sink::open(directory.path());
    ASSERT_TRUE(sink.has_value());

    (*sink)->write(logging::level::warning, "tray icon missing");

    const std::regex line(
        R"(\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3} \[ *\d+\] warning tray icon missing\r\n)");
    EXPECT_TRUE(std::regex_match(read_file(current_log(directory)), line));
}

TEST(file_log_sink, keeps_text_as_utf8) {
    const support::temp_directory directory;
    auto                          sink = file_log_sink::open(directory.path());
    ASSERT_TRUE(sink.has_value());

    (*sink)->write(logging::level::info, "\xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82");

    EXPECT_TRUE(read_file(current_log(directory))
                    .ends_with("info    \xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82\r\n"));
}

TEST(file_log_sink, appends_to_the_log_of_an_earlier_run) {
    const support::temp_directory directory;
    {
        auto sink = file_log_sink::open(directory.path());
        ASSERT_TRUE(sink.has_value());
        (*sink)->write(logging::level::info, "first run");
    }
    {
        auto sink = file_log_sink::open(directory.path());
        ASSERT_TRUE(sink.has_value());
        (*sink)->write(logging::level::info, "second run");
    }

    const auto text = read_file(current_log(directory));
    EXPECT_NE(text.find("first run"), std::string::npos);
    EXPECT_NE(text.find("second run"), std::string::npos);
}

TEST(file_log_sink, moves_a_full_log_aside_before_the_next_line) {
    const support::temp_directory directory;
    auto                          sink = file_log_sink::open(directory.path(), 64);
    ASSERT_TRUE(sink.has_value());

    (*sink)->write(logging::level::info, "line one is long enough to cross the limit");
    (*sink)->write(logging::level::info, "line two");

    const auto previous = read_file(previous_log(directory));
    const auto current  = read_file(current_log(directory));
    EXPECT_NE(previous.find("line one"), std::string::npos);
    EXPECT_EQ(current.find("line one"), std::string::npos);
    EXPECT_NE(current.find("line two"), std::string::npos);
}

TEST(file_log_sink, keeps_only_one_previous_log) {
    const support::temp_directory directory;
    auto                          sink = file_log_sink::open(directory.path(), 64);
    ASSERT_TRUE(sink.has_value());

    (*sink)->write(logging::level::info, "line one is long enough to cross the limit");
    (*sink)->write(logging::level::info, "line two is long enough to cross the limit");
    (*sink)->write(logging::level::info, "line three");

    EXPECT_EQ(read_file(previous_log(directory)).find("line one"), std::string::npos);
    EXPECT_NE(read_file(previous_log(directory)).find("line two"), std::string::npos);
    EXPECT_NE(read_file(current_log(directory)).find("line three"), std::string::npos);
    EXPECT_EQ(std::distance(std::filesystem::directory_iterator(directory.path()),
                            std::filesystem::directory_iterator()),
              2);
}

// The user may delete the log to start clean while the app runs; logging has to carry on in a
// new file instead of writing into the deleted one forever.
TEST(file_log_sink, starts_a_new_file_after_the_log_was_deleted) {
    const support::temp_directory directory;
    auto                          sink = file_log_sink::open(directory.path(), 64);
    ASSERT_TRUE(sink.has_value());

    (*sink)->write(logging::level::info, "line one is long enough to cross the limit");
    ASSERT_NE(DeleteFileW(current_log(directory).c_str()), 0);
    (*sink)->write(logging::level::info, "line two");

    EXPECT_NE(read_file(current_log(directory)).find("line two"), std::string::npos);
}

// A second instance (same user, another session) must not interleave writes with the first.
TEST(file_log_sink, refuses_a_log_another_sink_writes_to) {
    const support::temp_directory directory;
    auto                          first = file_log_sink::open(directory.path());
    ASSERT_TRUE(first.has_value());

    const auto second = file_log_sink::open(directory.path());
    ASSERT_FALSE(second.has_value());
    EXPECT_EQ(second.error(), HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION));
}

TEST(file_log_sink, default_directory_is_under_local_app_data) {
    const auto directory = win_logging::default_log_directory();
    ASSERT_TRUE(directory.has_value());

    EXPECT_TRUE(std::filesystem::is_directory(*directory));
    EXPECT_EQ(directory->filename(), L"logs");
    EXPECT_EQ(directory->parent_path().filename(), L"privacy_screen");
}
