// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cstdint>
#include <format>
#include <memory>
#include <string_view>
#include <utility>

namespace privacy_screen::core::logging {

enum class level : std::uint8_t {
    info    = 0,
    warning = 1,
    error   = 2,
};

[[nodiscard]] constexpr std::string_view to_string(level severity) noexcept {
    switch (severity) {
        case level::info:
            return "info";
        case level::warning:
            return "warning";
        case level::error:
            return "error";
    }
    return "unknown";
}

/// Destination for finished log messages. Implementations must accept calls from any thread.
class sink {
public:
    sink()                       = default;
    sink(const sink&)            = delete;
    sink(sink&&)                 = delete;
    sink& operator=(const sink&) = delete;
    sink& operator=(sink&&)      = delete;
    virtual ~sink()              = default;

    virtual void write(level severity, std::string_view message) noexcept = 0;
};

/// Routes every following log call to `target`; null turns logging off. A call already in
/// progress keeps the previous sink alive until it returns.
void set_sink(std::shared_ptr<sink> target) noexcept;

namespace detail {

void write(level severity, std::string_view format, std::format_args args) noexcept;

} // namespace detail

/// Formats and writes one message. Never throws: a message that cannot be formatted is dropped.
template <typename... Args>
void write(level severity, std::format_string<Args...> format, Args&&... args) noexcept {
    detail::write(severity, format.get(), std::make_format_args(args...));
}

template <typename... Args>
void info(std::format_string<Args...> format, Args&&... args) noexcept {
    write(level::info, format, std::forward<Args>(args)...);
}

template <typename... Args>
void warning(std::format_string<Args...> format, Args&&... args) noexcept {
    write(level::warning, format, std::forward<Args>(args)...);
}

template <typename... Args>
void error(std::format_string<Args...> format, Args&&... args) noexcept {
    write(level::error, format, std::forward<Args>(args)...);
}

} // namespace privacy_screen::core::logging
