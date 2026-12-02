<!--
SPDX-FileCopyrightText: 2026 The Qquake Authors
SPDX-License-Identifier: GPL-3.0-only
-->

# Upstream Konsole Pin

Qquake vendors a minimal, pinned subset of Konsole's terminal core. This file is
the authoritative record of what was imported and why.

## Pin

| Field | Value |
| --- | --- |
| Repository | `https://invent.kde.org/utilities/konsole` |
| Local reference checkout | `../konsole/` |
| Commit | `355211572f6811c7bbbbb475e0cf5e7e538ee9cc` |
| Commit date | 2026-12-02 |
| Upstream describe | `v24.01.90-1206-g355211572` |
| License | GPL-2.0-or-later |

## M1 imports

| Qquake path | Upstream path | Purpose |
| --- | --- | --- |
| `third_party/konsole-core/Pty.h` | `src/Pty.h` | PTY process wrapper interface |
| `third_party/konsole-core/Pty.cpp` | `src/Pty.cpp` | Linux KF6::Pty implementation |

Local changes:

- Removed the Windows/ConPTY implementation and export macros.
- Removed Flatpak/KSandbox paths and Konsole logging.
- `start()` layers a `QProcessEnvironment` over the inherited environment and
  waits up to 5 seconds for the child.
- utmp registration is disabled for daemon use.
- Trimmed unused helpers while keeping the public PTY surface needed by the
  daemon.

The imported files keep their original SPDX headers and the `Konsole`
namespace. See `third_party/konsole-core/UPSTREAM.md` for the per-file notes.

## Deliberately not imported yet

- `Screen`, `ScreenWindow`, `Vt102Emulation`, `HistoryScroll*`, `Character*`,
  and decoders. M1 uses the captured PTY byte stream as the snapshot source;
  the canonical ANSI line encoder and terminal-state introspection are M2 work.
- Application UI, KXmlGui menus, KParts plumbing, settings dialogs, plugins,
  and branding.

## Sync procedure

1. Update `../konsole/` to the intended upstream commit (do not modify it).
2. Diff imported files against the pinned commit.
3. Port only daemon-relevant changes; keep patches small and documented.
4. Preserve upstream headers; update the pin and this file in the same change.
5. Run `ctest --preset debug` including the daemon integration and snapshot
   tests.
6. Keep `REUSE.toml` accurate; imported GPL-2.0-or-later files retain their
   original identifier and use `LICENSES/GPL-2.0-or-later.txt`.

## Planned M2 work

The next import should be evaluated as a group:

- `Emulation` / `Vt102Emulation`
- `Screen` / `ScreenWindow`
- `HistoryScroll` / `HistoryType`
- `Character` and decoders
- Headless audit for widget, `QApplication`, or `ViewManager` dependencies

The goal is a canonical ANSI snapshot encoder and server-side terminal state,
replacing the raw-output replay without changing the wire snapshot contract.
