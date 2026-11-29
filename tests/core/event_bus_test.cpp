// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/events/event_bus.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <thread>
#include <vector>

namespace ps = privacy_screen::core;

TEST(event_bus, starts_empty) {
    ps::event_bus bus;
    EXPECT_EQ(bus.size(), 0U);
    EXPECT_FALSE(bus.try_pop().has_value());
}

TEST(event_bus, push_then_pop_returns_same_event) {
    ps::event_bus bus;
    ps::session_event in{ps::session_event_kind::activate_requested, ps::trigger::hotkey};
    bus.push(in);
    EXPECT_EQ(bus.size(), 1U);

    auto out = bus.try_pop();
    ASSERT_TRUE(out.has_value());
    EXPECT_EQ(out->kind, ps::session_event_kind::activate_requested);
    EXPECT_EQ(out->source, ps::trigger::hotkey);
    EXPECT_EQ(bus.size(), 0U);
}

TEST(event_bus, preserves_fifo_order) {
    ps::event_bus bus;
    bus.push({ps::session_event_kind::activate_requested,   ps::trigger::hotkey});
    bus.push({ps::session_event_kind::arming_elapsed,       ps::trigger::timeout});
    bus.push({ps::session_event_kind::deactivate_requested, ps::trigger::tray_menu});

    auto a = bus.try_pop();
    auto b = bus.try_pop();
    auto c = bus.try_pop();
    ASSERT_TRUE(a && b && c);
    EXPECT_EQ(a->kind, ps::session_event_kind::activate_requested);
    EXPECT_EQ(b->kind, ps::session_event_kind::arming_elapsed);
    EXPECT_EQ(c->kind, ps::session_event_kind::deactivate_requested);
}

TEST(event_bus, clear_empties_the_queue) {
    ps::event_bus bus;
    for (int i = 0; i < 10; ++i) {
        bus.push({ps::session_event_kind::activate_requested, ps::trigger::hotkey});
    }
    EXPECT_EQ(bus.size(), 10U);
    bus.clear();
    EXPECT_EQ(bus.size(), 0U);
    EXPECT_FALSE(bus.try_pop().has_value());
}

TEST(event_bus, multiple_producers_do_not_lose_events) {
    constexpr int producers_per_group = 4;
    constexpr int events_per_producer = 500;

    ps::event_bus bus;
    std::vector<std::thread> producers;
    producers.reserve(producers_per_group);
    for (int i = 0; i < producers_per_group; ++i) {
        producers.emplace_back([&bus, events_per_producer]() {
            for (int j = 0; j < events_per_producer; ++j) {
                bus.push({ps::session_event_kind::activate_requested,
                          ps::trigger::auto_remote});
            }
        });
    }
    for (auto& t : producers) {
        t.join();
    }

    const std::size_t expected = static_cast<std::size_t>(producers_per_group)
                                  * static_cast<std::size_t>(events_per_producer);
    EXPECT_EQ(bus.size(), expected);

    std::size_t popped = 0;
    while (bus.try_pop().has_value()) {
        ++popped;
    }
    EXPECT_EQ(popped, expected);
}
