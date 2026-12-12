# Contributing

Thanks for taking an interest in Privacy Screen. The project is licensed under Apache 2.0, and contributions are accepted under the same terms (section 5 of [`LICENSE`](LICENSE)).

## Building

You need Visual Studio 2022 with the C++ desktop workload, CMake 3.25 or newer, Ninja, and [vcpkg](https://github.com/microsoft/vcpkg) with `VCPKG_ROOT` pointing at it. From a Developer PowerShell for VS 2022:

```powershell
cmake --preset default
cmake --build --preset release
ctest --preset release
```

The `debug` presets work the same way. Dependencies (WIL, GoogleTest) come from `vcpkg.json` and link statically, like the C++ runtime.

## Layout

Dependencies point one way only: `app` uses `platform`, which uses `core`.

- `src/core/` holds the logic that does not depend on Windows, so every part of it can be tested without a desktop session.
  - `domain/`: plain value types such as the session state, settings and the system snapshot.
  - `ports/`: the interfaces the core drives, such as the screen controller, system probe, tray and settings store.
  - `detection/`: the rules that find a remote session in a system snapshot, and when to take one.
  - `session/`, `policy/`: the state machine and the rules that move it.
  - `control/`: `privacy_mode_controller`, which runs the session and brings the ports in line with it.
  - `settings/`: `settings_service`, which owns the settings and applies every change, and the rules for the process watchlist.
  - `presentation/`: the texts of the tray, the notifications and the badge, and the views the tray and the notifier take.
  - `logging/`: the logging interface.
- `src/platform/win/` adapts Win32 to the ports and to what the app needs: overlay, backlight, tray, hotkey, system snapshot, registry, Task Scheduler, settings dialog, background worker, file log, crash dumps.
- `src/app/` is the entry point and the composition root, the only place that wires concrete classes together. Resources such as the icon belong here and are passed down. A dialog template is the exception: it sits next to its dialog in `platform/` and `app/resource.rc` includes it.

The `layering` test checks the includes: `core` may include only `core/` headers and the standard library, and `platform` may not include `app/` headers.

## Code style

- C++23, MSVC only.
- `snake_case` for all identifiers, including types and enum members. Macros use `SCREAMING_SNAKE_CASE`, template parameters `CamelCase`.
- `.hpp` for headers, `.cpp` for sources.
- Formatting follows `.clang-format`, checked in CI with clang-format 19.1.5, the version Visual Studio 2022 ships. Format on save in the IDE, or run `clang-format -i` on the files you changed.
- Warnings are errors (`/W4 /WX`).
- Code that calls Win32 returns `std::expected<T, HRESULT>` when it can fail. Use `last_error_hresult()` and `hresult_text` from `platform/win/common/hresult.hpp`.
- Handles and other OS resources live in WIL types (`wil::unique_handle` and friends), never in raw variables closed by hand.
- Functions called from window procedures, timers and other OS callbacks are `noexcept`: an exception must never unwind through Windows code.
- Code that already reports a failure, through `std::expected`, a return value or an unknown verdict, turns `std::bad_alloc` into that failure. Code that Windows calls back into, such as a dialog procedure or an `EnumWindows` callback, catches it at that boundary. Anywhere else running out of memory ends the process from a `noexcept` function: the crash handler writes a minidump, and the next start turns the laptop backlight back up if the app had turned it down. Do not catch it only to carry on in a state nothing was designed for.

## File header

Every `.cpp`, `.hpp` and `.h` under `src/` and `tests/` starts with:

```cpp
// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname
```

## Comments

- A comment explains why. The code already shows what it does.
- `///` comments go in headers and describe the contract of a declaration: what it guarantees, what the caller must ensure, threading and ownership.
- `//` comments in sources are only for reasons a careful reader could not infer: an OS quirk, a hidden invariant, an ordering that matters.
- Describe the code as it is. History ("used to", "now", "fixed") belongs in commit messages, known limitations in `docs/`.
- Refer to constants by name instead of repeating their values in prose.
- Write full sentences, wrap at 100 columns, and put identifiers in backticks.
- No banner or separator comments, no commented-out code, no TODO without a link to an issue.

## Logging

Log through `core::logging::info`, `warning` and `error` from `core/logging/log.hpp`.

- Log state changes and failures, once per occurrence. Code that retries every tick logs the first failure and the recovery, not each attempt.
- Messages are English, start with a capital letter and have no trailing period. Include the error code: `"Hotkey {} could not be registered ({})"`.
- Do not log window titles, file contents or other user data.

## Tests

- A change in `core/` comes with a unit test in `tests/core/`.
- Platform code gets a test where it can run unattended. Logic worth testing on its own goes into `core/` when it needs no Windows API, or else into a free function a test can call directly, as `logon_task_xml` in `platform/win/startup/task_scheduler.hpp` does. A Windows call that a test cannot make for real, such as one to a taskbar that comes up late, can be passed in, as `tray_ui_impl` takes `Shell_NotifyIconW`.
- Tests that need something a CI runner lacks, such as an interactive session, call `GTEST_SKIP()` with the reason.
- Registry tests hand the class under test a scratch key under `HKCU\Software\privacy_screen_test`, and Task Scheduler tests use task names starting with `privacy_screen_test`, so the real settings and the real autostart task are never touched.

Shared test doubles are header-only and live in `tests/fakes/`: `fake_autostart`, `fake_badge`, `fake_notifier`, `fake_probe`, `fake_screen`, `fake_settings_store`, `fake_tray` and `recording_log_sink` (with `scoped_recording_log`). `tests/support/temp_directory.hpp` gives a test its own folder that is removed afterwards. `tests/support/gui_resources.hpp` reads the process's USER and GDI object counts, for tests that check a window or a paint path does not leak, and `user_object_hog` exhausts the USER quota so a test can check that a failed window creation is retried.

## Commits

- One logical change per commit. A mechanical change, such as reformatting, goes in a commit of its own.
- The subject is a short imperative sentence: "Log state changes and tray, hotkey and blanking failures".
- The body explains why when the reason is not obvious from the change. For a bug fix, describe the scenario it fixes so that a search for the symptom finds the commit.

## Pull requests

Before opening a PR, make sure that:

1. CI passes: formatting, Release and Debug builds, tests.
2. User-visible changes are listed in `CHANGELOG.md` under `[Unreleased]`.
3. New files carry the SPDX header.
4. Comments follow the rules above.
