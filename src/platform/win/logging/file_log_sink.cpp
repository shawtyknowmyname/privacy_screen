// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/logging/file_log_sink.hpp"

#include "platform/win/common/hresult.hpp"

#include <windows.h>
#include <shlobj.h>

#include <wil/resource.h>

#include <format>
#include <new>
#include <string>
#include <system_error>
#include <utility>

namespace privacy_screen::win::logging {

namespace {

// `FILE_SHARE_DELETE` lets `rotate()` rename the file while this handle is still open, so no
// message is lost if the new file cannot be created.
[[nodiscard]] std::expected<wil::unique_hfile, HRESULT>
open_for_append(const std::filesystem::path& path) noexcept {
    wil::unique_hfile file(CreateFileW(path.c_str(), FILE_APPEND_DATA,
                                       FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS,
                                       FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!file) {
        return std::unexpected(last_error_hresult());
    }
    return file;
}

[[nodiscard]] std::string format_line(core::logging::level severity, std::string_view message) {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    return std::format("{:04}-{:02}-{:02} {:02}:{:02}:{:02}.{:03} [{:>5}] {:<7} {}\r\n", now.wYear,
                       now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond,
                       now.wMilliseconds, GetCurrentThreadId(), core::logging::to_string(severity),
                       message);
}

} // namespace

std::expected<std::filesystem::path, HRESULT> default_log_directory() noexcept {
    wil::unique_cotaskmem_string local_app_data;
    const HRESULT                hr =
        SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, local_app_data.put());
    if (FAILED(hr)) {
        return std::unexpected(hr);
    }

    try {
        auto directory = std::filesystem::path(local_app_data.get()) / L"privacy_screen" / L"logs";
        std::error_code error;
        std::filesystem::create_directories(directory, error);
        if (error) {
            return std::unexpected(HRESULT_FROM_WIN32(static_cast<DWORD>(error.value())));
        }
        return directory;
    } catch (const std::bad_alloc&) {
        return std::unexpected(E_OUTOFMEMORY);
    }
}

std::expected<std::shared_ptr<file_log_sink>, HRESULT>
file_log_sink::open(const std::filesystem::path& directory, std::uint64_t max_bytes) noexcept {
    try {
        auto file = open_for_append(directory / current_file_name);
        if (!file) {
            return std::unexpected(file.error());
        }

        LARGE_INTEGER size{};
        if (GetFileSizeEx(file->get(), &size) == 0) {
            return std::unexpected(last_error_hresult());
        }

        return std::shared_ptr<file_log_sink>(new file_log_sink(
            directory, max_bytes, std::move(*file), static_cast<std::uint64_t>(size.QuadPart)));
    } catch (const std::bad_alloc&) {
        return std::unexpected(E_OUTOFMEMORY);
    }
}

file_log_sink::file_log_sink(std::filesystem::path directory, std::uint64_t max_bytes,
                             wil::unique_hfile file, std::uint64_t size) noexcept
    : directory_(std::move(directory)),
      max_bytes_(max_bytes),
      file_(std::move(file)),
      size_(size) {}

void file_log_sink::write(core::logging::level severity, std::string_view message) noexcept {
    std::string line;
    try {
        line = format_line(severity, message);
    } catch (...) {
        return;
    }

    const std::lock_guard lock(mutex_);
    if (size_ >= max_bytes_) {
        rotate();
    }
    append(line);
}

void file_log_sink::rotate() noexcept {
    try {
        const auto current  = directory_ / current_file_name;
        const auto previous = directory_ / previous_file_name;

        // On failure the sink keeps appending to the oversized file and retries on the next
        // write; dropping messages would defeat the point of the log. A missing file (deleted by
        // the user, or renamed by an earlier attempt that could not reopen) only needs a reopen.
        if (MoveFileExW(current.c_str(), previous.c_str(), MOVEFILE_REPLACE_EXISTING) == 0
            && GetLastError() != ERROR_FILE_NOT_FOUND) {
            return;
        }
        auto reopened = open_for_append(current);
        if (!reopened) {
            return;
        }
        file_ = std::move(*reopened);
        size_ = 0;
    } catch (const std::bad_alloc&) {
    }
}

void file_log_sink::append(std::string_view line) noexcept {
    DWORD written = 0;
    if (WriteFile(file_.get(), line.data(), static_cast<DWORD>(line.size()), &written, nullptr)
        != 0) {
        size_ += written;
    }
}

} // namespace privacy_screen::win::logging
