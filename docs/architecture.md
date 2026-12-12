# Architecture

Internal design of `privacy_screen`. The README covers what the app does and who it is for; this document covers how it is put together.

The tool runs on the **host** machine (the one being operated remotely). All of the subsystems below live in that single host-side process.

## Runtime binary

`privacy_screen.exe` - single primary process on the host. Tray UI, hotkey, state machine, detection, overlay, backlight, notifier, status indicator, settings dialog, autostart. No watchdog, no CLI, no IPC.

## Module boundaries

- **`core/`** - pure C++23, no WinAPI. Domain types (`domain/`), the interfaces it drives (`ports/`), state machine and policy (`session/`, `policy/`), the rules that find a remote session (`detection/`), the controller that runs them against the ports (`control/`), the settings and the rules for editing them (`settings/`), and the texts of the tray, the notifications and the badge (`presentation/`). Unit-tested against fakes.
- **`platform/win/`** - all WinAPI, implementing the ports. Subfolders: `common/`, `diagnostics/`, `display/`, `hotkey/`, `indicator/`, `logging/`, `notifier/`, `settings/`, `startup/`, `system/`, `tray/`.
- **`app/`** - composition root wires every concrete collaborator; `host_window` receives the app's window messages; `main` runs the startup steps, the UIAccess bootstrap and the message loop.

Dependencies point from `app` to `platform` to `core`, never back. The `layering` test fails when an include crosses that line.

## Host window

`app::host_window` is a hidden top-level window that owns the 100 ms tick timer and passes every message the app reacts to (tick, hotkey, tray, shell, session, power, display, background worker results) to the composition root through the `host_window::handler` interface. It is not a message-only window because those never receive broadcasts such as `TaskbarCreated`, `WM_ENDSESSION` or `WM_DISPLAYCHANGE`. `WS_EX_TOOLWINDOW` keeps it out of Alt+Tab.

It derives from `win::message_window`, which stores the object in `GWLP_USERDATA`, routes messages to a virtual `handle_message` and owns the `HWND` through `wil::unique_hwnd`.

### Explorer restarts

Explorer broadcasts `TaskbarCreated` after it starts again, and every tray icon has to be added anew. The process runs elevated and Explorer does not, so the host window lets that message through UIPI with `ChangeWindowMessageFilterEx`. The tray then adds its icon with the full set of flags and the current tooltip. Explorer sends the same broadcast after a change of display scaling but keeps its icons, so when the add fails the tray updates the icon instead, and counts it as shown if that works.

The app does not need the icon to start. When it cannot be added, for example because the app starts at sign-in before the taskbar is up or Explorer answers with a timeout, the app runs on and tries again every 5 seconds as well as on `TaskbarCreated`. A notification raised in the meantime, such as the one about a hotkey another app owns, waits for the icon; only the last one waits, since it describes the latest state.

### Hotkey

The toggle hotkey is registered with `MOD_NOREPEAT`, so a held chord toggles once. If another process owns the chord, the app says so in a notification rather than a blocking message box and tries again every 30 seconds, since Windows sends no message when a hotkey is released. A notification follows once the chord is registered.

### OS events

The host window subscribes to session notifications with `WTSRegisterSessionNotification` and passes these messages through `platform/win/system/os_events`, which turns them into `core::system_event` values:

| Message | Events |
|-|-|
| `WM_WTSSESSION_CHANGE` | `session_locked`, `session_unlocked`, `console_connected`, `console_disconnected`, `remote_connected`, `remote_disconnected` |
| `WM_POWERBROADCAST` | `suspending` on `PBT_APMSUSPEND`, `resumed` on `PBT_APMRESUMEAUTOMATIC` only, so one resume is reported once |
| `WM_ENDSESSION` with `wParam = TRUE` | `session_ending` |
| `WM_DISPLAYCHANGE` | `display_changed` |

Every event is logged, and `privacy_mode_controller` reacts to those that affect the display:

| Event | Reaction |
|-|-|
| `suspending` | The backlight is restored and the overlay stays, so the machine does not wake to a dark screen or stay dark if the app does not come back |
| `resumed`, `session_unlocked` | A dimmed backlight is dimmed again, since the firmware on resume and the user on the lock screen can change it |
| `display_changed` | The overlay and the badge are reconciled at once instead of on the next tick |

On `session_ending` the composition root runs its shutdown path before the message is answered: Windows may terminate the process right after `WM_ENDSESSION` without a `WM_DESTROY`, and a backlight left at zero would outlive the session. The app then closes its window, which is also what Restart Manager expects when it closes the app for an update.

## Display stack

`screen_controller::reconcile` takes a target (covered, dimmed) and reports what is in place (covered, excluded from capture). The controller calls it on every tick, so a failed overlay creation is retried and whatever Windows resets is applied again. Three collaborators sit behind it:

- **`overlay_blackout_controller`** - the main mechanism. A `WS_POPUP | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE` window spanning the entire virtual screen, filled with `BLACK_BRUSH`, flagged `WDA_EXCLUDEFROMCAPTURE`. Click-through: mouse and keyboard pass straight through to whatever is underneath.
- **`backlight`** - optional. Drops the backlight to zero on laptops with a Windows-controlled integrated panel, so the panel gives off no glow, and restores the level it found. `wmi_backlight` does the work through WMI (`WmiMonitorBrightness`, `WmiMonitorBrightnessMethods::WmiSetBrightness`), connecting anew on every call so a panel that comes and goes with a dock or a closed lid is seen as it is. The calls run on the background worker, since a slow display driver would otherwise hold up the tray, the hotkey and the overlay. No-op on desktops and external monitors.
- **`composite_blackout_controller`** - dims the backlight first, raises the overlay second; reversed on restore. It asks for a backlight change only when the target changes.

### Backlight recovery

A process that crashes or is ended from Task Manager cannot restore the backlight. So before dimming, `backlight` records the level to restore as `BacklightLevel` under `HKCU\Software\privacy_screen\Recovery`, and removes the value once the level is back. The first thing a start does is look for that value: if it is there and the backlight is still at zero, the recorded level comes back. A level the user has changed since is left alone.

Before sleep the app waits up to 1.5 seconds for the worker, so the machine does not suspend with the backlight still dimmed; on exit it waits up to 2 seconds. Either wait running out is logged.

### DWM restart handling

`WDA_EXCLUDEFROMCAPTURE` is lost when `dwm.exe` restarts. While the display is covered, once a second the overlay looks up the `dwm.exe` PID of our session and re-arms the capture affinity on change. The lookup goes through `WTSEnumerateProcessesExW`, because `ProcessIdToSessionId` on `dwm.exe` is denied even to an elevated caller. If the affinity cannot be set, the report says so and the log records it once: the remote side then sees the overlay as a black screen.

### Status badge

`status_badge_overlay` is a small layered window at the top centre of the primary monitor reading "PRIVACY MODE ON". It is not excluded from capture, so remote capture shows it, and it sits right under the overlay, which hides it locally. Both are topmost windows of the same UIAccess process and share a band, so the badge is placed under the overlay window rather than on top of the band, where it would show locally until the overlay was raised again. The presenter makes it visible only while the display really is covered and the user has not turned it off. The controller reconciles it on every tick, which retries a failed creation and moves the badge after a resolution change.

## UIAccess bootstrap

The overlay has to render above Alt+Tab, Win+Tab and the Start Menu. The window manager places topmost windows of a process whose token has `TokenUIAccess = TRUE` in the `ZBID_UIACCESS` band, which sits above all of them, so the token alone is enough. `SetWindowBand` is not used: outside the shell it fails with `ERROR_ACCESS_DENIED` and leaks one USER object per failed call.

`app::uiaccess::prepare()` obtains the flag by borrowing `SE_TCB_NAME` from `winlogon.exe` (which always has it), setting `TokenUIAccess = TRUE` on a duplicated copy of the current process token, and relaunching through `CreateProcessAsUserW` with the absolute exe path. An environment-variable marker (`PRIVACY_SCREEN_UIACCESS_SPAWNED`) prevents an infinite elevation loop if AppInfo policy strips the flag back off the child.

The technique is a known AV-heuristic trip - see [`threat-model.md`](threat-model.md).

## Detection

In auto-detect mode, every 500 ms, `privacy_mode_controller` takes one `system_snapshot` of the user's session through the `system_probe` port and runs the rules in `core/detection` over it. No other mode acts on the verdict, so no other mode takes snapshots. The auto-detect delays are 1.5 s by default, so the interval adds little to how fast privacy mode reacts.

`win::system::system_probe_impl` builds the snapshot from three sources:

- the processes of the session, from `WTSEnumerateProcessesExW`, which filters by session itself, so another user's remote tool on a fast-user-switching or Remote Desktop machine cannot trigger the overlay;
- the top-level windows of the desktop, hidden ones included, with their owner and class, from `EnumWindows`; `GetClassNameW` sends no message, so a hung window cannot stall the walk;
- `SM_REMOTESESSION`, which tells whether the session itself is a Remote Desktop one.

If either enumeration fails, the monitor keeps the verdict it had, unknown before the first good look. A hiccup then neither ends an auto-detected session nor reads as a new one, which would turn privacy mode back on after the user turned it off.

The rules run in this order, and the first that finds a session decides:

| Rule | Signal |
|-|-|
| Remote Desktop | the session is remote |
| AnyDesk | a window of `anydesk.exe` whose class starts with `ad_watermark`, without regard to case; the suffix changes with every session, and the `ad_win` windows of the accept prompt do not match |
| RustDesk | three or more `rustdesk.exe` processes: one while idle, two while it asks to accept, three during a session |
| TeamViewer | a window of `TeamViewer.exe` or `TeamViewer_Desktop.exe` whose class is exactly `TV_ControlWin`, the control panel shown only during a session |
| Watchlist | a process whose name is on the watchlist in the settings, without regard to case |

The order makes a tool with its own rule show up under its name even when its executable is also on the watchlist. The verdict names the tool for the presenter, which shows "AnyDesk session" or the watched executable, and carries the evidence for the log: the window class, the process count or the executable.

The rules are pure functions over the snapshot and are tested on snapshots built by hand.

## State machine

```
                  +---------------------+
                  |        idle         | <------------+
                  +----------+----------+              |
                             | trigger                 |
                             v                         |
                  +---------------------+              |
                  |       arming        |-- cancel --> |
                  +----------+----------+              |
                             | timer                   |
                             v                         |
                  +---------------------+              |
                  |       active        |-- stop ---+  |
                  +----------+----------+           |  |
                             |                      |  |
                             v                      |  |
                  +---------------------+           |  |
                  |     disarming       |<--- trigger during disarm:
                  +----------+----------+      short-circuit back to active
                             | timer                   |
                             +-------------------------+

                  A stop event, sent when the app exits, drops the
                  machine straight to `idle` from any state.
```

`arming` and `disarming` are short-lived transition states (300 ms each by default, set only in the registry) so the session can cancel an activation before `active` is reached.

The local display is blanked exactly while the state is `active`. The machine only reports which timer to start; the display follows from the state.

`session_controller` owns the machine, the policy and the timers and calls no ports. `privacy_mode_controller` feeds it the detection verdict and the user's requests, then brings the display, the tray, the badge and the notifications in line with the resulting state.

The tray and the notifier take views built in `core::presentation`. There privacy mode is off, turning on, on, not blanked or turning off: unlike the session state, this tells a blanked display from one that failed to blank, so no notification claims the screen is blank while it is not. Turning off from turning on is not announced either, since the display is covered only once privacy mode is on. The tray is rendered again only when its view changes, and the menu label says which way the toggle goes.

## Policy

`blackout_policy` sits between detection and the state machine. Three modes:

- **`manual`** - policy emits nothing; everything comes from hotkey or tray menu.
- **`auto_remote`** (default) - debounced detection transitions produce events. Activate fires when detection reports `remote_active` for `activate_delay_ms` (1500 ms default). Deactivate fires when it reports `no_remote` for `deactivate_delay_ms` (1500 ms default) **and** policy itself raised the active state. A manual activation is never torn down by policy.
- **`always_on`** - emits activate once after each switch to the mode, then stays silent until the mode changes again, so a manual deactivate is respected.

Only a mode switch resets the policy; new delays or an unrelated option apply without touching its state. After a switch to `manual` the session ends an activation the policy had raised. `always_on` keeps it, since it wants privacy mode on anyway. `auto_remote` takes it over and ends it like its own once the detector sees no remote session: auto-detect has not looked yet at the moment of the switch, and ending the activation then would uncover the display during a session until the policy raised it again. An activation the user started is left alone. Switching to `always_on` while privacy mode is already on counts as its one activation.

Ownership tracking:

- `we_activated_` - true while policy owns the current active state.
- `saw_active_since_emit_` - distinguishes a completed auto session (ownership persists across a brief manual off/on) from an arming-cancel (user hit toggle inside the arming window; ownership releases immediately so a later unrelated manual activation is not torn down).

## Settings

`core::settings_service` owns the settings. It loads them once at startup through the `settings_store` port, and every change, from the tray menu or the settings dialog, goes through it: it applies the change at once, saves it and tells the user through a notification when the save failed. The change still applies for the rest of the run in that case.

Start with Windows is not saved with the other settings. It mirrors the `autostart` port, which answers later, so the option reads as off until the answer arrives, and a second change is ignored while one is under way.

`registry_settings_store` persists under `HKEY_CURRENT_USER\Software\privacy_screen`. The load path uses `RegOpenKeyExW` only, so first launch leaves zero registry footprint until the user saves a setting. The save path uses `RegCreateKeyExW` and reports a failure to the service.

Enum values are read with a range check against the maximum enumerator so a malformed `regedit` write cannot land settings in an unknown branch. A delay longer than `core::max_delay_ms`, the most the dialog accepts, falls back to its default the same way. `REG_MULTI_SZ` is used for the process watchlist.

Supported settings: mode, auto_detect (activate / deactivate delays + the watchlist), transitions (arming / disarming, not in the dialog), indicator.enabled. Direct `regedit` edits take effect on next launch; there is no hot-reload.

### Settings dialog

The dialog is built from a `DIALOGEX` template in `platform/win/settings/settings_dialog.rc`, so its layout is in dialog units and Windows scales it to the DPI of the monitor it is on. It is modeless, and only one is open at a time: opening it again brings it to the front. The message loop passes messages through `IsDialogMessageW` first, which gives it Tab, the access keys, Enter and Esc. `WS_EX_TOOLWINDOW` keeps it off the taskbar and out of Alt+Tab.

On OK the dialog hands the settings it opened with and the edited ones to the service, which applies only the fields that differ. A change made in the tray menu while the dialog was open therefore stays unless the user changed the same field in the dialog.

What may go on the process watchlist is decided in `core/settings/watchlist`: an entry is trimmed, stripped of quotes and of a folder, and gets `.exe` if it does not end with it, because detection matches the file names of running executables. A name that cannot be a file name is refused, and a duplicate selects the entry already there. The dialog points out a refused name or an out-of-range delay with a balloon on the field. Balloons need Common Controls 6, which the app manifest asks for.

## Autostart

`logon_task_autostart` implements the `autostart` port with a scheduled task named "Privacy Screen", registered through the Task Scheduler API (`ITaskService`). The definition is passed as XML in memory, so no file that a non-elevated process could swap is involved in creating a task that runs with highest privileges. The task starts the exe at the user's sign-in, for that user only, with highest privileges, without battery conditions or a time limit and at normal priority.

The app counts as starting with Windows only when the task starts the exe that is running. Another copy keeps the task as long as its file exists, so a copy run once from a download folder does not take over; it reads as off until the option is turned on there. When the file the task starts is gone, because that copy was moved or deleted, the next start points the task at the running exe. A file that cannot be checked, for example on a network share that is down, does not count as gone.

Versions before 1.1.0 named the task `PrivacyScreen_Autostart`. At startup the app deletes such a task. Unless a "Privacy Screen" task exists already, it first registers one with this version's settings that starts the same program, which the rule above then applies to.

Task Scheduler calls can take long, so they run on the background worker and the answer comes back on the main thread.

## Logging and crash dumps

`core::logging` formats each message and hands it to one sink, which can be swapped atomically, so any thread can log. `main` installs `file_log_sink` only after the UIAccess relaunch and the single-instance check, so neither the replaced process nor a duplicate competes for the file. The sink appends to `%LOCALAPPDATA%\privacy_screen\logs\privacy_screen.log` and at 1 MB renames it to `privacy_screen.1.log`, replacing the older one.

`install_crash_handler` runs first in `main`. An unhandled exception, or `std::terminate` on any thread through the `SIGABRT` handler, writes a minidump next to the log. The dump is written from a fresh thread with a full stack, through a `dbghelp.dll` loaded from System32 in advance, and everything the crash path touches is prepared beforehand, since the heap may be corrupt by then. Windows Error Reporting still runs afterwards.

## Threads

| Thread | Responsibility |
|-|-|
| Main | Message pump, state-machine tick (100 ms), event dispatch, overlay, tray UI, settings dialog, system snapshot, registry settings |
| Background worker | Backlight and Task Scheduler calls, one at a time in the order they were posted |

The worker lives in the COM multithreaded apartment, so a call on it pumps no messages. A job can hand back a completion: the worker posts a message to the host window, and the completion runs on the main thread when that message arrives. A job that is still running when the app exits and the wait runs out is left to end with the process, so a job owns what it touches.

Requests from the hotkey and the tray are applied as soon as they arrive. A port can still wait on another process, as the tray does on Explorer, and Windows delivers sent messages such as `WM_POWERBROADCAST` meanwhile, so a tick, a request or a stop can run while `privacy_mode_controller` is updating the display. Such a nested call only updates the session and marks the update as stale, and the outer call goes round again until the display matches the session.

## Singleton

Startup acquires `Local\privacy_screen_singleton`. The `Local\` kernel namespace is session-scoped, so fast-user-switching and RDP peers each get their own instance.

## Known limitations

See [`threat-model.md`](threat-model.md).
