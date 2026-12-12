// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/logging/log.hpp"

#include <windows.h>

#include <wil/resource.h>

#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string_view>

namespace privacy_screen::win::logging {

/// `%LOCALAPPDATA%\privacy_screen\logs`, created if it does not exist yet.
[[nodiscard]] std::expected<std::filesystem::path, HRESULT> default_log_directory() noexcept;

/// Appends UTF-8 lines to `current_file_name` in a directory. When the file reaches the size
/// limit it is renamed to `previous_file_name`, replacing the older one, so the logs never take
/// much more than twice the limit.
class file_log_sink final : public core::logging::sink {
public:
    static constexpr std::uint64_t default_max_bytes = 1024 * 1024;

    static constexpr wchar_t current_file_name[]  = L"privacy_screen.log";
    static constexpr wchar_t previous_file_name[] = L"privacy_screen.1.log";

    /// Opens the log in `directory` for appending. Fails with a sharing violation while another
    /// process writes to the same file.
    [[nodiscard]] static std::expected<std::shared_ptr<file_log_sink>, HRESULT>
    open(const std::filesystem::path& directory,
         std::uint64_t                max_bytes = default_max_bytes) noexcept;

    void write(core::logging::level severity, std::string_view message) noexcept override;

private:
    file_log_sink(std::filesystem::path directory, std::uint64_t max_bytes, wil::unique_hfile file,
                  std::uint64_t size) noexcept;

    void rotate() noexcept;
    void append(std::string_view line) noexcept;

    const std::filesystem::path directory_;
    const std::uint64_t         max_bytes_;

    std::mutex        mutex_;
    wil::unique_hfile file_;
    std::uint64_t     size_;
};

} // namespace privacy_screen::win::logging
