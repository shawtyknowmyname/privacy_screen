// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/display/backlight.hpp"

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

class backlight_test : public testing::Test {
protected:
    backlight_test()
        : worker_(std::move(*background_worker::start({}))),
          light_(*worker_, std::make_unique<fake_panel>(panel_)) {}

    void settle() {
        ASSERT_TRUE(worker_->wait_idle(5s));
    }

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
