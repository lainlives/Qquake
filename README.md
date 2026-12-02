<!--
SPDX-FileCopyrightText: 2026 The Qquake Authors
SPDX-License-Identifier: GPL-3.0-only
-->

# Qquake

Qquake is a network-transparent terminal emulator, multiplexer, and drop-down
terminal. The daemon keeps tabs, split panes, PTYs, and scrollback alive; local
and remote clients attach to the same workspace. Remote access uses the system
OpenSSH client, not a Qquake network listener.

**Status: M0 bootstrap complete.** The only working commands are `qqk version`
and `qqk help`. The daemon, bridge, GUI, and protocol messages are not
implemented yet.

## Build

Requirements:

- Linux (development host: Fedora 44)
- CMake 3.21 or newer
- C++20 compiler (GCC 13+ or Clang 16+)
- Qt 6.6 or newer with Core and Test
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

## Repository map

| Path | Purpose |
| --- | --- |
| `src/main.cpp` | Single `qqk` entry point and subcommand dispatch |
| `src/proto/` | Framing, protocol version, and wire helpers |
| `tests/protocol/` | Protocol unit tests and golden fixtures |
| `docs/protocol.md` | Normative wire specification |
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
