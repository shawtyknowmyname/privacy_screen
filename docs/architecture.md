# Architecture

Internal design of `privacy_screen`. The README covers what the app does and who it is for; this document covers how it is put together.

The tool runs on the **host** machine (the one being operated remotely). All of the subsystems below live in that single host-side process.

## Runtime binary

`privacy_screen.exe` - single primary process on the host. Tray UI, hotkey, state machine, detector, overlay, brightness controller, notifier, status indicator. No watchdog, no CLI, no IPC.

## Module boundaries

- **`core/`** - pure C++23, no WinAPI. Domain types (`domain/`), the interfaces it drives (`ports/`), state machine and policy (`session/`, `policy/`), the controller that runs them against the ports (`control/`), and every text the user reads (`presentation/`). Unit-tested against fakes.
- **`platform/win/`** - all WinAPI, implementing the ports. Subfolders: `common/`, `diagnostics/`, `display/`, `hotkey/`, `indicator/`, `logging/`, `notifier/`, `remote/`, `settings/`, `startup/`, `system/`, `tray/`.
- **`app/`** - composition root wires every concrete collaborator; `host_window` receives the app's window messages; `main` runs the startup steps, the UIAccess bootstrap and the message loop.

Dependencies point from `app` to `platform` to `core`, never back. The `layering` test fails when an include crosses that line.

## Host window

`app::host_window` is a hidden top-level window that owns the 100 ms tick timer and passes every message the app reacts to (tick, hotkey, tray, shell, session, power, display) to the composition root through the `host_window::handler` interface. It is not a message-only window because those never receive broadcasts such as `TaskbarCreated`, `WM_ENDSESSION` or `WM_DISPLAYCHANGE`. `WS_EX_TOOLWINDOW` keeps it out of Alt+Tab.

It derives from `win::message_window`, which stores the object in `GWLP_USERDATA`, routes messages to a virtual `handle_message` and owns the `HWND` through `wil::unique_hwnd`.

### Explorer restarts

Explorer broadcasts `TaskbarCreated` after it starts again, and every tray icon has to be added anew. The process runs elevated and Explorer does not, so the host window lets that message through UIPI with `ChangeWindowMessageFilterEx`. The tray then adds its icon with the full set of flags and the current tooltip.

The app does not need the icon to start. When it cannot be added, for example because the app starts at sign-in before the taskbar is up or Explorer answers with a timeout, the app runs on and tries again every 5 seconds as well as on `TaskbarCreated`.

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
- **`brightness_controller`** - optional. Uses WMI (`WmiMonitorBrightness`, `WmiMonitorBrightnessMethods::WmiSetBrightness`) to drop the backlight to zero on laptops with a Windows-controlled integrated panel. No-op on desktops and external monitors.
- **`composite_blackout_controller`** - dims brightness first, raises the overlay second; reversed on restore. It sets the backlight only when the target changes, since every WMI call is a COM round trip.

### DWM restart handling

`WDA_EXCLUDEFROMCAPTURE` is lost when `dwm.exe` restarts. While the display is covered, once a second the overlay looks up the `dwm.exe` PID of our session and re-arms the capture affinity on change. The lookup goes through `WTSEnumerateProcessesExW`, because `ProcessIdToSessionId` on `dwm.exe` is denied even to an elevated caller. If the affinity cannot be set, the report says so and the log records it once: the remote side then sees the overlay as a black screen.

### Status badge

`status_badge_overlay` is a small layered window at the top centre of the primary monitor reading "PRIVACY MODE ON". It is neither excluded from capture nor in the UIAccess band, so the overlay hides it locally while remote capture shows it. The presenter makes it visible only while the display really is covered and the user has not turned it off. The controller reconciles it on every tick, which retries a failed creation and moves the badge after a resolution change.

## UIAccess bootstrap

The overlay has to render above Alt+Tab, Win+Tab and the Start Menu. The window manager places topmost windows of a process whose token has `TokenUIAccess = TRUE` in the `ZBID_UIACCESS` band, which sits above all of them, so the token alone is enough. `SetWindowBand` is not used: outside the shell it fails with `ERROR_ACCESS_DENIED` and leaks one USER object per failed call.

`app::uiaccess::prepare()` obtains the flag by borrowing `SE_TCB_NAME` from `winlogon.exe` (which always has it), setting `TokenUIAccess = TRUE` on a duplicated copy of the current process token, and relaunching through `CreateProcessAsUserW` with the absolute exe path. An environment-variable marker (`PRIVACY_SCREEN_UIACCESS_SPAWNED`) prevents an infinite elevation loop if AppInfo policy strips the flag back off the child.

The technique is a known AV-heuristic trip - see [`threat-model.md`](threat-model.md).

## Detectors

Four detectors feed a `composite_detector`:

| Detector | Signal |
|-|-|
| `anydesk_session_detector` | top-level window with class prefix `ad_watermark` owned by `anydesk.exe` in the caller's session |
| `rustdesk_session_detector` | count of `rustdesk.exe` processes in the caller's session crosses an active-session threshold (idle=1, prompt=2, active=3+) |
| `teamviewer_session_detector` | top-level window with class `TV_ControlWin` owned by `TeamViewer.exe` / `TeamViewer_Desktop.exe` in the caller's session |
| `process_detector` | any `.exe` basename from the configured watchlist is running in the caller's session |

All four filter by Windows session (`ProcessIdToSessionId`) so another logged-in user's remote tool cannot trigger the overlay on a fast-user-switching or RDP machine. Transient enumeration failures (Toolhelp32, EnumWindows) return `state::unknown` rather than `state::no_remote`, so a one-tick OS hiccup cannot tear down an active overlay.

The composite polls inner detectors in order; the first `remote_active` wins and short-circuits the rest, so the dedicated detectors' descriptive evidence (`"AnyDesk session"`, `"RustDesk session active (3 rustdesk.exe)"`, `"TeamViewer session active (TV_ControlWin)"`) wins over the generic process-watchlist string.

Each detector caches its result for 1 second so the 100 ms session tick does not walk the process table ten times a second.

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

                  A panic event drops the machine straight to `idle`
                  from any state.
```

`arming` and `disarming` are short-lived transition states (default 300 ms each) so observers can show animations and the session can cancel an activation before `active` is reached.

The local display is blanked exactly while the state is `active`. The machine only reports which timer to start; the display follows from the state.

`session_controller` owns the machine, the policy and the timers and calls no ports. `privacy_mode_controller` feeds it the detector and the user's requests, then brings the display, the tray, the badge and the notifications in line with the resulting state.

The tray and the notifier take views built in `core::presentation`. There privacy mode is off, turning on, on, not blanked or turning off: unlike the session state, this tells a blanked display from one that failed to blank, so no notification claims the screen is blank while it is not. The tray is rendered again only when its view changes, and the menu label says which way the toggle goes.

## Policy

`blackout_policy` sits between the detector and the state machine. Three modes:

- **`manual`** - policy emits nothing; everything comes from hotkey or tray menu.
- **`auto_remote`** (default) - debounced detector transitions produce events. Activate fires when the detector reports `remote_active` for `activate_delay_ms` (1500 ms default). Deactivate fires when it reports `no_remote` for `deactivate_delay_ms` (1500 ms default) **and** policy itself raised the active state. A manual activation is never torn down by policy.
- **`always_on`** - one-shot: emits activate once per settings period, then stays silent until the mode changes, so a manual deactivate is respected.

Only a mode switch resets the policy; new delays or an unrelated option apply without touching its state. After a switch the session ends an activation the policy had raised, unless the new mode is `always_on`, which wants privacy mode on anyway. An activation the user started is left alone. Switching to `always_on` while privacy mode is already on counts as its one activation.

Ownership tracking:

- `we_activated_` - true while policy owns the current active state.
- `saw_active_since_emit_` - distinguishes a completed auto session (ownership persists across a brief manual off/on) from an arming-cancel (user hit toggle inside the arming window; ownership releases immediately so a later unrelated manual activation is not torn down).

## Config

`registry_settings_store` persists under `HKEY_CURRENT_USER\Software\privacy_screen`. The load path uses `RegOpenKeyExW` only, so first launch leaves zero registry footprint until the user saves a setting. The save path uses `RegCreateKeyExW` and is fallible - `update()` returns `bool`, and the composition root surfaces a save failure as a toast.

Enum values are read with a range check against the maximum enumerator so a malformed `regedit` write cannot land settings in an unknown branch. `REG_MULTI_SZ` is used for the process watchlist.

Supported settings: mode, auto_detect (activate / deactivate delays + the watchlist), transitions (arming / disarming), indicator.enabled, startup.start_with_windows. Direct `regedit` edits take effect on next launch; there is no hot-reload.

## Threads

| Thread | Responsibility |
|-|-|
| Main | Message pump, state-machine tick (100 ms), event dispatch, overlay, brightness, tray UI, detector poll, config I/O |

Requests from the hotkey and the tray are applied as soon as they arrive. Setting the brightness is a COM call that pumps messages, so a tick, a request or a panic can run while `privacy_mode_controller` is updating the display. A tick or a request then only updates the session and marks the update as stale, and the outer call goes round again until the display matches the session. A panic restores the display at once. The brightness call it interrupted can still finish afterwards, so after a nested call the screen controller treats the backlight as unknown and the next round sets it again.

## Singleton

Startup acquires `Local\privacy_screen_singleton`. The `Local\` kernel namespace is session-scoped, so fast-user-switching and RDP peers each get their own instance.

## Known limitations

See [`threat-model.md`](threat-model.md).
