// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/backlight.hpp"

#include <windows.h>

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <future>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace {

using privacy_screen::win::background_worker;
using privacy_screen::win::display::backlight;
using privacy_screen::win::display::backlight_device;
using namespace std::chrono_literals;

// Shared with the test, which reads it only after the worker is idle.
struct panel_state {
    std::optional<std::uint8_t> level         = 70;
    int                         refusals_left = 0;
    std::vector<std::uint8_t>   levels_set;
    std::shared_future<void>    reads_blocked_until;
};

class fake_panel final : public backlight_device {
public:
    explicit fake_panel(std::shared_ptr<panel_state> state) noexcept
        : state_(std::move(state)) {}

    std::optional<std::uint8_t> level() noexcept override {
        if (state_->reads_blocked_until.valid()) {
            state_->reads_blocked_until.wait();
        }
        return state_->level;
    }

    bool set_level(std::uint8_t percent) noexcept override {
        if (state_->refusals_left > 0) {
            --state_->refusals_left;
            return false;
        }
        state_->levels_set.push_back(percent);
        state_->level = percent;
        return true;
    }

private:
    std::shared_ptr<panel_state> state_;
};

// Kept apart from HKCU\Software\privacy_screen, so the suite never touches a real user's record.
constexpr wchar_t recovery_key[]   = L"Software\\privacy_screen_test\\backlight_test";
constexpr wchar_t recovery_value[] = L"BacklightLevel";

// Removes the scratch key when the test starts and when it ends.
struct scratch_key {
    scratch_key() noexcept {
        RegDeleteTreeW(HKEY_CURRENT_USER, recovery_key);
    }
    scratch_key(const scratch_key&)            = delete;
    scratch_key& operator=(const scratch_key&) = delete;
    ~scratch_key() {
        RegDeleteTreeW(HKEY_CURRENT_USER, recovery_key);
    }
};

std::optional<DWORD> recorded_level() {
    DWORD value = 0;
    DWORD size  = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER, recovery_key, recovery_value, RRF_RT_REG_DWORD, nullptr,
                     &value, &size)
        != ERROR_SUCCESS) {
        return std::nullopt;
    }
    return value;
}

// What an earlier run leaves behind when it ends while the backlight is dimmed.
void record_level(DWORD level) {
    ASSERT_EQ(RegSetKeyValueW(HKEY_CURRENT_USER, recovery_key, recovery_value, REG_DWORD, &level,
                              sizeof(level)),
              ERROR_SUCCESS);
}

class backlight_test : public testing::Test {
protected:
    backlight_test()
        : worker_(std::move(*background_worker::start({}))),
          light_(*worker_, std::make_unique<fake_panel>(panel_), recovery_key) {}

    void settle() {
        ASSERT_TRUE(worker_->wait_idle(5s));
    }

    scratch_key                        scratch_;
    std::shared_ptr<panel_state>       panel_ = std::make_shared<panel_state>();
    std::unique_ptr<background_worker> worker_;
    backlight                          light_;
};

} // namespace

TEST_F(backlight_test, dims_to_zero_and_restores_the_level_it_found) {
    light_.dim();
    light_.restore();
    settle();

    EXPECT_EQ(panel_->levels_set, (std::vector<std::uint8_t>{0, 70}));
}

// The firmware on resume or the user on the lock screen can raise the level while privacy mode
// is on; that level is the one the user expects back.
TEST_F(backlight_test, restores_a_level_raised_while_dimmed) {
    light_.dim();
    settle();
    panel_->level = 40;

    light_.dim();
    light_.restore();
    settle();

    EXPECT_EQ(panel_->levels_set, (std::vector<std::uint8_t>{0, 0, 40}));
}

TEST_F(backlight_test, leaves_a_backlight_that_is_already_off_alone) {
    panel_->level = 0;

    light_.dim();
    light_.restore();
    settle();

    EXPECT_TRUE(panel_->levels_set.empty());
}

TEST_F(backlight_test, restoring_without_dimming_changes_nothing) {
    light_.restore();
    settle();

    EXPECT_TRUE(panel_->levels_set.empty());
}

TEST_F(backlight_test, tries_a_refused_restore_again) {
    light_.dim();
    settle();
    panel_->refusals_left = 2;

    light_.restore();
    settle();

    EXPECT_EQ(panel_->levels_set, (std::vector<std::uint8_t>{0, 70}));
}

TEST_F(backlight_test, does_nothing_without_an_adjustable_backlight) {
    panel_->level.reset();

    light_.dim();
    light_.restore();
    settle();

    EXPECT_TRUE(panel_->levels_set.empty());
}

// The point of the worker: a slow driver must not hold up the window thread.
TEST_F(backlight_test, returns_before_a_slow_panel_answers) {
    std::promise<void> answer;
    panel_->reads_blocked_until = answer.get_future().share();

    const auto before = std::chrono::steady_clock::now();
    light_.dim();
    EXPECT_LT(std::chrono::steady_clock::now() - before, 1s);
    EXPECT_FALSE(worker_->wait_idle(50ms));

    answer.set_value();
    settle();
    EXPECT_EQ(panel_->levels_set, (std::vector<std::uint8_t>{0}));
}

TEST_F(backlight_test, keeps_a_record_of_the_level_only_while_dimmed) {
    light_.dim();
    settle();
    EXPECT_EQ(recorded_level(), 70U);

    light_.restore();
    settle();
    EXPECT_EQ(recorded_level(), std::nullopt);
}

TEST_F(backlight_test, restores_a_backlight_an_earlier_run_left_dark) {
    record_level(65);
    panel_->level = 0;

    light_.recover_from_unclean_exit();
    settle();

    EXPECT_EQ(panel_->levels_set, (std::vector<std::uint8_t>{65}));
    EXPECT_EQ(recorded_level(), std::nullopt);
}

TEST_F(backlight_test, keeps_a_level_raised_since_the_earlier_run) {
    record_level(65);
    panel_->level = 30;

    light_.recover_from_unclean_exit();
    settle();

    EXPECT_TRUE(panel_->levels_set.empty());
    EXPECT_EQ(recorded_level(), std::nullopt);
}

// A closed lid with an external monitor hides the panel; the record waits for a start that sees it.
TEST_F(backlight_test, keeps_the_record_while_the_panel_cannot_be_read) {
    record_level(65);
    panel_->level.reset();

    light_.recover_from_unclean_exit();
    settle();

    EXPECT_TRUE(panel_->levels_set.empty());
    EXPECT_EQ(recorded_level(), 65U);
}

TEST_F(backlight_test, recovery_without_a_record_changes_nothing) {
    panel_->level = 0;

    light_.recover_from_unclean_exit();
    settle();

    EXPECT_TRUE(panel_->levels_set.empty());
}
