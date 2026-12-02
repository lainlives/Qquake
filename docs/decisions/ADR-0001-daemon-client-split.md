<!--
SPDX-FileCopyrightText: 2026 The Qquake Authors
SPDX-License-Identifier: GPL-3.0-only
-->

# ADR-0001: Daemon/Client Split with Server-Authoritative State

- **Status:** Accepted
- **Date:** 2026-12-02
- **Deciders:** Qquake maintainers
- **Related:** [AGENTS.md](../../AGENTS.md) §4, [protocol.md](../protocol.md) §5–§7

## Context

Qquake must behave like a terminal emulator, a drop-down terminal, and a
multiplexer at the same time. Users expect shells to survive closing a window,
laptop sleep, SSH disconnects, and client crashes. Multiple clients must see the
same tabs and scrollback. Reimplementing state reconciliation in every client
would be expensive and would produce divergent terminal contents.

## Decision

A per-user daemon owns all session state:

- PTY creation, resizing, signalling, and reaping.
- Terminal emulation, screen state, and scrollback.
- Tabs, split layout, pane metadata, titles, and activity state.
- Serialization of snapshots for attaching clients.

Clients own rendering and input. They attach to a daemon, receive an
authoritative workspace snapshot plus per-pane terminal snapshots, then mirror
live output. Clients never spawn shells for remote sessions. Structural
mutations are requests; the daemon applies them and broadcasts the new state.

## Consequences

Positive:

- Sessions survive client disconnects and GUI restarts.
- One implementation of state transitions and authorization.
- Reconnecting is a fresh attach, not a merge protocol.
- A future Android client can be a thin renderer.

Negative:

- A daemon crash terminates PTY children; sessions do not survive daemon
  restart.
- Clients must mirror terminal emulation closely enough to render snapshots
  and live bytes.
- Snapshot fidelity and resynchronization are correctness-critical.
- The daemon is a single point of failure for all attached sessions.

## Alternatives considered

- **Peer-to-peer clients with CRDT/merge state.** Rejected: terminal streams are
  ordered, not mergeable; conflict handling would be fragile.
- **Each client owns its own PTY and shares metadata only.** Rejected: closing
  the owner client would kill the shell; history and screen would diverge.
- **A separate session server per tab.** Rejected: more processes, more sockets,
  and no simpler consistency model.

## References

- [AGENTS.md](../../AGENTS.md) §4.2, §4.6, §4.11
- [protocol.md](../protocol.md) §6, §7, §9
