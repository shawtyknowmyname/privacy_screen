// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/startup/logon_task_autostart.hpp"

#include <windows.h>

#include <gtest/gtest.h>

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace {

using privacy_screen::win::background_worker;
using privacy_screen::win::startup::logon_task_autostart;
using privacy_screen::win::startup::logon_tasks;
using namespace std::chrono_literals;

using task_map = std::map<std::wstring, std::wstring, std::less<>>;

constexpr wchar_t this_exe[]  = L"C:\\Apps\\privacy_screen.exe";
constexpr wchar_t other_exe[] = L"D:\\Old\\privacy_screen.exe";

// Shared with the test, which reads it only after the worker is idle.
struct task_table {
    task_map               programs;
    int                    registrations = 0;
    std::optional<HRESULT> read_error;
    std::optional<HRESULT> register_error;
    std::optional<HRESULT> delete_error;
};

class fake_tasks final : public logon_tasks {
public:
    explicit fake_tasks(std::shared_ptr<task_table> table) noexcept
        : table_(std::move(table)) {}

    std::expected<std::optional<std::wstring>, HRESULT>
    program(std::wstring_view name) noexcept override {
        if (table_->read_error) {
            return std::unexpected(*table_->read_error);
        }
        const auto found = table_->programs.find(name);
        if (found == table_->programs.end()) {
            return std::optional<std::wstring>{};
        }
        return std::optional<std::wstring>(found->second);
    }

    std::expected<void, HRESULT> register_task(std::wstring_view name,
                                               std::wstring_view program) noexcept override {
        if (table_->register_error) {
            return std::unexpected(*table_->register_error);
        }
        table_->programs.insert_or_assign(std::wstring(name), std::wstring(program));
        ++table_->registrations;
        return {};
    }

    std::expected<void, HRESULT> delete_task(std::wstring_view name) noexcept override {
        if (table_->delete_error) {
            return std::unexpected(*table_->delete_error);
        }
        if (const auto found = table_->programs.find(name); found != table_->programs.end()) {
            table_->programs.erase(found);
        }
        return {};
    }

private:
    std::shared_ptr<task_table> table_;
};

class logon_task_autostart_test : public testing::Test {
protected:
    logon_task_autostart_test()
        : worker_(std::move(*background_worker::start({}))),
          autostart_(make_autostart(this_exe)) {}

    std::unique_ptr<logon_task_autostart> make_autostart(std::wstring program) {
        return std::make_unique<logon_task_autostart>(
            *worker_, std::make_unique<fake_tasks>(table_), std::move(program),
            privacy_screen::win::startup::autostart_task_names{.current = L"current",
                                                               .legacy  = L"legacy"});
    }

    void settle() {
        ASSERT_TRUE(worker_->wait_idle(5s));
        worker_->run_completions();
    }

    // The answer as the owner's thread receives it.
    std::optional<bool>
    answer(const std::function<bool(logon_task_autostart::result_handler)>& request) {
        bool                answered = false;
        std::optional<bool> result;
        EXPECT_TRUE(request([&](std::optional<bool> enabled) noexcept {
            answered = true;
            result   = enabled;
        }));
        settle();
        EXPECT_TRUE(answered);
        return result;
    }

    std::optional<bool> query() {
        return answer([this](logon_task_autostart::result_handler done) {
            return autostart_->query(std::move(done));
        });
    }

    std::optional<bool> set_enabled(bool enabled) {
        return answer([this, enabled](logon_task_autostart::result_handler done) {
            return autostart_->set_enabled(enabled, std::move(done));
        });
    }

    std::shared_ptr<task_table>           table_ = std::make_shared<task_table>();
    std::unique_ptr<background_worker>    worker_;
    std::unique_ptr<logon_task_autostart> autostart_;
};

} // namespace

TEST_F(logon_task_autostart_test, is_off_without_a_task) {
    EXPECT_EQ(query(), false);
}

TEST_F(logon_task_autostart_test, is_on_when_the_task_starts_this_exe_whatever_the_case) {
    table_->programs[L"current"] = L"c:\\apps\\PRIVACY_SCREEN.exe";

    EXPECT_EQ(query(), true);
}

// The task outlives a moved or deleted copy; it does not start this one.
TEST_F(logon_task_autostart_test, is_off_when_the_task_starts_another_copy) {
    table_->programs[L"current"] = other_exe;

    EXPECT_EQ(query(), false);
}

TEST_F(logon_task_autostart_test, counts_the_task_of_an_earlier_version) {
    table_->programs[L"legacy"] = this_exe;

    EXPECT_EQ(query(), true);
}

TEST_F(logon_task_autostart_test, is_unknown_when_the_tasks_cannot_be_read) {
    table_->read_error = E_ACCESSDENIED;

    EXPECT_EQ(query(), std::nullopt);
}

TEST_F(logon_task_autostart_test, is_unknown_without_the_path_of_the_exe) {
    autostart_ = make_autostart(L"");

    EXPECT_EQ(query(), std::nullopt);
    EXPECT_EQ(set_enabled(true), std::nullopt);
    EXPECT_EQ(table_->registrations, 0);
}

TEST_F(logon_task_autostart_test, turning_on_points_the_task_at_this_exe) {
    table_->programs[L"current"] = other_exe;

    EXPECT_EQ(set_enabled(true), true);
    EXPECT_EQ(table_->programs, (task_map{{L"current", this_exe}}));
}

// Left in place, the earlier version's task would race the new one at sign-in.
TEST_F(logon_task_autostart_test, turning_on_removes_the_task_of_an_earlier_version) {
    table_->programs[L"legacy"] = this_exe;

    EXPECT_EQ(set_enabled(true), true);
    EXPECT_EQ(table_->programs, (task_map{{L"current", this_exe}}));
}

TEST_F(logon_task_autostart_test, a_refused_registration_reports_failure) {
    table_->programs[L"legacy"] = this_exe;
    table_->register_error      = E_ACCESSDENIED;

    EXPECT_EQ(set_enabled(true), std::nullopt);
    EXPECT_EQ(table_->programs, (task_map{{L"legacy", this_exe}}));
}

TEST_F(logon_task_autostart_test, turning_off_removes_both_tasks) {
    table_->programs[L"current"] = this_exe;
    table_->programs[L"legacy"]  = this_exe;

    EXPECT_EQ(set_enabled(false), false);
    EXPECT_TRUE(table_->programs.empty());
}

TEST_F(logon_task_autostart_test, a_refused_removal_reports_failure) {
    table_->programs[L"current"] = this_exe;
    table_->delete_error         = E_ACCESSDENIED;

    EXPECT_EQ(set_enabled(false), std::nullopt);
}

// Migration changes the name and the settings, not which copy starts.
TEST_F(logon_task_autostart_test, migration_moves_the_old_task_with_its_program) {
    table_->programs[L"legacy"] = other_exe;

    autostart_->migrate_legacy_task();
    settle();

    EXPECT_EQ(table_->programs, (task_map{{L"current", other_exe}}));
    EXPECT_EQ(query(), false);
}

TEST_F(logon_task_autostart_test, migration_keeps_a_task_already_under_the_new_name) {
    table_->programs[L"current"] = this_exe;
    table_->programs[L"legacy"]  = other_exe;

    autostart_->migrate_legacy_task();
    settle();

    EXPECT_EQ(table_->programs, (task_map{{L"current", this_exe}}));
    EXPECT_EQ(table_->registrations, 0);
}

TEST_F(logon_task_autostart_test, migration_keeps_the_old_task_when_it_cannot_register) {
    table_->programs[L"legacy"] = this_exe;
    table_->register_error      = E_ACCESSDENIED;

    autostart_->migrate_legacy_task();
    settle();

    EXPECT_EQ(table_->programs, (task_map{{L"legacy", this_exe}}));
}

TEST_F(logon_task_autostart_test, migration_leaves_the_tasks_alone_without_an_old_one) {
    table_->programs[L"current"] = other_exe;

    autostart_->migrate_legacy_task();
    settle();

    EXPECT_EQ(table_->programs, (task_map{{L"current", other_exe}}));
    EXPECT_EQ(table_->registrations, 0);
}

TEST_F(logon_task_autostart_test, answers_only_when_the_owner_runs_the_completions) {
    bool answered = false;
    ASSERT_TRUE(autostart_->query([&](std::optional<bool>) noexcept { answered = true; }));
    ASSERT_TRUE(worker_->wait_idle(5s));
    EXPECT_FALSE(answered);

    worker_->run_completions();
    EXPECT_TRUE(answered);
}
