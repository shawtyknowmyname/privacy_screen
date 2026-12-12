// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/common/unicode.hpp"

#include <gtest/gtest.h>

#include <string>
#include <string_view>

using privacy_screen::win::utf8_to_wide;
using privacy_screen::win::wide_to_utf8;

TEST(unicode, empty_input_gives_empty_output) {
    EXPECT_EQ(utf8_to_wide(""), L"");
    EXPECT_EQ(wide_to_utf8(L""), "");
}

TEST(unicode, converts_ascii_both_ways) {
    EXPECT_EQ(utf8_to_wide("parsecd.exe"), L"parsecd.exe");
    EXPECT_EQ(wide_to_utf8(L"parsecd.exe"), "parsecd.exe");
}

TEST(unicode, converts_cyrillic_both_ways) {
    EXPECT_EQ(utf8_to_wide("Приватный режим"), L"Приватный режим");
    EXPECT_EQ(wide_to_utf8(L"Приватный режим"), "Приватный режим");
}

TEST(unicode, converts_characters_outside_the_bmp_as_surrogate_pairs) {
    const std::wstring wide = utf8_to_wide("\xF0\x9F\x98\x80");
    EXPECT_EQ(wide, L"\xD83D\xDE00");
    EXPECT_EQ(wide_to_utf8(wide), "\xF0\x9F\x98\x80");
}

TEST(unicode, replaces_invalid_utf8_with_the_replacement_character) {
    const std::string invalid{'a', '\xFF', 'b'};
    EXPECT_EQ(utf8_to_wide(invalid), (std::wstring{L'a', L'\xFFFD', L'b'}));
}

TEST(unicode, replaces_an_unpaired_surrogate_with_the_replacement_character) {
    const std::wstring unpaired{L'a', L'\xD800', L'b'};
    EXPECT_EQ(wide_to_utf8(unpaired), (std::string{'a', '\xEF', '\xBF', '\xBD', 'b'}));
}

TEST(unicode, keeps_embedded_nul_characters) {
    constexpr std::string_view utf8{"a\0b", 3};
    const std::wstring         wide = utf8_to_wide(utf8);
    ASSERT_EQ(wide.size(), 3U);
    EXPECT_EQ(wide_to_utf8(wide), utf8);
}
