// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/remote/composite_detector.hpp"

#include "fakes/fake_detector.hpp"

#include <gtest/gtest.h>

namespace remote = privacy_screen::win::remote;
using state      = remote::remote_session_detector::state;
using fake       = privacy_screen::tests::fakes::fake_detector;

TEST(composite_detector, empty_composite_reports_no_remote) {
    remote::composite_detector c;
    EXPECT_EQ(c.poll(), state::no_remote);
    EXPECT_TRUE(c.last_evidence().empty());
}

TEST(composite_detector, first_remote_active_wins_and_short_circuits) {
    fake a;
    a.next_state = state::no_remote;
    fake b;
    b.next_state    = state::remote_active;
    b.next_evidence = "B says remote";
    fake c;
    c.next_state    = state::remote_active;
    c.next_evidence = "C says remote";

    remote::composite_detector comp;
    comp.add(&a);
    comp.add(&b);
    comp.add(&c);

    EXPECT_EQ(comp.poll(), state::remote_active);
    EXPECT_EQ(comp.last_evidence(), "B says remote");
    EXPECT_EQ(a.poll_count, 1);
    EXPECT_EQ(b.poll_count, 1);
    EXPECT_EQ(c.poll_count, 0);
}

TEST(composite_detector, all_no_remote_reports_no_remote) {
    fake a;
    a.next_state = state::no_remote;
    fake b;
    b.next_state = state::no_remote;

    remote::composite_detector comp;
    comp.add(&a);
    comp.add(&b);

    EXPECT_EQ(comp.poll(), state::no_remote);
    EXPECT_TRUE(comp.last_evidence().empty());
}

TEST(composite_detector, any_unknown_promotes_overall_result_to_unknown) {
    fake a;
    a.next_state = state::no_remote;
    fake b;
    b.next_state = state::unknown;
    fake c;
    c.next_state = state::no_remote;

    remote::composite_detector comp;
    comp.add(&a);
    comp.add(&b);
    comp.add(&c);

    EXPECT_EQ(comp.poll(), state::unknown);
    EXPECT_TRUE(comp.last_evidence().empty());
}

TEST(composite_detector, remote_active_overrides_earlier_unknown) {
    fake a;
    a.next_state = state::unknown;
    fake b;
    b.next_state    = state::remote_active;
    b.next_evidence = "B hit";

    remote::composite_detector comp;
    comp.add(&a);
    comp.add(&b);

    EXPECT_EQ(comp.poll(), state::remote_active);
    EXPECT_EQ(comp.last_evidence(), "B hit");
}

TEST(composite_detector, null_inner_is_ignored) {
    fake a;
    a.next_state    = state::remote_active;
    a.next_evidence = "A hit";

    remote::composite_detector comp;
    comp.add(nullptr);
    comp.add(&a);
    comp.add(nullptr);

    EXPECT_EQ(comp.poll(), state::remote_active);
    EXPECT_EQ(comp.last_evidence(), "A hit");
}

TEST(composite_detector, evidence_cleared_on_switch_from_remote_to_no_remote) {
    fake                       a;
    remote::composite_detector comp;
    comp.add(&a);

    a.next_state    = state::remote_active;
    a.next_evidence = "a";
    EXPECT_EQ(comp.poll(), state::remote_active);
    EXPECT_EQ(comp.last_evidence(), "a");

    a.next_state = state::no_remote;
    a.next_evidence.clear();
    EXPECT_EQ(comp.poll(), state::no_remote);
    EXPECT_TRUE(comp.last_evidence().empty());
}
