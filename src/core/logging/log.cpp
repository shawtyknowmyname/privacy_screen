// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/logging/log.hpp"

#include <atomic>
#include <string>

namespace privacy_screen::core::logging {

namespace {

std::atomic<std::shared_ptr<sink>> active_sink;

} // namespace

void set_sink(std::shared_ptr<sink> target) noexcept {
    active_sink.store(std::move(target));
}

namespace detail {

void write(level severity, std::string_view format, std::format_args args) noexcept {
    const auto target = active_sink.load();
    if (!target) {
        return;
    }

    try {
        const std::string message = std::vformat(format, args);
        target->write(severity, message);
    } catch (...) {
        // Logging must never take the app down; out of memory is the only realistic cause here.
    }
}

} // namespace detail

} // namespace privacy_screen::core::logging
