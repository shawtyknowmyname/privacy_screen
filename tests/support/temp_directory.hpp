// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <windows.h>

#include <atomic>
#include <filesystem>
#include <format>
#include <system_error>

namespace privacy_screen::tests::support {

/// A fresh, empty directory under the user's temp folder, removed with everything in it when the
/// object goes away.
class temp_directory {
public:
    temp_directory()
        : path_(make_unique_path()) {
        std::filesystem::create_directories(path_);
    }

    temp_directory(const temp_directory&)            = delete;
    temp_directory& operator=(const temp_directory&) = delete;

    ~temp_directory() {
        std::error_code ignored;
        std::filesystem::remove_all(path_, ignored);
    }

    [[nodiscard]] const std::filesystem::path& path() const noexcept {
        return path_;
    }

private:
    static std::filesystem::path make_unique_path() {
        static std::atomic<unsigned> counter{0};
        return std::filesystem::temp_directory_path()
               / std::format("privacy_screen_tests_{}_{}", GetCurrentProcessId(), ++counter);
    }

    std::filesystem::path path_;
};

} // namespace privacy_screen::tests::support
