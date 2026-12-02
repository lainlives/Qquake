<!--
SPDX-FileCopyrightText: 2026 The Qquake Authors
SPDX-License-Identifier: GPL-3.0-only
-->

# ADR-0005: ANSI Snapshot Replay Plus Live PTY Stream

- **Status:** Accepted
- **Date:** 2026-12-02
- **Deciders:** Qquake maintainers
- **Related:** [AGENTS.md](../../AGENTS.md) §4.8–§4.9, [protocol.md](../protocol.md) §6.4, §10

## Context

When a client attaches, it needs the pane's scrollback, visible screen, cursor,
attributes, and terminal modes. Three broad options were considered:

1. Send a custom binary cell grid and apply it to a client-side screen model.
2. Send a canonical ANSI escape stream that reconstructs the pane.
3. Keep the client thin and send server-rendered images/deltas.

Qquake wants to reuse Konsole's renderer and terminal core in the reference
client, support a future independent Android client, and avoid inventing a
second terminal state model before the first release.

## Decision

The daemon remains authoritative. On attach, for each pane it sends:

- `snapshot_begin` metadata (size, history count, alternate-screen state,
  encoding);
- one or more binary `SNAPSHOT` frames containing a canonical ANSI replay;
- `snapshot_end`.

The canonical replay is a linear, silent reconstruction of scrollback row by
row followed by the visible screen, honoring wrapped-line properties. It
restores common SGR attributes and DEC modes, and strips bells, clipboard
writes, notifications, and title-writing sequences. The client feeds it into a
fresh emulation configured with the same size, history limit, and encoding.
After the snapshot, live PTY bytes arrive as binary `DATA` frames and are fed
to the same emulation.

If a client cannot reproduce server reflow or detects divergence, it
re-attaches and receives a fresh snapshot. There is no binary cell-grid patch
protocol in v1.

## Consequences

Positive:

- Reuses Konsole's emulation and rendering in the client.
- A future client only needs an ANSI parser/renderer, not Qquake-specific
  screen structs.
- Snapshots are inspectable and testable with standard terminal tools.
- Decouples the wire protocol from Konsole's internal `Character` layout.

Negative:

- Snapshot fidelity is the hardest correctness problem; uncommon modes and
  graphics protocols may be approximated.
- Client emulation behavior must match the server for reflow and attribute
  rendering.
- Full history replay at attach can be large; compression or history paging is
  future work.
- Snapshot generation needs a dedicated ANSI encoder (extending Konsole's
  decoder layer).

## Alternatives considered

- **Binary cell-grid snapshots and deltas.** Rejected for v1: requires a new
  client-side screen model and a custom renderer before reusing Konsole's.
- **Server-rendered images.** Rejected: bandwidth, accessibility, selection,
  and font/theme independence suffer.
- **Metadata-only attach with no history.** Rejected: violates the core
  requirement that clients see the same tabs and history.

## References

- [protocol.md](../protocol.md) §10
- [AGENTS.md](../../AGENTS.md) §4.9
