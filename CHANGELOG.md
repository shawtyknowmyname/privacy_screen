# Changelog

All notable changes to `privacy_screen` are documented here.

The format is loosely based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Semantic versioning: 1.0.0 is the first public release.

## [1.1.0] - 2026-12-12

Minor release.

### Added

- A log in `%LOCALAPPDATA%\privacy_screen\logs`: startup details, privacy mode changes with their trigger, and failures of the tray icon, the hotkey and blanking. It keeps one previous file and stays around 2 MB. See [troubleshooting](docs/troubleshooting.md#log-file).
- A crash writes a minidump next to the log, covering unhandled exceptions and C++ runtime aborts on any thread.
- Releases include `privacy_screen.pdb`, the debug symbols that turn such a dump into readable stack traces.
- `THIRD_PARTY_NOTICES.md` with the licenses of third-party code compiled into the exe. Releases attach it next to the binary.
- The log also records session lock and unlock, local and remote connections, sleep and resume, sign-out and display changes.
- If the app crashes or is ended from Task Manager while it has the laptop backlight turned down, its next start turns the backlight back up to where it was, unless it has been turned up since.
- **Start with Windows** in the Settings window.

### Changed

- The app shows up as "Privacy Screen" in Task Manager, notification headers and file properties instead of a full one-line description. Dialog and message box titles use the same name.
- The status badge reads "PRIVACY MODE ON".
- The exe links the C++ runtime statically and no longer needs the Visual C++ Redistributable on the host.
- The tray menu's "Activate now" became "Turn privacy mode on" or "Turn privacy mode off", whichever applies. The tooltip and the notifications speak of privacy mode being on or off and name the detected tool, as in "Privacy mode on (AnyDesk session)".
- The hotkey and the tray menu take effect at once instead of on the next tick.
- The status badge shows only while the display really is blank, and follows a change of resolution.
- With privacy mode on, the laptop backlight is restored before sleep and dimmed again after resume and after unlocking, while the overlay stays up.
- Auto-detect looks at the system every half second and only in auto-detect mode. Manual and always-on modes no longer spend CPU on it, and a remote session turns privacy mode on up to half a second sooner.
- The tooltip and the notifications name the detected tool without technical detail, as in "RustDesk session" instead of "RustDesk session active (3 rustdesk.exe)". The log keeps the process count or window class.
- The Settings window is laid out around when privacy mode turns on: automatically during remote sessions, only with `Ctrl + Alt + B` or the tray menu, or always. The delays and the list of extra programs belong to automatic mode and are greyed out in the other two. The arming and disarming times left the window; they are still read from the registry.
- The Settings window opens on the monitor with the mouse pointer, stays off the taskbar and out of Alt+Tab, and comes to the front when it is opened again. Enter adds a typed program and Delete removes the selected one. A delay out of range or a name that cannot be a program is pointed out on the field.
- OK in the Settings window applies only what was changed there, so an option switched in the tray menu while the window was open stays as it was switched.
- The Settings window and the message boxes use the current Windows controls instead of the Windows 95 look.
- The autostart task is named "Privacy Screen". The first start of this version renames the `PrivacyScreen_Autostart` task of an earlier version.
- **Start with Windows** shows as on only when the task starts the exe that is running, and is no longer kept in the registry. A start points the task at the running exe only when the file the task starts is gone, so a moved install keeps starting with Windows while a second copy, run once from elsewhere, leaves the task alone until the option is turned on there. 1.0.4 pointed the task at whichever copy started last.
- Turning the backlight down and up and changing **Start with Windows** no longer hold up the tray, the hotkey and the overlay while a slow display driver or Task Scheduler answers.

### Fixed

- The tray icon did not come back after Explorer restarted. The app runs elevated, so Windows dropped Explorer's `TaskbarCreated` broadcast before it reached the app. Had it arrived, the icon would have been added back without its image and menu, because the re-add reused the flags of the last tooltip update.
- Signing out or shutting down with privacy mode on left the laptop backlight at zero after the session ended. Windows ends the process right after `WM_ENDSESSION` without the usual window teardown, so the brightness was never restored. The app now restores the display and removes its tray icon when the session ends, and exits on its own when Restart Manager closes it for an update.
- Holding `Ctrl + Alt + B` turned privacy mode on and off repeatedly until the keys were released.
- A right-click on the tray icon could open the menu twice, and a menu opened again could close as soon as it appeared.
- The tooltip said privacy mode was active while blanking the display had failed.
- The "Show status indicator" option was ignored at startup, and turning it off or on from the tray was not saved.
- Changing any setting during an auto-detected remote session, such as the status indicator, left privacy mode on after the session ended. Doing so after turning always-on privacy mode off turned it back on.
- Switching auto-detect off also turned off privacy mode the user had turned on with the hotkey or the tray menu.
- Switching to always-on while privacy mode was on, then turning it off, turned it straight back on.
- Switching from always-on to automatic mode during a remote session uncovered the local display for about two seconds, until auto-detect turned privacy mode on again. Automatic mode now keeps privacy mode on and turns it off once it sees no remote session.
- When the tray icon could not be added at startup, for example because the taskbar was not up yet at sign-in, the app exited without a word. It now runs on, adds the icon as soon as it can and then shows the last notification raised in the meantime.
- When another app owned `Ctrl + Alt + B`, a message box held up startup, so auto-detect did not run until it was dismissed, and the hotkey never started working without a restart. A notification replaces the message box, and the app takes the hotkey once it is free.
- A status badge that could not be created never appeared, and one that was shown stayed put after a change of resolution.
- A failure to exclude the overlay from screen capture went unnoticed. It is now logged.
- Hovering over the tray icon showed no tooltip, so the state and the detected tool could not be read there. Version 4 notification icons hide the standard tooltip unless every update asks for it.
- The Settings window was clipped at 150% scaling and above. It is now built from a dialog template, which Windows scales to the DPI of each monitor.
- A program added to the list of extra programs without `.exe`, or with its folder or in quotes, never matched a running program. Such a name is now reduced to the exe name as it is added, and one that cannot be a file name is refused.
- When privacy mode turned on, the status badge showed on the local display for a moment before the overlay covered it. It is now placed under the overlay from the start.
- Privacy mode turned off while it was still turning on, before the display was covered, announced that the display was visible again.
- A delay of more than 300 seconds edited into the registry was used as it was, so a mistyped arming or disarming time could leave privacy mode turning on or off for days. Such a value now falls back to its default.

### Security

- The exe is built with Control Flow Guard and CET shadow stack compatibility, and loads the system DLLs it imports from System32 only, so a DLL planted next to it cannot run with its elevated rights.

## [1.0.4] - 2026-12-12

Patch release.

### Fixed

- With **Start with Windows** on, Task Scheduler ended the app after three days of running, ended it when a laptop switched to battery power, did not start it at sign-in on battery power, and ran it at below-normal priority. `schtasks` registered the task with the scheduler's defaults, which suit maintenance jobs. The task now sets none of those limits, and the next start of the app re-registers a task created by an earlier version; Task Scheduler applies the new settings to a copy it has already started.
- The autostart task fired at any user's sign-in rather than only at the sign-in of the user who turned the option on. It is now limited to that user.
- A moved exe kept autostart pointing at the old path until the option was toggled off and on. Every start now points an existing task at the running exe.

### Changed

- The task is registered through the Task Scheduler API rather than `schtasks.exe`, with the definition passed in memory, so no file that a non-elevated process could swap is involved in creating a task that runs with highest privileges.

### Added

- Tests for the task definition, and a test that registers, replaces and deletes a task, then reads back what Task Scheduler stored. It needs an elevated process and is skipped otherwise.

## [1.0.3] - 2026-12-12

Patch release.

### Fixed

- After about 17 minutes of privacy mode in total, the tray menu stopped opening and the status badge disappeared. The overlay called `SetWindowBand` on every tick; outside the shell that call fails with `ERROR_ACCESS_DENIED` and leaks one USER object each time, so the process ran into the 10,000-object quota. The call is gone: the UIAccess token alone already places the overlay above Alt+Tab, Task View and the Start menu.
- If the overlay window could not be created, privacy mode still went active and the toast said "Local display is blanked" while the screen stayed visible. Now the toast says blanking failed, the overlay retries on every tick, and the usual active toast follows once the display is actually blank.
- Capture exclusion was never re-armed after a DWM restart. The lookup of the session's `dwm.exe` relied on `ProcessIdToSessionId`, which is denied on that process even when elevated, so it always came back empty. It now uses `WTSEnumerateProcessesExW`.
- README, install and troubleshooting docs still described the `HKCU\...\Run` autostart from 1.0.1, including an uninstall step that no longer removed anything. They now describe the `PrivacyScreen_Autostart` scheduled task.

### Added

- Tests: USER object count across overlay refreshes and blank/restore cycles, overlay recovery after the USER object quota is exhausted, session toasts on blank failure and recovery, and the DWM PID lookup.

## [1.0.2] - 2026-11-30

Patch release.

### Fixed

- "Start with Windows" didn't actually survive a reboot. `HKCU\...\Run` combined with the `requireAdministrator` manifest gets silently refused by UAC on some configurations, stripped by AV, or blocked under Startup Approved. Autostart now runs through a Scheduled Task registered under the current user with `/rl HIGHEST`, which carries its own elevation and starts silently.

### Changed

- Default `deactivate_delay_ms` lowered from 3000 to 1500 ms (matches `activate_delay_ms`). The composite detector already returns `state::unknown` on transient failures, which covers the flap case the extra buffer was defending against.

### Added

- Smoke tests for the RDP session detector added in 1.0.1 (wiring regressions only; the underlying `SM_REMOTESESSION` value is Windows's responsibility).

## [1.0.1] - 2026-11-29

Patch release. Four fixes raised in an external code review of the 1.0.0 drop.

### Fixed

- A failed registry write would still show the user "Settings updated". `save()` only verified that each subkey could be created; the actual `RegSetValueExW` return was dropped. The writers now return `LSTATUS` and `save()` reports the first non-success.
- `MultiByteToWideChar`, `WideCharToMultiByte` and `GetWindowThreadProcessId` were called without checking their return values. Nothing broke on valid input, but a bad UTF-8 string or a window that died between `EnumWindows` and the callback would quietly produce garbage. Returns are checked now; the callers return empty / skip the window on failure.

### Added

- Native RDP session detector via `GetSystemMetrics(SM_REMOTESESSION)`. An `mstsc` or Remote Assistance session previously fell through all three app-specific detectors and the generic process watchlist and did not raise the overlay. Now it does.

### Changed

- Dropped `std::atomic` from `overlay_blackout_controller::blanked_`. Nothing touches it off the main thread; the atomic was leftover defensive noise.

## [1.0.0] - 2026-11-29

First public release. Apache 2.0.

### Blackout

- Overlay-based local blackout: fullscreen top-most window with `WDA_EXCLUDEFROMCAPTURE`, `WS_EX_TRANSPARENT` click-through, `WS_EX_TOOLWINDOW`, spanning the virtual screen. Locally black; remote capture sees the real desktop.
- Optional WMI brightness dimming on laptops with a Windows-controlled integrated panel.
- UIAccess bootstrap via a Winlogon token borrow so the overlay covers Alt+Tab, Win+Tab and the Start Menu.
- DWM-restart handling: the overlay re-arms `WDA_EXCLUDEFROMCAPTURE` on the next tick after a `dwm.exe` restart.

### Detection

- Dedicated detectors for the three tools whose always-on helper process would otherwise false-positive:
  - **AnyDesk** - matches the `ad_watermark#NN` window class, which appears only after Accept.
  - **RustDesk** - counts `rustdesk.exe` processes in the caller's Windows session; the active-session threshold (3) separates the live session from the Accept prompt (2) and idle (1).
  - **TeamViewer** - matches the `TV_ControlWin` floating session panel.
- Generic process watchlist covering Chrome Remote Desktop (`remoting_desktop.exe`), Parsec (`parsecd.exe`), MeshCentral (`MeshAgent.exe`) and VNC (`winvnc.exe`).
- All four detectors filter by Windows session via `ProcessIdToSessionId`, so another logged-in user's remote tool cannot trigger the overlay on fast-user-switching or RDP hosts.
- Transient `CreateToolhelp32Snapshot` / `EnumWindows` failures return `state::unknown` rather than `state::no_remote`, so a one-tick OS hiccup does not tear down an active overlay.
- Composite detector short-circuits on the first `remote_active` and carries its evidence to the tray tooltip.

### Policy and state

- `blackout_policy` with three modes: `Manual`, `Auto-detect remote sessions` (default), `Always on`.
- Debounced auto-mode: configurable activate / deactivate delays (defaults 1500 / 3000 ms). Manual activations are respected - policy never auto-deactivates something the user raised.
- Policy keeps ownership across a brief manual off/on during a live auto session, and releases ownership on an arming-cancel.
- Always-on mode is one-shot per settings period so a manual deactivate is respected.
- Four-state machine (`idle` → `arming` → `active` → `disarming` → `idle`) with a `disarming → active` short-circuit for user change-of-mind, and a panic event that drops straight to `idle` from any state with a synchronous display restore.

### Tray, hotkey, notifier, status indicator

- Tray icon with context menu: Activate now, Auto-detect toggle, Show status indicator, Start with Windows, Settings, About, Exit.
- `TaskbarCreated` listener re-installs the tray icon after an Explorer restart.
- Global hotkey `Ctrl + Alt + B` (hardcoded in 1.0.0) toggles the overlay.
- Toast notifications on `active`, `idle-after-active`, settings-updated, and hotkey-conflict events. `arming` / `disarming` transitions are deliberately silent to keep toggle spam out of the notification center.
- Status indicator overlay: watermark badge at the top-center of the primary monitor ("PRIVACY SCREEN ACTIVE" + green dot). Not capture-excluded, so the remote operator sees it; invisible to the local user under the main overlay.

### Settings

- `registry_config_store` persists under `HKCU\Software\privacy_screen`. Read path never creates subkeys, so first launch leaves no footprint until the user saves. Write path is fallible - save failures surface as a toast instead of silent revert on a GPO/AV-locked registry. Enum values are range-checked so a malformed `regedit` write cannot land in an unknown branch.
- Modal Settings dialog (Mode radio, four delay edits, status-indicator checkbox).
- `Start with Windows` toggle writes `HKCU\...\Run\privacy_screen` with the absolute exe path. `is_enabled` verifies the stored path matches the current exe, so a moved or renamed binary shows as "off" instead of silently launching a stale copy.
- Single-instance guard via `Local\privacy_screen_singleton` (session-scoped, so fast-user-switching and RDP peers each get their own instance).

### Build and tests

- C++20, MSVC `/W4 /permissive- /utf-8 /Zc:__cplusplus /EHsc`.
- CMake 3.25+, Ninja Multi-Config, vcpkg (only `gtest`).
- 59 gtest cases covering the state machine, event bus, policy, composite detector, AnyDesk class match, RustDesk state decider and the registry config store.

### Documentation

- README (English and Russian mirror).
- `docs/architecture.md`, `docs/threat-model.md`, `docs/tested.md`, `docs/install.md`, `docs/troubleshooting.md`.
- `SECURITY.md` and `CONTRIBUTING.md`.

### Deliberately out of scope for 1.0.0

- Hot-reload of out-of-band registry edits.
- PEB.CommandLine inspection in the AnyDesk / RustDesk / TeamViewer detectors. Current detectors cover user-mode installs and incoming sessions only; service-mode installs and outgoing sessions remain false-positive surfaces.
- Signed, installer-driven distribution. 1.0.0 ships as source; any binary you build is unsigned. See `docs/threat-model.md`.
- Configurable hotkey chord.
- DPI-aware Settings dialog / status badge layout (minor visual clipping on 150 %+ scaling; functionality unaffected).
- CLI, named-pipe IPC, watchdog binary. The click-through overlay removes the safety motivation for a watchdog; the hotkey + tray menu cover every state-change path.
