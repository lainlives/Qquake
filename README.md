<!--
SPDX-FileCopyrightText: 2026 The Qquake Authors
SPDX-License-Identifier: GPL-3.0-only
-->

# Qquake

Qquake is a network-transparent terminal emulator, multiplexer, and drop-down
terminal. The daemon keeps tabs, split panes, PTYs, and scrollback alive; local
and remote clients attach to the same workspace. Remote access uses the system
OpenSSH client, not a Qquake network listener.

**Status: M2 complete.** The daemon, canonical Konsole-core snapshots, and a
tabbed/split desktop client work, including search, copy/paste, scrollback,
profiles, color schemes, and keyboard layouts. Remote GUI attach and the
drop-down window remain.

## Build

Requirements:

- Linux (development host: Fedora 44)
- CMake 3.21 or newer
- C++20 compiler (GCC 13+ or Clang 16+)
- Qt 6.6 or newer with Core, Gui, Network, Widgets, Multimedia, and Test
- KF6 6.12 or newer with Pty, I18n, KIO, and Notifications
  (`kf6-kpty-devel`, `kf6-ki18n-devel`, `kf6-kio-devel`,
  `kf6-knotifications-devel`)
- Ninja

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug --output-on-failure
./build/debug/bin/qqk version
```

Expected output:

```
qqk 0.1.0
protocol 1.0
```

Other presets: `release`, `asan`. `asan` enables AddressSanitizer and
UndefinedBehaviorSanitizer.

## Run

```sh
./build/debug/bin/qqk
```

This opens the GUI, starts a local daemon if its socket is absent, and attaches
to the shared workspace. `Ctrl+Shift+T` opens a tab, `Ctrl+Shift+Right/Down`
splits the active pane, `Ctrl+F` searches, and `Ctrl+Shift+C/V` copy and paste.

Profiles are discovered from `~/.local/share/qqk/profiles/*.profile` and
Konsole profile directories, then offered under **File → New Tab with Profile**.
Color schemes load from `~/.local/share/qqk/color-schemes/*.colorscheme` and
Konsole directories; the bundled `QquakeDark` scheme is always available.
Keyboard layouts load from `.../qqk/keyboard-layouts/*.keytab` and Konsole
directories; the bundled `default` keytab is always available.

To run the daemon explicitly:

```sh
./build/debug/bin/qqk daemon --socket /tmp/qqk-demo/daemon.sock
./build/debug/bin/qqk doctor --socket /tmp/qqk-demo/daemon.sock
```

The integration tests cover raw protocol attach, the real client connection,
tabs, split panes, resize, detach/reattach, and canonical snapshot replay. The
offscreen UI tests paint the terminal view, exercise key encoding and selection
copy, and create/close tabs and splits.

## Repository map

| Path | Purpose |
| --- | --- |
| `src/main.cpp` | Single `qqk` entry point and subcommand dispatch |
| `src/core/` | Workspace, pane, terminal model, ANSI snapshot, paths, ULIDs |
| `src/daemon/` | Unix socket server, client connections, fanout |
| `src/bridge/` | SSH stdin/stdout ↔ socket relay |
| `src/cli/` | `qqk doctor` |
| `src/client/` | Daemon connection and client-side terminal mirror |
| `src/ui/` | Main window, GUI entry, and QPainter terminal view |
| `src/proto/` | Framing, JSON messages, protocol version, bridge preamble |
| `third_party/konsole-core/` | Pinned headless Emulation/Screen/Pty core |
| `tests/unit/` | ULID, sanitizer, and terminal-model replay tests |
| `tests/ui/` | Offscreen terminal-view rendering and input test |
| `tests/protocol/` | Frame codec tests and golden fixtures |
| `tests/integration/` | Daemon, client, resize/reattach, and bridge tests |
| `docs/protocol.md` | Normative wire specification |
| `data/color-schemes/` | Bundled QquakeDark scheme |
| `data/keyboard-layouts/` | Bundled default keytab |
| `docs/upstream-konsole.md` | Pinned upstream SHA and import policy |
| `docs/decisions/` | Architecture Decision Records |
| `AGENTS.md` | Product handbook, source-tree maps, and engineering rules |
| `LICENSES/` | SPDX license texts |

The upstream Konsole and Yakuake checkouts are siblings of this repository
(`../konsole/` and `../yakuake/`) and are read-only references.

## Protocol policy

Any wire change requires:

1. Updating `docs/protocol.md`.
2. Bumping the protocol version in `src/proto/version.h`.
3. Updating golden fixtures and tests.
4. Adding a protocol changelog entry.

## License

GPL-3.0-only. See `LICENSES/GPL-3.0-only.txt` and `docs/decisions/ADR-0007-gpl-3.0-only.md`.
