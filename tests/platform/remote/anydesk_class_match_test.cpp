// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "platform/win/remote/detail/anydesk_class_match.hpp"

#include <gtest/gtest.h>

using privacy_screen::win::remote::detail::is_anydesk_session_class;

TEST(anydesk_class_match, matches_bare_watermark) {
    EXPECT_TRUE(is_anydesk_session_class(L"ad_watermark"));
}

TEST(anydesk_class_match, matches_watermark_with_hash_suffix) {
    EXPECT_TRUE(is_anydesk_session_class(L"ad_watermark#48"));
    EXPECT_TRUE(is_anydesk_session_class(L"ad_watermark#49"));
    EXPECT_TRUE(is_anydesk_session_class(L"ad_watermark#1234"));
}

TEST(anydesk_class_match, is_case_insensitive) {
    EXPECT_TRUE(is_anydesk_session_class(L"AD_WATERMARK"));
    EXPECT_TRUE(is_anydesk_session_class(L"Ad_Watermark#9"));
    EXPECT_TRUE(is_anydesk_session_class(L"aD_wAtErMaRk"));
}

TEST(anydesk_class_match, rejects_prompt_helper_windows) {
    // Regression: "ad_win#3" is present during the Accept prompt and must
    // not trigger the detector.
    EXPECT_FALSE(is_anydesk_session_class(L"ad_win#3"));
    EXPECT_FALSE(is_anydesk_session_class(L"ad_win#2"));
    EXPECT_FALSE(is_anydesk_session_class(L"ad_win"));
}

TEST(anydesk_class_match, rejects_unrelated_classes) {
    EXPECT_FALSE(is_anydesk_session_class(L""));
    EXPECT_FALSE(is_anydesk_session_class(L"Chrome_WidgetWin_1"));
    EXPECT_FALSE(is_anydesk_session_class(L"Notepad"));
    EXPECT_FALSE(is_anydesk_session_class(L"ad"));
    EXPECT_FALSE(is_anydesk_session_class(L"ad_watermar"));
}

TEST(anydesk_class_match, rejects_partial_prefix_with_other_content_before) {
    EXPECT_FALSE(is_anydesk_session_class(L"xad_watermark"));
    EXPECT_FALSE(is_anydesk_session_class(L" ad_watermark"));
}
