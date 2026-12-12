// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <windows.h>

#include <chrono>
#include <expected>
#include <functional>
#include <memory>
#include <thread>

namespace privacy_screen::win {

/// Runs jobs one at a time, in the order they were posted, on a thread of its own in the COM
/// multithreaded apartment. Calls that can block for long, such as WMI and Task Scheduler, run
/// here so that the window thread keeps answering messages.
///
/// A job may hand back a completion, which runs on the owner's thread: the worker posts
/// `notify_message` to `notify_window`, and the owner calls `run_completions` when it arrives.
/// Everything except the jobs themselves runs on the owner's thread.
///
/// A job outlives the owner if shutdown gives up on it, so it must own what it touches, for
/// example through a `shared_ptr`.
class background_worker {
public:
    using completion = std::move_only_function<void() noexcept>;
    using job        = std::move_only_function<completion() noexcept>;

    struct options {
        HWND notify_window  = nullptr;
        UINT notify_message = 0;

        /// How long destruction waits for the queued jobs before it leaves the thread to end with
        /// the process.
        std::chrono::milliseconds shutdown_timeout = std::chrono::seconds(3);
    };

    [[nodiscard]] static std::expected<std::unique_ptr<background_worker>, HRESULT>
    start(options settings) noexcept;

    background_worker(const background_worker&)            = delete;
    background_worker(background_worker&&)                 = delete;
    background_worker& operator=(const background_worker&) = delete;
    background_worker& operator=(background_worker&&)      = delete;

    /// Lets the queued jobs finish, waiting no longer than `shutdown_timeout`.
    ~background_worker();

    /// Queues `work`. Returns false if there was no memory to queue it.
    [[nodiscard]] bool post(job work) noexcept;

    /// Runs the completions handed back so far.
    void run_completions() noexcept;

    /// Waits until every job posted so far has run. Returns false if `timeout` passed first.
    [[nodiscard]] bool wait_idle(std::chrono::milliseconds timeout) noexcept;

private:
    struct shared_state;

    explicit background_worker(std::shared_ptr<shared_state> state) noexcept;

    static void run(const std::shared_ptr<shared_state>& state) noexcept;

    std::shared_ptr<shared_state> state_;
    std::thread                   thread_;
};

} // namespace privacy_screen::win
