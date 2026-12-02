<!--
SPDX-FileCopyrightText: 2026 The Qquake Authors
SPDX-License-Identifier: GPL-3.0-only
-->

# Qquake

Qquake is a network-transparent terminal emulator, multiplexer, and drop-down
terminal. The daemon keeps tabs, split panes, PTYs, and scrollback alive; local
and remote clients attach to the same workspace. Remote access uses the system
OpenSSH client, not a Qquake network listener.

**Status: M2 in progress.** The daemon, canonical Konsole-core snapshots, and
a single-pane desktop client work. Multiple tabs/panes, search, copy/paste,
profiles, and remote GUI attach are not implemented yet.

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

This opens a single-pane GUI and auto-starts the local daemon if its socket is
absent. To run the daemon explicitly:

```sh
./build/debug/bin/qqk daemon --socket /tmp/qqk-demo/daemon.sock
./build/debug/bin/qqk doctor --socket /tmp/qqk-demo/daemon.sock
```

The integration test starts a daemon, attaches a raw protocol client and the
real client connection, runs commands, resizes the PTY, detaches, reattaches,
and verifies canonical snapshot replay. The offscreen UI test paints the
terminal view and checks key encoding.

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
