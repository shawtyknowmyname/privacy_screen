# Install

This document walks through getting `privacy_screen` onto the host machine (the one that will be operated remotely). Two options: download the prebuilt binary from the Releases page, or build from source.

## Option 1: Download the binary

The quickest path. Each tagged release on GitHub ships a prebuilt `privacy_screen.exe` and a `.sha256` checksum, along with `privacy_screen.pdb`, the debug symbols that turn a crash dump into readable stack traces, and `THIRD_PARTY_NOTICES.md`. Neither is needed to run the app.

1. Open [Releases](https://github.com/shawtyknowmyname/privacy_screen/releases) and pick the latest tag.
2. Download `privacy_screen.exe` and `privacy_screen.exe.sha256` into the same folder.
3. Verify the checksum from a PowerShell prompt in that folder:

   ```powershell
   Get-FileHash -Algorithm SHA256 privacy_screen.exe
   Get-Content .\privacy_screen.exe.sha256
   ```

   The two hashes must match. If they do not, do not run the binary.

4. Copy the exe to its final location on the host:
   * `%LOCALAPPDATA%\privacy_screen\privacy_screen.exe` for per-user install (no admin needed to place it there).
   * `C:\Program Files\privacy_screen\privacy_screen.exe` for per-machine install (admin needed to place it there).

Nothing else needs to live next to the exe. The icon is embedded; there are no runtime data files.

### First launch

Double-click the exe on the host.

Windows SmartScreen will show *"Windows protected your PC"* on the first run of any unsigned binary. Click **More info**, then **Run anyway**. One time per machine per binary.

A UAC prompt follows (the manifest requests `requireAdministrator` so the overlay can take the UIAccess z-order band that puts it above Alt+Tab, Win+Tab and the Start Menu). Approve it. The tray icon appears in a second or two.

### Autostart (optional)

Right-click the tray icon, then **Start with Windows**, or tick it in **Settings**.

That registers a Task Scheduler task, `Privacy Screen`, which runs the exe at sign-in for the current user with highest privileges. The task carries its own elevation, so Windows starts it without a UAC prompt. It has no battery conditions and no time limit, so a laptop running on battery starts it and keeps it running.

Versions before 1.1.0 named the task `PrivacyScreen_Autostart`. The first start of 1.1.0 renames it.

## Option 2: Build from source

Use this path if you want to audit the code you run, or if you are on a build whose release asset you do not want to trust.

### Prerequisites

You can build on the host or on any other Windows machine with the toolchain and copy the resulting exe over.

* **Windows 10 20H2 or newer, or Windows 11.** `WDA_EXCLUDEFROMCAPTURE` requires build 2004+; earlier builds will not work.
* **Visual Studio 2022** with the *Desktop development with C++* workload.
  * MSVC v14.44 or newer.
  * Windows 10/11 SDK 10.0.22000 or newer.
* **CMake 3.25+.** The VS installer bundles a compatible copy under `Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`.
* **Ninja.** Also bundled with the VS CMake component.
* **vcpkg.** Clone from <https://github.com/microsoft/vcpkg>, run `bootstrap-vcpkg.bat`, set `VCPKG_ROOT` to the clone path.
* **Administrator rights on the host** at run time.

### Build

From a Developer Command Prompt or a shell with the MSVC environment loaded:

```powershell
$env:VCPKG_ROOT = "C:\path\to\vcpkg"
git clone https://github.com/shawtyknowmyname/privacy_screen.git
cd privacy_screen
cmake --preset default
cmake --build --preset release
```

The CMake preset uses Ninja Multi-Config with the vcpkg toolchain. `release` is the default production build target.

Output:

* `build\src\Release\privacy_screen.exe` is the application.
* `build\tests\Release\privacy_screen_tests.exe` is the unit-test suite.

Run the unit tests against the Release build you just produced:

```powershell
ctest --preset release
```

For a Debug build, run `cmake --build --preset debug` first, then `ctest --preset debug`.

A clean build pulls `gtest` through vcpkg and typically takes 1-3 minutes.

### Install the built binary

Same as [First launch](#first-launch) above: copy the exe to its final location, double-click, approve UAC, done.

## Portable use

The binary itself is portable. Nothing is written outside `HKCU\Software\privacy_screen` (settings), `%LOCALAPPDATA%\privacy_screen\logs` (the log and any crash dumps) and, optionally, the `Privacy Screen` scheduled task (autostart). To move the install, move the exe and start it from the new location: with the old file gone, that start points the task at the new path. A copy started while the old exe is still in place leaves the task alone until **Start with Windows** is turned on from it.

## Troubleshooting

See [`troubleshooting.md`](troubleshooting.md).
