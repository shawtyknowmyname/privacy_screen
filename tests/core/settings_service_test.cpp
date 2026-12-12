// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/settings/settings_service.hpp"

#include "core/presentation/presenter.hpp"
#include "fakes/fake_autostart.hpp"
#include "fakes/fake_notifier.hpp"
#include "fakes/fake_settings_store.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <vector>

namespace {

namespace ps    = privacy_screen::core;
namespace fakes = privacy_screen::tests::fakes;

using ps::operation_mode;
using ps::presentation::notice;
using ps::presentation::notification_for;

std::vector<ps::notification> told(std::initializer_list<notice> notices) {
    std::vector<ps::notification> result;
    for (const notice what : notices) {
        result.push_back(notification_for(what));
    }
    return result;
}

class settings_service_test : public testing::Test {
protected:
    ps::settings_service& service() {
        if (!service_) {
            service_.emplace(
                ps::settings_service::dependencies{
                    .store = store_, .autostart = autostart_, .notifier = notifier_},
                [this](const ps::settings& updated) noexcept { applied_.push_back(updated); });
        }
        return *service_;
    }

    [[nodiscard]] std::optional<bool> next_request() const {
        if (autostart_.pending.empty()) {
            return std::nullopt;
        }
        return autostart_.pending.front().enable;
    }

    fakes::fake_settings_store          store_;
    fakes::fake_autostart               autostart_;
    fakes::fake_notifier                notifier_;
    std::vector<ps::settings>           applied_;
    std::optional<ps::settings_service> service_;
};

} // namespace

TEST_F(settings_service_test, starts_with_the_saved_settings) {
    store_.saved.mode = operation_mode::manual;

    EXPECT_EQ(service().current().mode, operation_mode::manual);
    EXPECT_TRUE(applied_.empty());
}

TEST_F(settings_service_test, start_with_windows_reads_off_until_the_port_answers) {
    service().refresh_start_with_windows();
    EXPECT_FALSE(service().current().startup.start_with_windows);

    autostart_.answer(true);

    EXPECT_TRUE(service().current().startup.start_with_windows);
    ASSERT_EQ(applied_.size(), 1U);
    EXPECT_TRUE(applied_.back().startup.start_with_windows);
    // The task is the record; the store and the user have nothing to learn from the answer.
    EXPECT_EQ(store_.saves, 0);
    EXPECT_TRUE(notifier_.shown.empty());
}

TEST_F(settings_service_test, an_unknown_answer_changes_nothing) {
    service().refresh_start_with_windows();

    autostart_.answer(std::nullopt);

    EXPECT_FALSE(service().current().startup.start_with_windows);
    EXPECT_TRUE(applied_.empty());
}

TEST_F(settings_service_test, turning_auto_detect_on_saves_applies_and_announces_it) {
    store_.saved.mode = operation_mode::manual;

    service().toggle_auto_detect();

    EXPECT_EQ(service().current().mode, operation_mode::auto_remote);
    EXPECT_EQ(store_.saved.mode, operation_mode::auto_remote);
    ASSERT_EQ(applied_.size(), 1U);
    EXPECT_EQ(applied_.back().mode, operation_mode::auto_remote);
    EXPECT_EQ(notifier_.shown, told({notice::auto_detect_on}));
}

TEST_F(settings_service_test, turning_auto_detect_off_leaves_manual_mode) {
    service().toggle_auto_detect();

    EXPECT_EQ(service().current().mode, operation_mode::manual);
    EXPECT_EQ(notifier_.shown, told({notice::auto_detect_off}));
}

TEST_F(settings_service_test, auto_detect_replaces_always_on) {
    store_.saved.mode = operation_mode::always_on;

    service().toggle_auto_detect();

    EXPECT_EQ(service().current().mode, operation_mode::auto_remote);
    EXPECT_EQ(notifier_.shown, told({notice::auto_detect_on}));
}

TEST_F(settings_service_test, toggling_the_badge_is_saved_without_a_notification) {
    service().toggle_status_badge();

    EXPECT_FALSE(service().current().indicator.enabled);
    EXPECT_FALSE(store_.saved.indicator.enabled);
    EXPECT_TRUE(notifier_.shown.empty());
}

TEST_F(settings_service_test, a_change_that_cannot_be_saved_still_applies) {
    store_.refuse_saves = true;

    service().toggle_status_badge();

    EXPECT_FALSE(service().current().indicator.enabled);
    ASSERT_EQ(applied_.size(), 1U);
    EXPECT_FALSE(applied_.back().indicator.enabled);
    EXPECT_EQ(notifier_.shown, told({notice::setting_not_saved}));
}

TEST_F(settings_service_test, start_with_windows_changes_once_the_task_has) {
    service().toggle_start_with_windows();
    EXPECT_EQ(next_request(), true);
    EXPECT_FALSE(service().current().startup.start_with_windows);

    autostart_.answer(true);

    EXPECT_TRUE(service().current().startup.start_with_windows);
    EXPECT_EQ(notifier_.shown, told({notice::start_with_windows_on}));
    EXPECT_EQ(store_.saves, 0);
}

TEST_F(settings_service_test, ignores_a_second_toggle_while_the_first_is_under_way) {
    service().toggle_start_with_windows();
    service().toggle_start_with_windows();

    EXPECT_EQ(autostart_.pending.size(), 1U);
}

TEST_F(settings_service_test, toggles_back_once_the_task_has_changed) {
    service().toggle_start_with_windows();
    autostart_.answer(true);

    service().toggle_start_with_windows();

    EXPECT_EQ(next_request(), false);
}

TEST_F(settings_service_test, a_failed_change_is_reported_and_can_be_tried_again) {
    service().toggle_start_with_windows();
    autostart_.answer(std::nullopt);

    EXPECT_FALSE(service().current().startup.start_with_windows);
    EXPECT_EQ(notifier_.shown, told({notice::start_with_windows_failed}));

    service().toggle_start_with_windows();
    EXPECT_EQ(next_request(), true);
}

TEST_F(settings_service_test, a_request_that_cannot_be_made_is_reported_at_once) {
    autostart_.refuse_requests = true;

    service().toggle_start_with_windows();
    service().toggle_start_with_windows();

    EXPECT_EQ(notifier_.shown,
              told({notice::start_with_windows_failed, notice::start_with_windows_failed}));
}

// The dialog shows a snapshot; a tray toggle made while it is open must survive its OK.
TEST_F(settings_service_test, the_dialog_applies_only_what_changed_in_it) {
    const auto shown = service().current();
    service().toggle_status_badge();
    auto edited                          = shown;
    edited.auto_detect.activate_delay_ms = 3000;

    service().apply_from_dialog(shown, edited);

    EXPECT_EQ(service().current().auto_detect.activate_delay_ms, 3000U);
    EXPECT_FALSE(service().current().indicator.enabled);
    EXPECT_EQ(store_.saved, service().current());
    EXPECT_EQ(notifier_.shown, told({notice::settings_saved}));
}

TEST_F(settings_service_test, the_dialog_reports_settings_it_could_not_save) {
    store_.refuse_saves = true;
    const auto shown    = service().current();
    auto       edited   = shown;
    edited.mode         = operation_mode::always_on;

    service().apply_from_dialog(shown, edited);

    EXPECT_EQ(service().current().mode, operation_mode::always_on);
    EXPECT_EQ(notifier_.shown, told({notice::settings_not_saved}));
}

TEST_F(settings_service_test, the_dialog_changes_start_with_windows_through_the_task) {
    const auto shown                  = service().current();
    auto       edited                 = shown;
    edited.startup.start_with_windows = true;

    service().apply_from_dialog(shown, edited);
    EXPECT_EQ(next_request(), true);
    autostart_.answer(true);

    EXPECT_TRUE(service().current().startup.start_with_windows);
    EXPECT_EQ(notifier_.shown, told({notice::settings_saved}));
}

TEST_F(settings_service_test, the_dialog_reports_a_task_that_could_not_change) {
    const auto shown                  = service().current();
    auto       edited                 = shown;
    edited.startup.start_with_windows = true;

    service().apply_from_dialog(shown, edited);
    autostart_.answer(std::nullopt);

    EXPECT_FALSE(service().current().startup.start_with_windows);
    EXPECT_EQ(notifier_.shown, told({notice::settings_saved, notice::start_with_windows_failed}));
}

TEST_F(settings_service_test, the_dialog_keeps_an_answer_that_arrived_while_it_was_open) {
    service().refresh_start_with_windows();
    const auto shown = service().current();
    autostart_.answer(true);
    auto edited                            = shown;
    edited.auto_detect.deactivate_delay_ms = 5000;

    service().apply_from_dialog(shown, edited);

    EXPECT_TRUE(service().current().startup.start_with_windows);
    EXPECT_TRUE(autostart_.pending.empty());
}
