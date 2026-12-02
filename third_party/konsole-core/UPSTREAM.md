<!--
SPDX-FileCopyrightText: 2026 The Qquake Authors
SPDX-License-Identifier: GPL-3.0-only
-->

# Vendored Konsole Core

## Source

- Repository: `https://invent.kde.org/utilities/konsole`
- Pinned commit: `355211572f6811c7bbbbb475e0cf5e7e538ee9cc`
- Commit date: 2026-12-02
- Upstream description: `v24.01.90-1206-g355211572`
- License: GPL-2.0-or-later

## Imported files

| Qquake path | Upstream path | Local changes |
| --- | --- | --- |
| `Pty.h` | `src/Pty.h` | Removed Windows/ConPTY and export macros; kept the Linux KF6::Pty path |
| `Pty.cpp` | `src/Pty.cpp` | Removed Windows/Flatpak/KSandbox and Konsole logging; start() uses a QProcessEnvironment and a 5 s launch timeout; utmp disabled for daemon use; helper methods trimmed |

The namespace remains `Konsole` so future imports keep their upstream identity.

## Sync procedure

1. Fetch the pinned upstream commit into `../konsole/`.
2. Diff the imported files against the pinned version.
3. Port only changes relevant to Qquake's headless daemon.
4. Keep every upstream SPDX header and add local modification notes.
5. Re-run the protocol/integration tests and update the pinned SHA here.

## Planned imports

M2 will evaluate `Screen`, `ScreenWindow`, `Vt102Emulation`, history, character,
and decoder sources for the canonical snapshot encoder. Do not import them
until the headless dependency audit is complete.
