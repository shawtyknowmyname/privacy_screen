// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/startup/logon_task_autostart.hpp"

#include "support/temp_directory.hpp"

#include <windows.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace {

using privacy_screen::tests::support::temp_directory;
using privacy_screen::win::background_worker;
using privacy_screen::win::startup::logon_task_autostart;
using privacy_screen::win::startup::logon_tasks;
using namespace std::chrono_literals;

using task_map = std::map<std::wstring, std::wstring, std::less<>>;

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

// The copies are real files, since a task whose program is gone moves to this copy.
class logon_task_autostart_test : public testing::Test {
protected:
    logon_task_autostart_test()
        : this_exe_(make_copy(L"Apps")),
          other_exe_(make_copy(L"Old")),
          gone_exe_((folder_.path() / L"Gone" / L"privacy_screen.exe").wstring()),
          worker_(std::move(*background_worker::start({}))),
          autostart_(make_autostart(this_exe_)) {}

    std::wstring make_copy(const wchar_t* subfolder) {
        const auto path = folder_.path() / subfolder / L"privacy_screen.exe";
        std::filesystem::create_directories(path.parent_path());
        const std::ofstream file(path);
        EXPECT_TRUE(file.is_open()) << path;
        return path.wstring();
    }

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

    void update_task() {
        autostart_->update_task();
        settle();
    }

    temp_directory                        folder_;
    const std::wstring                    this_exe_;
    const std::wstring                    other_exe_;
    const std::wstring                    gone_exe_;
    std::shared_ptr<task_table>           table_ = std::make_shared<task_table>();
    std::unique_ptr<background_worker>    worker_;
    std::unique_ptr<logon_task_autostart> autostart_;
};

} // namespace

TEST_F(logon_task_autostart_test, is_off_without_a_task) {
    EXPECT_EQ(query(), false);
}

TEST_F(logon_task_autostart_test, is_on_when_the_task_starts_this_exe_whatever_the_case) {
    std::wstring shouted = this_exe_;
    std::ranges::transform(shouted, shouted.begin(),
                           [](wchar_t c) { return static_cast<wchar_t>(std::towupper(c)); });
    table_->programs[L"current"] = shouted;

    EXPECT_EQ(query(), true);
}

TEST_F(logon_task_autostart_test, is_off_when_the_task_starts_another_copy) {
    table_->programs[L"current"] = other_exe_;

    EXPECT_EQ(query(), false);
}

TEST_F(logon_task_autostart_test, counts_the_task_of_an_earlier_version) {
    table_->programs[L"legacy"] = this_exe_;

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
    table_->programs[L"current"] = other_exe_;

    EXPECT_EQ(set_enabled(true), true);
    EXPECT_EQ(table_->programs, (task_map{{L"current", this_exe_}}));
}

// Left in place, the earlier version's task would race the new one at sign-in.
TEST_F(logon_task_autostart_test, turning_on_removes_the_task_of_an_earlier_version) {
    table_->programs[L"legacy"] = this_exe_;

    EXPECT_EQ(set_enabled(true), true);
    EXPECT_EQ(table_->programs, (task_map{{L"current", this_exe_}}));
}

TEST_F(logon_task_autostart_test, a_refused_registration_reports_failure) {
    table_->programs[L"legacy"] = this_exe_;
    table_->register_error      = E_ACCESSDENIED;

    EXPECT_EQ(set_enabled(true), std::nullopt);
    EXPECT_EQ(table_->programs, (task_map{{L"legacy", this_exe_}}));
}

TEST_F(logon_task_autostart_test, turning_off_removes_both_tasks) {
    table_->programs[L"current"] = this_exe_;
    table_->programs[L"legacy"]  = this_exe_;

    EXPECT_EQ(set_enabled(false), false);
    EXPECT_TRUE(table_->programs.empty());
}

TEST_F(logon_task_autostart_test, a_refused_removal_reports_failure) {
    table_->programs[L"current"] = this_exe_;
    table_->delete_error         = E_ACCESSDENIED;

    EXPECT_EQ(set_enabled(false), std::nullopt);
}

// Migration changes the name and the settings, not which copy starts.
TEST_F(logon_task_autostart_test, migration_moves_the_old_task_with_its_program) {
    table_->programs[L"legacy"] = other_exe_;

    update_task();

    EXPECT_EQ(table_->programs, (task_map{{L"current", other_exe_}}));
    EXPECT_EQ(query(), false);
}

TEST_F(logon_task_autostart_test, migration_keeps_a_task_already_under_the_new_name) {
    table_->programs[L"current"] = this_exe_;
    table_->programs[L"legacy"]  = other_exe_;

    update_task();

    EXPECT_EQ(table_->programs, (task_map{{L"current", this_exe_}}));
    EXPECT_EQ(table_->registrations, 0);
}

TEST_F(logon_task_autostart_test, migration_keeps_the_old_task_when_it_cannot_register) {
    table_->programs[L"legacy"] = this_exe_;
    table_->register_error      = E_ACCESSDENIED;

    update_task();

    EXPECT_EQ(table_->programs, (task_map{{L"legacy", this_exe_}}));
}

TEST_F(logon_task_autostart_test, migration_leaves_the_tasks_alone_without_an_old_one) {
    table_->programs[L"current"] = other_exe_;

    update_task();

    EXPECT_EQ(table_->programs, (task_map{{L"current", other_exe_}}));
    EXPECT_EQ(table_->registrations, 0);
}

// The copy the task started was moved or deleted, so nothing would start at sign-in.
TEST_F(logon_task_autostart_test, takes_over_a_task_whose_program_is_gone) {
    table_->programs[L"current"] = gone_exe_;

    update_task();

    EXPECT_EQ(table_->programs, (task_map{{L"current", this_exe_}}));
    EXPECT_EQ(query(), true);
}

TEST_F(logon_task_autostart_test, takes_over_an_old_task_whose_program_is_gone) {
    table_->programs[L"legacy"] = gone_exe_;

    update_task();

    EXPECT_EQ(table_->programs, (task_map{{L"current", this_exe_}}));
}

TEST_F(logon_task_autostart_test, keeps_a_task_whose_program_is_gone_when_it_cannot_register) {
    table_->programs[L"current"] = gone_exe_;
    table_->register_error       = E_ACCESSDENIED;

    update_task();

    EXPECT_EQ(table_->programs, (task_map{{L"current", gone_exe_}}));
}

TEST_F(logon_task_autostart_test, takes_over_nothing_without_the_path_of_the_exe) {
    autostart_                   = make_autostart(L"");
    table_->programs[L"current"] = gone_exe_;

    update_task();

    EXPECT_EQ(table_->programs, (task_map{{L"current", gone_exe_}}));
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
