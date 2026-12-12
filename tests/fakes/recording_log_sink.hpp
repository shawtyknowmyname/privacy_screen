// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include "core/logging/log.hpp"

#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace privacy_screen::tests::fakes {

/// Keeps every message in memory so tests can assert what was logged.
class recording_log_sink final : public core::logging::sink {
public:
    struct record {
        core::logging::level level;
        std::string          message;
    };

    void write(core::logging::level severity, std::string_view message) noexcept override {
        const std::lock_guard lock(mutex_);
        records_.push_back({severity, std::string(message)});
    }

    [[nodiscard]] std::vector<record> records() const {
        const std::lock_guard lock(mutex_);
        return records_;
    }

private:
    mutable std::mutex  mutex_;
    std::vector<record> records_;
};

/// Installs a recording sink for the lifetime of a test and turns logging off afterwards, so
/// messages from one test never leak into another.
class scoped_recording_log {
public:
    scoped_recording_log()
        : sink_(std::make_shared<recording_log_sink>()) {
        core::logging::set_sink(sink_);
    }

    scoped_recording_log(const scoped_recording_log&)            = delete;
    scoped_recording_log& operator=(const scoped_recording_log&) = delete;

    ~scoped_recording_log() {
        core::logging::set_sink(nullptr);
    }

    [[nodiscard]] std::vector<recording_log_sink::record> records() const {
        return sink_->records();
    }

private:
    std::shared_ptr<recording_log_sink> sink_;
};

} // namespace privacy_screen::tests::fakes
