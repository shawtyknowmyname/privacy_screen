# Troubleshooting

Common issues with `privacy_screen`.

## Log file

The app writes a log to `%LOCALAPPDATA%\privacy_screen\logs\privacy_screen.log`: the version and Windows build at startup, every privacy mode change with its trigger, and failures such as a tray icon that could not be added, a hotkey owned by another app, or a display that could not be blanked. At 1 MB the file is renamed to `privacy_screen.1.log`, so the logs never take much more than 2 MB. If the app crashes, it also leaves a minidump named `privacy_screen_<date>_<time>_<pid>.dmp` in the same folder. Attach the logs and any dump when you report a bug.

## SmartScreen warning on first launch

Expected for a locally built, unsigned binary. Click **More info** → **Run anyway**. This is a one-off per binary per machine.

For a code-signed distribution, reputation accrues on the signing certificate and the warning stops appearing after enough users accept.

## Defender / AV flags the binary

The UIAccess bootstrap borrows `SE_TCB_NAME` from `winlogon.exe` and sets `TokenUIAccess` on a duplicated token. This is a documented accessibility pattern (used by on-screen keyboards, Magnifier, etc.) but is also used by malware, so some AV engines flag it. Options:

- **Add a per-exe exclusion** in Defender / third-party AV.
- **Sign the binary** with a code-signing certificate and install under `C:\Program Files\privacy_screen\`. The UIAccess bootstrap then becomes the standard signed-and-installed route and the heuristic trip drops.
- **Accept reduced functionality**: if the bootstrap fails, the overlay still works - it just does not cover Alt+Tab / Win+Tab / Start Menu.

## The overlay is on and I cannot see the tray

Press `Ctrl + Alt + B`. If another process holds that hotkey, a "Hotkey unavailable" notification appeared at startup and the log has a `could not be registered (0x80070581)` line. Restarting `privacy_screen.exe` does not help - the chord is held by a *different* process.

Workaround: identify and quit the squatter. Common offenders: clipboard managers, screen-recording tools, global-shortcut utilities (AutoHotkey scripts, X-Mouse Button Control, PowerToys Keyboard Manager). Privacy Screen tries again every 30 seconds and says "Hotkey available" once it has the chord, so there is no need to restart it. The tray menu works in the meantime: right-click the tray icon → **Turn privacy mode off** / **Exit**.

A configurable hotkey chord is on the 1.x roadmap.

## The overlay flickers / shows partial desktop

Usually a `WDA_EXCLUDEFROMCAPTURE` glitch after a DWM restart. The overlay checks for a restart once a second and re-arms the flag, so the glitch lasts about a second at most. If it persists:

1. Right-click the tray icon → **Turn privacy mode off**, then **Turn privacy mode on**. Re-creates the overlay from scratch.
2. If still broken, Exit from the tray menu and relaunch the exe.

## Chrome Remote Desktop / AnyDesk / RustDesk / TeamViewer does not trigger the overlay

Diagnostics:

1. Hover the tray icon on the host with a live remote session. The tooltip should name the detected tool, for example `Privacy mode on (AnyDesk session)`.
2. If the tooltip says `Privacy mode off`, the detector did not match. Open an issue with the tool name, version, Windows edition, and a `Get-Process` filtered to the tool's exe name taken during a live session.

### Service-mode installs

AnyDesk, RustDesk and TeamViewer can be installed as a Windows service. The dedicated detectors are calibrated for user-mode installs; service-mode may misfire on the Accept prompt or miss the active session. Workarounds:

- Untick **Auto-detect remote sessions** in the tray menu and use the hotkey.
- Reinstall the tool as a user-mode app on the host if that fits the workflow.

### Outgoing sessions from the host

If someone on the host side launches a supported remote tool and connects out to a third party, the detectors may still raise the overlay on the host. Untick **Auto-detect remote sessions** in the tray menu or dismiss with the hotkey.

## I want a remote-access tool added to detection

Two paths:

### 1. Quick path - add the exe name to the watchlist

Open **Settings** from the tray menu on the host, type the exe name (for example `yourtool.exe`) under **Also count these programs as remote sessions**, click **Add**, click **OK**. A name without `.exe`, in quotes or with its folder is reduced to the exe name. The list matches case-insensitively and reports a match as soon as the exe is seen running in the host's Windows session. It is used only while privacy mode turns on automatically.

Caveat: matches **any** running copy, so a tool that stays alive in the background all the time will keep the overlay up. Prefer this path for tools whose exe is session-scoped (lives only during an active session).

### 2. Dedicated rule - file an issue or PR

For a tool whose exe lives always-on but whose active state shows up as a specific window class or process count, a dedicated rule in `src/core/detection/remote_session_rules.cpp` is the right fix. The AnyDesk, RustDesk and TeamViewer rules there are templates, and `tests/core/remote_session_rules_test.cpp` shows how to test one on a snapshot built by hand.

## The tray icon disappears and never comes back

Caused by an Explorer restart or a crashed Explorer re-launch. The app listens for the Shell's `TaskbarCreated` broadcast and re-adds the icon on receipt, so this should self-heal within a second. An icon that could not be added at all, for example because the app started at sign-in before the taskbar was up, is tried again every 5 seconds. If it does not come back:

1. Exit the process via Task Manager and relaunch. Harmless.
2. If it keeps happening, file an issue.

## Settings don't persist

A "Setting not saved" or "Settings not saved" notification appears when the registry write failed. Causes:

- GPO locked `HKCU\Software\privacy_screen` (unusual for HKCU, but possible on managed devices).
- AV / anti-ransomware blocked the write.
- Disk full.

Fix the underlying write failure. Changes made in Settings still apply for the current session.

## Start with Windows is off in another copy of the exe

**Start with Windows** reads as on only when the scheduled task starts the exe that is running. A second copy, started from another folder while the first one is still there, shows the option off, and the task keeps starting the first copy. Turn the option on from the copy you want to start with Windows.

An exe that was moved or renamed needs nothing: once the file the task starts is gone, the next start of the app points the task at itself.

## Start with Windows does not change

A "Start with Windows not changed" notification means Task Scheduler refused the change. The log has a `Start with Windows could not be turned on` or `turned off` line with the error code. The Task Scheduler service has to be running, and a policy on managed devices can forbid creating tasks.

## The laptop screen stayed dark after the app crashed

With privacy mode on, the app turns the laptop backlight down to zero. If the app crashes or is ended from Task Manager, it cannot turn it back up. Start the app again: it restores the level recorded before dimming, unless the backlight has been turned up since. The brightness keys or **Settings → System → Display** work too.

## Everything is black and nothing is listening to my input

Impossible by design - the overlay is click-through (`WS_EX_TRANSPARENT`). Mouse and keyboard pass straight through to whatever is under the overlay. If the system truly stops responding, it is not `privacy_screen` - hit `Ctrl + Alt + Delete` and use Task Manager to triage.

(If you wanted to verify the above: `Ctrl + Alt + Delete` reaches the Secure Attention Sequence handler in the kernel directly; no user-mode process can intercept or mask it.)
