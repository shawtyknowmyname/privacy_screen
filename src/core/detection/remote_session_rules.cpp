// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/detection/remote_session_rules.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <new>
#include <optional>
#include <string_view>
#include <utility>

namespace privacy_screen::core {

namespace {

using rule = std::optional<detected_session> (*)(const system_snapshot&);

constexpr std::array<std::string_view, 1> anydesk_executables{"anydesk.exe"};
constexpr std::string_view                anydesk_session_class_prefix = "ad_watermark";
constexpr std::string_view                rustdesk_executable          = "rustdesk.exe";
constexpr std::array<std::string_view, 2> teamviewer_executables{"teamviewer.exe",
                                                                 "teamviewer_desktop.exe"};
// Window classes are registered case-sensitively, so the exact spelling keeps out classes of
// plug-ins that differ only in case.
constexpr std::string_view teamviewer_panel_class = "TV_ControlWin";

constexpr char ascii_lower(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

// Windows compares file names without regard to case.
bool same_name(std::string_view a, std::string_view b) noexcept {
    return std::ranges::equal(a, b, {}, ascii_lower, ascii_lower);
}

bool starts_with_ignoring_case(std::string_view text, std::string_view prefix) noexcept {
    return text.size() >= prefix.size() && same_name(text.substr(0, prefix.size()), prefix);
}

bool has_any_name(const process_entry& process, std::span<const std::string_view> names) noexcept {
    return std::ranges::any_of(
        names, [&](std::string_view name) { return same_name(process.name, name); });
}

// A top-level window whose class passes `matches` and whose owner runs one of `executables`.
template <typename class_match>
const window_entry* find_window(const system_snapshot&            snapshot,
                                std::span<const std::string_view> executables,
                                class_match                       matches) noexcept {
    for (const auto& window : snapshot.windows) {
        if (!matches(window.class_name)) {
            continue;
        }
        const auto owner =
            std::ranges::find(snapshot.processes, window.owner_pid, &process_entry::pid);
        if (owner != snapshot.processes.end() && has_any_name(*owner, executables)) {
            return &window;
        }
    }
    return nullptr;
}

std::optional<detected_session> remote_desktop(const system_snapshot& snapshot) {
    if (!snapshot.remote_session) {
        return std::nullopt;
    }
    return detected_session{.tool = remote_tool::remote_desktop};
}

// AnyDesk shows its watermark window only while a session is open, and not while it asks the user
// to accept one. The class name ends in a suffix that changes with every session.
std::optional<detected_session> anydesk(const system_snapshot& snapshot) {
    const auto* window = find_window(snapshot, anydesk_executables, [](std::string_view name) {
        return starts_with_ignoring_case(name, anydesk_session_class_prefix);
    });
    if (window == nullptr) {
        return std::nullopt;
    }
    return detected_session{.tool     = remote_tool::anydesk,
                            .evidence = "window class " + window->class_name};
}

// RustDesk runs the same executable idle, while asking the user and during a session; only the
// number of its processes tells them apart.
std::optional<detected_session> rustdesk(const system_snapshot& snapshot) {
    const auto count = static_cast<std::size_t>(
        std::ranges::count_if(snapshot.processes, [](const process_entry& process) {
            return same_name(process.name, rustdesk_executable);
        }));
    if (count < rustdesk_session_process_count) {
        return std::nullopt;
    }
    return detected_session{.tool     = remote_tool::rustdesk,
                            .evidence = std::format("{} rustdesk.exe processes", count)};
}

// TeamViewer keeps the same processes with or without a session; its control panel window exists
// only during one.
std::optional<detected_session> teamviewer(const system_snapshot& snapshot) {
    const auto* window = find_window(snapshot, teamviewer_executables, [](std::string_view name) {
        return name == teamviewer_panel_class;
    });
    if (window == nullptr) {
        return std::nullopt;
    }
    return detected_session{.tool     = remote_tool::teamviewer,
                            .evidence = "window class " + window->class_name};
}

std::optional<detected_session> watched_process(const system_snapshot&       snapshot,
                                                std::span<const std::string> watched) {
    for (const auto& process : snapshot.processes) {
        const bool is_watched = std::ranges::any_of(watched, [&](const std::string& name) {
            return !name.empty() && same_name(process.name, name);
        });
        if (is_watched) {
            return detected_session{.tool = remote_tool::watched_process, .evidence = process.name};
        }
    }
    return std::nullopt;
}

constexpr std::array<rule, 4> tool_rules{&remote_desktop, &anydesk, &rustdesk, &teamviewer};

detection found(detected_session session) {
    return {.state = detection_state::remote_active, .session = std::move(session)};
}

} // namespace

detection detect_remote_session(const system_snapshot&       snapshot,
                                std::span<const std::string> watched_processes) noexcept {
    try {
        for (const rule tool_rule : tool_rules) {
            if (auto session = tool_rule(snapshot)) {
                return found(std::move(*session));
            }
        }
        if (auto session = watched_process(snapshot, watched_processes)) {
            return found(std::move(*session));
        }
        return {.state = detection_state::no_remote};
    } catch (const std::bad_alloc&) {
        return {};
    }
}

} // namespace privacy_screen::core
