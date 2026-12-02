<!--
SPDX-FileCopyrightText: 2026 The Qquake Authors
SPDX-License-Identifier: GPL-3.0-only
-->

# ADR-0003: One Installed Binary, `qqk`

- **Status:** Accepted
- **Date:** 2026-12-02
- **Deciders:** Qquake maintainers
- **Related:** [AGENTS.md](../../AGENTS.md) §2, §4

## Context

The product has several roles: a GUI client, a headless daemon, an SSH stdio
bridge, and CLI inspection commands. Splitting them into `qqkd`, `qqkc`, and
`qqk` would create packaging, version-skew, and service-definition complexity.
The user requirement is that the binary be named `qqk`.

## Decision

Ship exactly one installed executable, `qqk`, with subcommands:

```
qqk                     # GUI client (future)
qqk daemon              # headless daemon
qqk bridge              # SSH stdio relay
qqk version             # version and protocol version
qqk help                # usage
```

Internal code is split into libraries (`qqk_proto`, future `qqk_core`,
`qqk_client`, `qqk_daemon`, `qqk_ui`) so tests can link only what they need.
The executable is a thin dispatcher.

## Consequences

Positive:

- One artifact to install, package, version, and document.
- Daemon and client always share the same protocol support and version.
- systemd uses `ExecStart=/usr/bin/qqk daemon --foreground`.
- No `qqkd` vs `qqk` version skew.

Negative:

- The GUI binary contains daemon code (and vice versa) unless link-time
  optimization or separate libraries are used.
- Startup dispatch must avoid loading GUI libraries in headless mode.
- Command-line parsing must be stable and well documented.

## Alternatives considered

- **Separate `qqkd` daemon binary.** Rejected: two install artifacts and a
  second version to keep aligned; the user asked for `qqk`.
- **Bus/activation with a tiny launcher.** Rejected for v1: extra complexity
  without a clear user benefit.

## References

- [AGENTS.md](../../AGENTS.md) §0, §2
- [README.md](../../README.md)
