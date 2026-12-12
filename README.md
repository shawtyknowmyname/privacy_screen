<p align="center">
  <img src="docs/img/icon.png" alt="privacy_screen" width="128" height="128">
</p>

<h1 align="center">privacy_screen</h1>

<p align="center"><b>One-way display privacy for the host of a remote-desktop session on Windows.</b></p>

<p align="center">Installed on the machine being controlled. During a remote session the host's local monitor is hidden, so people physically at the machine do not see what the remote operator is doing. The operator, connected through AnyDesk, RustDesk, TeamViewer or Chrome Remote Desktop, continues to see and interact with the real desktop normally.</p>

<p align="center">
  <a href="LICENSE"><img alt="License Apache 2.0" src="https://img.shields.io/badge/license-Apache%202.0-blue"></a>
  <img alt="Platform Windows 10/11" src="https://img.shields.io/badge/platform-Windows%2010%20%2F%2011-0078D4">
  <img alt="C++23" src="https://img.shields.io/badge/C%2B%2B-23-00599C">
  <a href="https://github.com/shawtyknowmyname/privacy_screen/releases/tag/v1.1.0"><img alt="Release 1.1.0" src="https://img.shields.io/badge/release-1.1.0-brightgreen"></a>
  <a href="https://github.com/shawtyknowmyname/privacy_screen/actions/workflows/ci.yml"><img alt="CI" src="https://github.com/shawtyknowmyname/privacy_screen/actions/workflows/ci.yml/badge.svg?branch=main"></a>
</p>

<p align="center">
  <code>windows</code> <code>C++23</code> <code>overlay</code> <code>privacy</code> <code>remote-desktop</code> <code>apache-2.0</code>
</p>

<p align="center"><a href="README.ru.md">Russian version</a></p>

---

## How it works

While privacy mode is on:

1. A full-screen black window spans every attached monitor and covers the entire desktop on the host side.
2. The window is marked with `WDA_EXCLUDEFROMCAPTURE`, so the DWM compositor omits it from the frame handed to screen-capture consumers. AnyDesk, RustDesk, TeamViewer, Chrome Remote Desktop, OBS and the Windows Snipping Tool all receive the real desktop frame underneath.
3. On a laptop whose built-in panel Windows can dim, the backlight goes down to zero, so the panel gives off no glow. It comes back up when privacy mode ends, before the machine sleeps and when the user signs out. If the app crashes or is ended from Task Manager while the backlight is down, its next start brings the backlight back.

Activation is automatic by default: the overlay raises when a supported remote-desktop tool opens a session on the host and lowers after it ends. Manual control is available via the `Ctrl + Alt + B` global hotkey and through the tray menu.

The overlay is click-through. The host user can still interact with the desktop, they just cannot see it. This is intentional: a hung overlay never prevents the host user from reaching the tray icon or the hotkey, so the host is never locked out of their own machine.

---

> [!IMPORTANT]
> privacy_screen needs administrator rights at launch (one UAC prompt) so it can raise its overlay above Alt+Tab / Win+Tab / Start Menu.

> [!WARNING]
> Each release ships a prebuilt `privacy_screen.exe`, but it is unsigned, so SmartScreen and some AV engines will flag it on first launch. See [docs/troubleshooting.md](docs/troubleshooting.md) for the one-click dismiss.

---

## Tested with

Each row marked "works" was validated end-to-end: incoming session started, overlay came up after Accept, came down after disconnect.

| Tool | How it's detected | Status |
|---|---|---|
| Chrome Remote Desktop | process name (`remoting_desktop.exe`) | works |
| AnyDesk | window class `ad_watermark#NN` | works |
| RustDesk | process count (`rustdesk.exe` >= 3) | works |
| TeamViewer | window class `TV_ControlWin` | works |
| Parsec, MeshCentral, VNC | process name (user-editable list) | in the default watchlist, not personally validated |
| Remote Desktop (mstsc) | Windows reports the session as remote | detected, not validated end-to-end |

Anything else can be added in Settings, under "Also count these programs as remote sessions".

---

## Quick start

```powershell
# one-time build
$env:VCPKG_ROOT = "C:\path\to\vcpkg"
cmake --preset default
cmake --build --preset release

# run
.\build\src\Release\privacy_screen.exe
```

The tray icon appears. Default mode is `Auto-detect`. Done.

<details>
<summary>Full install walkthrough (prereqs, install location, autostart)</summary>

See [docs/install.md](docs/install.md). Short version:

- Need Windows 10 20H2+ or Windows 11, Visual Studio 2022 with the C++ workload, CMake 3.25+, Ninja, vcpkg.
- Build with `cmake --preset default && cmake --build --preset release`.
- Drop `privacy_screen.exe` wherever you want (per-user `%LOCALAPPDATA%\privacy_screen\` or per-machine `C:\Program Files\privacy_screen\`).
- Enable autostart from the tray menu if you want it to launch at logon.

</details>

---

## Usage

Launch, approve the UAC prompt, done. From the tray icon:

- **Turn privacy mode on / off** - blank or restore the local display by hand. The label shows which way it goes.
- **Auto-detect remote sessions** - default on. Overlay follows the remote session.
- **Show status indicator** - the small "PRIVACY MODE ON" badge at the top of the primary monitor. Visible to the remote side only. Default on.
- **Start with Windows** - registers a scheduled task that starts this exe at sign-in.
- **Settings** - when privacy mode turns on, the delays and extra programs of automatic mode, the badge, Start with Windows.
- **About / Exit**.

### Shortcuts

| Chord | Effect |
|---|---|
| `Ctrl + Alt + B` | Turn privacy mode on or off |

Only one chord, and it is hardcoded in current releases. A configurable chord is on the roadmap.

### Settings

The settings live in `HKCU\Software\privacy_screen`, except Start with Windows, which is the scheduled task itself. Back up with `reg export HKCU\Software\privacy_screen backup.reg`.

| Name in Settings | Default | What it does |
|---|---|---|
| Turn privacy mode on | Automatically during remote sessions | Or only with `Ctrl + Alt + B` or the tray menu, or always |
| Turn on after a session starts | 1500 ms | How long a session must be detected before the overlay raises |
| Turn off after it ends | 1500 ms | How long the detector must stay quiet before the overlay lowers |
| Also count these programs as remote sessions | Chrome Remote Desktop, Parsec, MeshCentral, VNC | Programs whose running exe counts as a remote session |
| Show "PRIVACY MODE ON" to the remote viewer | on | The top-center badge for the remote operator |
| Start with Windows | off | Registers the `Privacy Screen` scheduled task (at sign-in, highest privileges) |

The short transitions into and out of privacy mode (300 ms each) can be changed only in the registry.

---

## Verify it works

The overlay is visible on the host monitor and invisible to screen-capture APIs. To confirm both sides of that, after activating the overlay on the host:

- Open a remote-desktop session to the host (from your own machine, with your usual tool). The remote view shows the real desktop and the "PRIVACY MODE ON" badge at the top of the screen; the host's physical monitor is black.
- Directly on the host: run `Win + Shift + S` and snip the whole screen. The snip shows the real desktop; the black overlay is not in the image. OBS with a Display Capture source shows the same thing. This confirms the overlay is correctly excluded from capture APIs.

---

<details>
<summary>Uninstall</summary>

1. Right-click the tray icon, untick **Start with Windows** if it is on, then Exit.
2. If the app is already closed and autostart was on, run from an elevated prompt: `schtasks /delete /tn "Privacy Screen" /f` (`PrivacyScreen_Autostart` for versions before 1.1.0)
3. Settings: `reg delete "HKCU\Software\privacy_screen" /f`
4. Delete the exe, and `%LOCALAPPDATA%\privacy_screen\logs` with the logs and any crash dumps.

</details>

<details>
<summary>Known limitations</summary>

- **No input blocking.** The overlay is click-through on purpose. The person at the host keyboard cannot see the screen, but they can still type and click and affect the system.
- **Not a secure-display solution.** `WDA_EXCLUDEFROMCAPTURE` is a privacy layer, not a confidentiality control. Anyone with administrator rights and the right kernel-level capture tooling on the host can still grab the real frame.
- **Service-mode installs of the remote tools.** The dedicated AnyDesk / RustDesk / TeamViewer detectors are calibrated for user-mode installs. Service-mode installs run with a higher baseline and can cause a false positive on the Accept prompt. Workaround: turn auto-detect off in the tray menu.
- **Outgoing sessions from the host.** If someone on the host side launches a supported remote tool to connect out to a third party, the detector may still raise the overlay on the host. Workaround: turn auto-detect off or dismiss with the hotkey.

Full threat model: [docs/threat-model.md](docs/threat-model.md).

</details>

---

## Documentation

- [docs/install.md](docs/install.md) - build-from-source walkthrough
- [docs/architecture.md](docs/architecture.md) - how the overlay, detection, policy and state machine fit together
- [docs/threat-model.md](docs/threat-model.md) - what the tool protects against and what it does not
- [docs/tested.md](docs/tested.md) - full remote-tool compatibility matrix
- [docs/troubleshooting.md](docs/troubleshooting.md) - SmartScreen, hotkey conflict, overlay stuck
- [CHANGELOG.md](CHANGELOG.md), [CONTRIBUTING.md](CONTRIBUTING.md), [SECURITY.md](SECURITY.md)

## License

Apache License, Version 2.0. See [LICENSE](LICENSE) and [NOTICE](NOTICE).
