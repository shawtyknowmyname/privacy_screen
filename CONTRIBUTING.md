# Contributing

Thanks for taking an interest in `privacy_screen`. The project is Apache 2.0; contributions are accepted under the same terms (see the Apache 2.0 implicit contribution grant in section 5 of `LICENSE`).

## Code style

Strict `snake_case` for all C++ identifiers: namespaces, classes, structs, functions, methods, variables, enum members, type aliases. Macros use `SCREAMING_SNAKE_CASE`. Template parameters use `CamelCase`.

Header extension: `.hpp`. Source extension: `.cpp`.

Compiler flags are MSVC `/W4 /permissive- /utf-8 /Zc:__cplusplus /EHsc`. `/W4` warnings are errors in CI (CI will land post-1.0).

Format and lint before pushing:

```powershell
$files = Get-ChildItem -Recurse src, tests -Include *.hpp,*.cpp
clang-format -i $files
clang-tidy --fix $files -- -std=c++20
```

## File header

Every `.cpp` and `.hpp` under `src/` and `tests/` starts with:

```cpp
// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname
```

New files inherit the same header; update the year when appropriate.

## Architecture rules

- `core/` must not include any Windows header. Pure, portable C++, fully unit-tested on fakes from `tests/fakes/`.
- `platform/win/` wraps all WinAPI behind an interface defined in a header in the same folder. Alternative implementations plug in without touching `core/`.
- `infra/` contains platform-agnostic infrastructure (currently the config store) that has no WinAPI dependency either.
- `app/` is the composition root. Only this directory wires concrete implementations together.
- Every method on an interface is `noexcept`-friendly in the sense that handlers must not throw; boundary methods that can fail return `bool` or a result enum.

## Comments

A good comment answers *why*. Code already shows *what*.

Prefer no comment unless the reason behind the code is non-obvious:
a hidden invariant, a workaround for a specific OS quirk, a subtle
thread contract, a choice that would otherwise look wrong to a
careful reader.

Keep comments about the code as it is now. Changelog, migration notes
and design rationale live in commit messages and `docs/`, not in source.
Match the surrounding style.

## Tests

- `core/` behaviour change → unit test in `tests/core/`.
- `platform/win/` detector change → either a unit test behind a fake in `tests/fakes/`, or a lift of the pure helper into `src/platform/win/.../detail/` plus a unit test in `tests/platform/`.
- `infra/config/registry_config_store` changes exercise a scratch subkey under `HKCU\Software\privacy_screen_test\...` via the test-only constructor so real user settings are never touched.

Run the suite:

```powershell
cmake --build --preset release
.\build\tests\Release\privacy_screen_tests.exe
```

A clean build + full suite takes under a minute on a modern machine.

## Fakes

Shared gtest fakes live under `tests/fakes/`. Current inhabitants:

- `fake_detector.hpp` - scripted `remote_session_detector`.

Add a new fake when a new interface needs exercising; keep it minimal and header-only so the fake header is a seam, not a mini-library.

## Commits

Conventional commits: `feat:`, `fix:`, `docs:`, `refactor:`, `test:`, `chore:`. Reference issues when relevant.

Commit messages explain the WHY. The code says WHAT. Especially: include the concrete scenario a `fix:` closes, so a future grep for the symptom lands on the commit.

## Pull requests

Before opening a PR:

1. `cmake --build --preset release` is clean, no `/W4` warnings.
2. Tests pass (`privacy_screen_tests.exe`).
3. Comments follow the rules above.
4. SPDX header is present on any new file.

For user-visible behaviour changes, update `CHANGELOG.md` under an `## [Unreleased]` section.
