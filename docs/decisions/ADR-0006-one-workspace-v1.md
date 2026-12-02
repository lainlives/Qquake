<!--
SPDX-FileCopyrightText: 2026 The Qquake Authors
SPDX-License-Identifier: GPL-3.0-only
-->

# ADR-0006: One Workspace per Daemon in v1

- **Status:** Accepted
- **Date:** 2026-12-02
- **Deciders:** Qquake maintainers
- **Related:** [AGENTS.md](../../AGENTS.md) §2, §4, [protocol.md](../protocol.md) §5.2

## Context

The first release needs a stable identity for "the thing a client attaches to."
A daemon could host one shared workspace, multiple named workspaces, or one
workspace per socket. The user's primary scenario is one daemon on the desktop
and one on a VPS, each with its own tabs and history.

Multiple workspaces add selection UI, lifecycle operations, persistence
semantics, and authorization scope. They are useful later (for example,
separate work and personal sessions) but are not needed to validate the core
architecture.

## Decision

In v1, each daemon hosts exactly one workspace with the fixed ID `main` and the
default display name `main`. A client attaches to `main`; `--workspace` and
unknown workspace IDs are rejected with `unknown_workspace`.

The protocol still carries a workspace ID in `hello`, `attach`, workspace
state, and all relevant events so a future multi-workspace implementation does
not require a doc-incompatible redesign. The `multi-workspace` capability is
reserved but not advertised or implemented in v1.

## Consequences

Positive:

- No workspace picker, creation/deletion API, or per-workspace isolation model
  in the first release.
- One state machine, one revision counter, one client fanout.
- Desktop and VPS daemons have a simple, predictable endpoint.

Negative:

- Users cannot run separate named session groups on one host in v1.
- The protocol has an unused workspace identifier that must be validated
  consistently.
- Adding multiple workspaces later requires lifecycle operations and possibly a
  minor protocol version bump.

## Alternatives considered

- **Multiple workspaces now (tmux-style sessions).** Rejected for v1 scope:
  delays the core daemon/client path.
- **One daemon per workspace, separate sockets.** Rejected: more service units,
  discovery complexity, and no shared connection limit.

## References

- [protocol.md](../protocol.md) §6.1, §6.2, §16
- [AGENTS.md](../../AGENTS.md) §4.14, §12
