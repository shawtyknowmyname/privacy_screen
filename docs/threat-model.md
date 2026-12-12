# Threat model

What `privacy_screen` protects against, and what it does not.

## Roles

- **Host** - the Windows machine with `privacy_screen` installed. The machine being operated remotely.
- **Remote operator** - the person connected to the host through AnyDesk, RustDesk, TeamViewer or Chrome Remote Desktop. Trusted.
- **Bystander** - anyone physically at the host (the owner of the machine, a client being supported, a colleague in the same room). Not trusted with the content the remote operator is working on.

## What it protects against

While the overlay is active:

- A bystander cannot read on-screen content (text, images, running applications) through the host's physical monitor.
- On laptops with a Windows-controlled integrated panel, the LCD backlight is dropped to zero so the display does not betray activity through its own glow.
- The overlay itself does not appear in frames handed to AnyDesk, RustDesk, TeamViewer, Chrome Remote Desktop, Parsec, VNC, OBS or the Windows Snipping Tool. The remote operator keeps a normal view of the desktop.

## What it does not protect against

### The overlay does not block input

The overlay is click-through (`WS_EX_TRANSPARENT`). The bystander at the host keyboard cannot see the desktop but can still type, move the mouse and interact with underlying windows. This is intentional: a hung overlay then never locks the host user out of their own machine and never prevents them from reaching the tray icon or the hotkey. The trade-off is that a determined bystander can still cause input side-effects.

### Not a confidentiality control

The overlay is a software privacy layer, not a secure-display solution. Windows explicitly allows elevated or kernel-level capture tools to bypass `WDA_EXCLUDEFROMCAPTURE`. Anyone with administrator rights on the host can install a driver, hook the GPU, or run a video-grabber kernel driver and still capture the real frame. If the bystander is also an administrator on the host and has the right tools and motivation, this tool cannot stop them.

### Not a session lock

`privacy_screen` hides the display. It does not log the host out and does not lock the session. The bystander cannot see what is happening but can still physically take over the keyboard. If you need the machine locked for the host user, that is a separate decision and uses `Win + L`, not this tool.

### Not analog-hole proof

A camera pointed at the host's monitor sees nothing while the overlay is up (the overlay sits in front of the backlight). A camera pointed at the host keyboard still records keystrokes. `privacy_screen` does not address side-channel capture of host-side input.

### Host administrator is required

`privacy_screen.exe` is `requireAdministrator` in the manifest. It cannot run on a host without local admin rights. On a locked-down corporate device where the host user has no admin, the tool cannot be installed.

## In scope for security reports

Via [`SECURITY.md`](../SECURITY.md):

- Bypass of the shutdown path (`privacy_mode_controller::stop()`) that restores the display when the app exits or the session ends.
- The overlay or status indicator appearing in a `WDA_EXCLUDEFROMCAPTURE`-aware capture path it is supposed to hide from.
- Elevation of privilege via the UIAccess bootstrap (Winlogon token borrow).

## Out of scope

- Running without administrator rights on the host (documented requirement).
- Remote attackers on untrusted networks. `privacy_screen` assumes the remote operator is trusted; it is a privacy tool, not a sandbox.
- Capture from an administrator-installed kernel-level recorder on the host (documented confidentiality limit).

## Known limitations with user-visible impact

### Service-mode installs of remote tools

The dedicated AnyDesk / RustDesk / TeamViewer detectors are calibrated for user-mode installs. Service-mode installs run with a higher baseline process / window count and can cause the overlay to come up on the Accept prompt. Workaround: switch to Manual mode, or quit the tool between sessions.

### Outgoing sessions from the host

If someone on the host side launches a supported remote tool and connects out to a third-party machine, the detectors may still raise the overlay on the host. Workaround: Manual mode or dismiss with the hotkey.

### Auto-detect does not end privacy mode the user turned on

If the host user turned privacy mode on with the hotkey or the tray menu, auto-detect never turns it off when it sees no remote session. The user turns it off the same way. This is intentional: otherwise auto-detect would fight the user.

### No hot-reload of registry settings

The tray menu and the Settings dialog are the supported runtime paths. Editing `HKCU\Software\privacy_screen` through `regedit` while `privacy_screen.exe` is running does not take effect until the next launch.

### The shutdown path runs on the main thread

`privacy_mode_controller::stop()` removes the overlay on the main thread and hands the backlight restore to the background worker; `composition_root::on_shutdown()` calls it when the app exits and when Windows ends the session, then waits up to 2 seconds for the worker. If the main message pump deadlocks, `stop()` cannot run; the host user has to end the process in Task Manager. The overlay is click-through, so this does not leave input blocked - the worst case is a stuck black overlay until the process is ended. A backlight left at zero that way comes back at the next start of the app, which finds the level recorded before dimming.

### Save failures are reported but not retried

If `HKCU\Software\privacy_screen` is read-only (GPO, AV, filesystem issue), a change from the tray menu or the Settings dialog shows a "Setting not saved" or "Settings not saved" notification, and the change still applies for the current session. There is no automatic retry and no on-disk fallback.

### UIAccess bootstrap is an AV heuristic trip

Borrowing `SE_TCB_NAME` from `winlogon.exe` and setting `TokenUIAccess` on a duplicated token is a documented accessibility pattern, but the same pattern is used by malware. Defender, Kaspersky and Bitdefender have flagged the behaviour historically. The long-term fix is a code-signed binary installed under `C:\Program Files\`, which lets AppInfo grant UIAccess the sanctioned way.
