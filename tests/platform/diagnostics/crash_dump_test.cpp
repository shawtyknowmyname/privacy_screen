// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/diagnostics/crash_dump.hpp"

#include "support/temp_directory.hpp"

#include <windows.h>

#include <gtest/gtest.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <string_view>

namespace diagnostics = privacy_screen::win::diagnostics;
namespace support     = privacy_screen::tests::support;

TEST(crash_dump, writes_a_minidump_of_the_running_process) {
    const support::temp_directory directory;
    const auto                    path = directory.path() / L"test.dmp";

    ASSERT_TRUE(diagnostics::write_minidump(path).has_value());

    std::array<char, 4> signature{};
    std::ifstream(path, std::ios::binary).read(signature.data(), signature.size());
    EXPECT_EQ(std::string_view(signature.data(), signature.size()), "MDMP");
}

TEST(crash_dump, reports_a_directory_that_does_not_exist) {
    const support::temp_directory directory;
    const auto                    path = directory.path() / L"missing" / L"test.dmp";

    const auto result = diagnostics::write_minidump(path);
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND));
    EXPECT_FALSE(std::filesystem::exists(path));
}
