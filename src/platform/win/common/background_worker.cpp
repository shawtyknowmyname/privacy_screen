// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/common/background_worker.hpp"

#include "core/logging/log.hpp"
#include "platform/win/common/hresult.hpp"

#include <objbase.h>

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <new>
#include <system_error>
#include <utility>
#include <vector>

namespace privacy_screen::win {

struct background_worker::shared_state {
    explicit shared_state(const options& settings) noexcept
        : notify_window(settings.notify_window),
          notify_message(settings.notify_message),
          shutdown_timeout(settings.shutdown_timeout) {}

    const HWND                      notify_window;
    const UINT                      notify_message;
    const std::chrono::milliseconds shutdown_timeout;

    std::mutex mutex;
    // Signalled when a job is queued or the worker is asked to stop.
    std::condition_variable wake;
    // Signalled when a job has run or the thread is about to end.
    std::condition_variable progress;

    std::deque<job>         jobs;
    std::vector<completion> completions;
    std::uint64_t           posted   = 0;
    std::uint64_t           finished = 0;
    bool                    stopping = false;
    bool                    exited   = false;
};

std::expected<std::unique_ptr<background_worker>, HRESULT>
background_worker::start(options settings) noexcept {
    try {
        auto                               state = std::make_shared<shared_state>(settings);
        std::unique_ptr<background_worker> worker{new background_worker(state)};
        worker->thread_ = std::thread(&background_worker::run, std::move(state));
        return worker;
    } catch (const std::bad_alloc&) {
        return std::unexpected(E_OUTOFMEMORY);
    } catch (const std::system_error& error) {
        core::logging::error("Background thread could not be started: {}", error.what());
        return std::unexpected(E_FAIL);
    }
}

background_worker::background_worker(std::shared_ptr<shared_state> state) noexcept
    : state_(std::move(state)) {}

background_worker::~background_worker() {
    if (!thread_.joinable()) {
        return;
    }
    {
        const std::lock_guard lock(state_->mutex);
        state_->stopping = true;
    }
    state_->wake.notify_one();

    bool exited = false;
    {
        std::unique_lock lock(state_->mutex);
        exited = state_->progress.wait_for(lock, state_->shutdown_timeout,
                                           [this] { return state_->exited; });
    }
    if (exited) {
        thread_.join();
        return;
    }
    core::logging::warning("A background job was still running at exit and was left unfinished");
    thread_.detach();
}

bool background_worker::post(job work) noexcept {
    try {
        const std::lock_guard lock(state_->mutex);
        state_->jobs.push_back(std::move(work));
        ++state_->posted;
    } catch (const std::bad_alloc&) {
        return false;
    }
    state_->wake.notify_one();
    return true;
}

void background_worker::run_completions() noexcept {
    std::vector<completion> ready;
    {
        const std::lock_guard lock(state_->mutex);
        ready.swap(state_->completions);
    }
    for (auto& done : ready) {
        done();
    }
}

bool background_worker::wait_idle(std::chrono::milliseconds timeout) noexcept {
    std::unique_lock lock(state_->mutex);
    const auto       target = state_->posted;
    return state_->progress.wait_for(lock, timeout,
                                     [this, target] { return state_->finished >= target; });
}

void background_worker::run(const std::shared_ptr<shared_state>& state) noexcept {
    // Initialised for the thread's whole life, so each job finds COM ready.
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(com)) {
        core::logging::error("COM could not be initialised on the background thread ({})",
                             hresult_text{com});
    }

    std::unique_lock lock(state->mutex);
    for (;;) {
        state->wake.wait(lock, [&state] { return !state->jobs.empty() || state->stopping; });
        if (state->jobs.empty()) {
            break;
        }
        job work = std::move(state->jobs.front());
        state->jobs.pop_front();
        lock.unlock();

        completion done = work();
        // Destroyed outside the lock, since what the job captured may take a while to release.
        work = nullptr;

        lock.lock();
        bool handed_back = false;
        if (done) {
            try {
                state->completions.push_back(std::move(done));
                handed_back = true;
            } catch (const std::bad_alloc&) {
                core::logging::error("A background job's result was lost for lack of memory");
            }
        }
        ++state->finished;
        state->progress.notify_all();
        if (handed_back && state->notify_window != nullptr) {
            PostMessageW(state->notify_window, state->notify_message, 0, 0);
        }
    }
    lock.unlock();

    if (SUCCEEDED(com)) {
        CoUninitialize();
    }
    {
        const std::lock_guard exit_lock(state->mutex);
        state->exited = true;
    }
    state->progress.notify_all();
}

} // namespace privacy_screen::win
