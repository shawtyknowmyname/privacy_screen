# Security policy

## Reporting a vulnerability

Open a private security advisory via GitHub (Security -> Report a vulnerability). Do not open a public issue.

Please include:

- Affected version(s)
- Reproduction steps
- Impact assessment

A response is expected within 14 days.

## Scope

In scope:

- Bypass of the shutdown path (`privacy_mode_controller::stop()`) that restores the display when the app exits or the session ends
- The overlay or the status indicator appearing in a `WDA_EXCLUDEFROMCAPTURE`-aware capture path it is supposed to hide from
- Elevation of privilege via the UIAccess bootstrap (Winlogon token borrow)

Out of scope:

- Running without administrator rights on the host (documented requirement).
- Remote attackers on untrusted networks. `privacy_screen` assumes the remote operator is trusted; it is a privacy tool, not a sandbox.
- Capture from an administrator-installed kernel-level recorder on the host (documented confidentiality limit, see `docs/threat-model.md`).
