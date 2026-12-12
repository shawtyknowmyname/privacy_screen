// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/logging/log.hpp"

#include "fakes/recording_log_sink.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <string>

namespace logging = privacy_screen::core::logging;
namespace fakes   = privacy_screen::tests::fakes;

TEST(logging, formats_arguments_into_the_message) {
    const fakes::scoped_recording_log log;

    logging::info("{} -> {} ({})", "idle", "arming", 42);

    const auto records = log.records();
    ASSERT_EQ(records.size(), 1U);
    EXPECT_EQ(records[0].message, "idle -> arming (42)");
}

TEST(logging, each_helper_writes_its_own_level) {
    const fakes::scoped_recording_log log;

    logging::info("a");
    logging::warning("b");
    logging::error("c");

    const auto records = log.records();
    ASSERT_EQ(records.size(), 3U);
    EXPECT_EQ(records[0].level, logging::level::info);
    EXPECT_EQ(records[1].level, logging::level::warning);
    EXPECT_EQ(records[2].level, logging::level::error);
}

TEST(logging, accepts_temporary_strings_as_arguments) {
    const fakes::scoped_recording_log log;

    logging::info("{}", std::string("built at runtime"));

    const auto records = log.records();
    ASSERT_EQ(records.size(), 1U);
    EXPECT_EQ(records[0].message, "built at runtime");
}

TEST(logging, without_a_sink_messages_are_dropped) {
    logging::set_sink(nullptr);
    logging::error("nobody listens");
}

TEST(logging, a_new_sink_receives_only_later_messages) {
    auto first  = std::make_shared<fakes::recording_log_sink>();
    auto second = std::make_shared<fakes::recording_log_sink>();

    logging::set_sink(first);
    logging::info("one");
    logging::set_sink(second);
    logging::info("two");
    logging::set_sink(nullptr);

    ASSERT_EQ(first->records().size(), 1U);
    EXPECT_EQ(first->records()[0].message, "one");
    ASSERT_EQ(second->records().size(), 1U);
    EXPECT_EQ(second->records()[0].message, "two");
}

TEST(logging, level_names_are_stable) {
    EXPECT_EQ(logging::to_string(logging::level::info), "info");
    EXPECT_EQ(logging::to_string(logging::level::warning), "warning");
    EXPECT_EQ(logging::to_string(logging::level::error), "error");
}
