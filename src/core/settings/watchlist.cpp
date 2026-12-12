// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/settings/watchlist.hpp"

#include "core/domain/ascii_case.hpp"

#include <algorithm>

namespace privacy_screen::core::watchlist {

namespace {

constexpr std::string_view executable_suffix = ".exe";

// Characters Windows does not allow in a file name, apart from the folder separators.
constexpr std::string_view reserved_characters = "<>:\"|?*";

std::string_view trimmed(std::string_view text) noexcept {
    const auto is_blank = [](char c) {
        return c == ' ' || c == '\t';
    };
    while (!text.empty() && is_blank(text.front())) {
        text.remove_prefix(1);
    }
    while (!text.empty() && is_blank(text.back())) {
        text.remove_suffix(1);
    }
    return text;
}

// "Copy as path" in Explorer puts the path in quotes.
std::string_view without_quotes(std::string_view text) noexcept {
    if (text.size() >= 2 && text.front() == '"' && text.back() == '"') {
        return trimmed(text.substr(1, text.size() - 2));
    }
    return text;
}

std::string_view file_name(std::string_view path) noexcept {
    const auto separator = path.find_last_of("\\/");
    return separator == std::string_view::npos ? path : path.substr(separator + 1);
}

// Windows drops a trailing dot from a file name, so no executable has one.
bool can_be_file_name(std::string_view name) noexcept {
    return !name.empty() && name.back() != '.' && std::ranges::none_of(name, [](char c) {
        return static_cast<unsigned char>(c) < 0x20 || reserved_characters.contains(c);
    });
}

bool ends_with_ignoring_case(std::string_view text, std::string_view suffix) noexcept {
    return text.size() >= suffix.size()
           && equal_ignoring_ascii_case(text.substr(text.size() - suffix.size()), suffix);
}

} // namespace

std::optional<std::string> entry_for(std::string_view input) {
    const auto name = file_name(without_quotes(trimmed(input)));
    if (!can_be_file_name(name)) {
        return std::nullopt;
    }
    std::string entry(name);
    if (!ends_with_ignoring_case(entry, executable_suffix)) {
        entry += executable_suffix;
    }
    return entry;
}

std::optional<std::size_t> position_of(std::span<const std::string> entries,
                                       std::string_view             name) noexcept {
    const auto found = std::ranges::find_if(entries, [name](const std::string& entry) {
        return equal_ignoring_ascii_case(entry, name);
    });
    if (found == entries.end()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(found - entries.begin());
}

} // namespace privacy_screen::core::watchlist
