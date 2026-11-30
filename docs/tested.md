# Tested with

Remote-access tools that `privacy_screen` 1.0.2 was validated against end-to-end, with the overlay installed on the host and a remote operator connecting in.

## Summary

| Tool | Detector | Behaviour verified | Notes |
|-|-|-|-|
| **Chrome Remote Desktop** | `process_detector` (`remoting_desktop.exe`) | overlay comes up on connect, comes down on disconnect | `remoting_desktop.exe` exists only while a viewer is attached. No false positive on the always-on host service processes. |
| **AnyDesk** | `anydesk_session_detector` (window class `ad_watermark#NN`) | overlay comes up on Accept, not on the Accept prompt | The `ad_watermark` window appears only after the host user approves. The `ad_win#N` helper window (present during the prompt) is deliberately not matched. |
| **RustDesk** | `rustdesk_session_detector` (3+ `rustdesk.exe` processes in the host's session) | overlay comes up on Accept, not on the Accept prompt | Prompt baseline is 2 processes (main + `--cm`); active baseline is 3 (main + `--cm` panel + stream worker). The threshold lives in `src/platform/win/remote/detail/rustdesk_state_decider.hpp` and is unit-tested. |
| **TeamViewer** | `teamviewer_session_detector` (window class `TV_ControlWin`) | overlay comes up on connect, comes down on disconnect | The `TV_ControlWin` floating "End session" panel exists only during a live session. Language-independent (unlike the panel's title bar). |

## Configured but not validated end-to-end

Listed in the default watchlist, matched by exe name. If you use any of these for incoming sessions on the host, verify locally per [Verify it works](../README.md#verify-it-works) and file an issue if the overlay does not appear.

| Tool | Watched exe |
|-|-|
| Parsec | `parsecd.exe` |
| MeshCentral | `MeshAgent.exe` |
| VNC (TightVNC / UltraVNC) | `winvnc.exe` |

## Not covered

Any remote-access tool not in the tables above will not trigger auto-detect out of the box. Add its exe to the watchlist in Settings and the generic `process_detector` will pick it up on the next poll.

## Known compatibility caveats

### Service-mode installs

AnyDesk, RustDesk and TeamViewer can be installed as Windows services. In that mode they run with a higher baseline process / window count than the user-mode install the detector family is calibrated against. The overlay may come up on the Accept prompt (false positive) or miss the active session entirely. Workaround: Manual mode, or quit the tool between sessions on the host.

### Outgoing sessions from the host

The detectors fire on an incoming remote session to the host (the normal case the tool exists for). If someone on the host side launches a supported remote tool and connects out to a third-party machine, the detectors may still raise the overlay on the host. Workaround: Manual mode or dismiss with the hotkey.

## Reporting a tool that does not work

Open an issue with:

- Tool name, version, Windows edition.
- Output of `Get-Process` filtered to the tool's exe name taken on the host, both idle and during an active session.
- Any window classes the tool opens during a live session (Spy++ output is fine).

The generic watchlist is the escape hatch in the meantime.
