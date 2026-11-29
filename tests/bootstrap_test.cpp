// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

// Smoke test: verifies the test target builds and runs via CTest.

#include <gtest/gtest.h>

TEST(bootstrap, arithmetic_still_works) {
    EXPECT_EQ(2 + 2, 4);
}
