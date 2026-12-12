// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/common/background_worker.hpp"

#include <windows.h>
#include <objbase.h>

#include <gtest/gtest.h>
#include <wil/resource.h>

#include <chrono>
#include <future>
#include <thread>
#include <vector>

namespace {

using privacy_screen::win::background_worker;
using namespace std::chrono_literals;

constexpr UINT results_ready = WM_APP + 7;

std::unique_ptr<background_worker> start_worker(background_worker::options settings = {}) {
    auto worker = background_worker::start(settings);
    EXPECT_TRUE(worker.has_value());
    return worker ? std::move(*worker) : nullptr;
}

} // namespace

TEST(background_worker, runs_jobs_one_at_a_time_in_posting_order_on_its_own_thread) {
    auto worker = start_worker();

    std::vector<int> order;
    std::thread::id  job_thread;
    for (int i = 0; i < 5; ++i) {
        ASSERT_TRUE(worker->post([&order, &job_thread, i]() noexcept {
            order.push_back(i);
            job_thread = std::this_thread::get_id();
            return background_worker::completion{};
        }));
    }
    ASSERT_TRUE(worker->wait_idle(5s));

    EXPECT_EQ(order, (std::vector<int>{0, 1, 2, 3, 4}));
    EXPECT_NE(job_thread, std::this_thread::get_id());
}

TEST(background_worker, runs_completions_on_the_owner_thread_once_it_asks) {
    wil::unique_hwnd window{CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
                                            GetModuleHandleW(nullptr), nullptr)};
    ASSERT_TRUE(window);
    auto worker = start_worker({.notify_window = window.get(), .notify_message = results_ready});

    std::thread::id completion_thread;
    ASSERT_TRUE(worker->post([&completion_thread]() noexcept -> background_worker::completion {
        return [&completion_thread]() noexcept {
            completion_thread = std::this_thread::get_id();
        };
    }));
    ASSERT_TRUE(worker->wait_idle(5s));
    EXPECT_EQ(completion_thread, std::thread::id{});

    MSG message{};
    EXPECT_NE(PeekMessageW(&message, window.get(), results_ready, results_ready, PM_REMOVE), 0);
    worker->run_completions();
    EXPECT_EQ(completion_thread, std::this_thread::get_id());
}

TEST(background_worker, posts_no_message_for_a_job_without_a_completion) {
    wil::unique_hwnd window{CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
                                            GetModuleHandleW(nullptr), nullptr)};
    ASSERT_TRUE(window);
    auto worker = start_worker({.notify_window = window.get(), .notify_message = results_ready});

    ASSERT_TRUE(worker->post([]() noexcept { return background_worker::completion{}; }));
    ASSERT_TRUE(worker->wait_idle(5s));

    MSG message{};
    EXPECT_EQ(PeekMessageW(&message, window.get(), results_ready, results_ready, PM_REMOVE), 0);
}

TEST(background_worker, jobs_run_in_the_multithreaded_apartment) {
    auto worker = start_worker();

    APTTYPE apartment = APTTYPE_STA;
    ASSERT_TRUE(worker->post([&apartment]() noexcept {
        APTTYPEQUALIFIER qualifier{};
        CoGetApartmentType(&apartment, &qualifier);
        return background_worker::completion{};
    }));
    ASSERT_TRUE(worker->wait_idle(5s));

    EXPECT_EQ(apartment, APTTYPE_MTA);
}

TEST(background_worker, waiting_for_idle_times_out_while_a_job_runs) {
    auto worker = start_worker();

    std::promise<void> gate;
    ASSERT_TRUE(worker->post([opened = gate.get_future().share()]() noexcept {
        opened.wait();
        return background_worker::completion{};
    }));

    EXPECT_FALSE(worker->wait_idle(50ms));
    gate.set_value();
    EXPECT_TRUE(worker->wait_idle(5s));
}

TEST(background_worker, destruction_lets_the_queued_jobs_finish) {
    auto worker = start_worker();

    int runs = 0;
    for (int i = 0; i < 3; ++i) {
        ASSERT_TRUE(worker->post([&runs]() noexcept {
            std::this_thread::sleep_for(10ms);
            ++runs;
            return background_worker::completion{};
        }));
    }
    worker.reset();

    EXPECT_EQ(runs, 3);
}

// A hung WMI or Task Scheduler call must not keep the app from exiting.
TEST(background_worker, destruction_gives_up_on_a_job_that_does_not_finish) {
    auto worker = start_worker({.shutdown_timeout = 100ms});

    std::promise<void> gate;
    ASSERT_TRUE(worker->post([opened = gate.get_future().share()]() noexcept {
        opened.wait();
        return background_worker::completion{};
    }));

    const auto before = std::chrono::steady_clock::now();
    worker.reset();
    EXPECT_LT(std::chrono::steady_clock::now() - before, 2s);

    gate.set_value();
}
