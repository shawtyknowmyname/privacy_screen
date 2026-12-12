// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

/// Rules for the list of programs that count as remote sessions. The detector compares the entries
/// with the file names of running executables, so an entry has to be one.
namespace privacy_screen::core::watchlist {

/// `input` as an entry: without the spaces and quotes around it and without a folder, with `.exe`
/// added when it is missing. Empty when nothing is left or the rest cannot be a file name.
[[nodiscard]] std::optional<std::string> entry_for(std::string_view input);

/// Where `name` already is in `entries`, compared the way the detector compares names.
[[nodiscard]] std::optional<std::size_t> position_of(std::span<const std::string> entries,
                                                     std::string_view             name) noexcept;

} // namespace privacy_screen::core::watchlist
