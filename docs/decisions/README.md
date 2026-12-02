<!--
SPDX-FileCopyrightText: 2026 The Qquake Authors
SPDX-License-Identifier: GPL-3.0-only
-->

# Architecture Decision Records

| ADR | Title | Status |
| --- | --- | --- |
| [ADR-0001](ADR-0001-daemon-client-split.md) | Daemon/client split with server-authoritative state | Accepted |
| [ADR-0002](ADR-0002-ssh-stdio-bridge.md) | SSH-only remote transport through a bridge | Accepted |
| [ADR-0003](ADR-0003-single-binary.md) | One installed binary, `qqk` | Accepted |
| [ADR-0004](ADR-0004-konsole-core-reuse.md) | Reuse and vendor the Konsole terminal core | Accepted |
| [ADR-0005](ADR-0005-ansi-snapshot-replay.md) | ANSI snapshot replay plus live PTY stream | Accepted |
| [ADR-0006](ADR-0006-one-workspace-v1.md) | One workspace per daemon in v1 | Accepted |
| [ADR-0007](ADR-0007-gpl-3.0-only.md) | License Qquake under GPL-3.0-only | Accepted |

Pending decisions are tracked in [AGENTS.md](../../AGENTS.md) §12.

## Format

Each ADR records:

- **Status:** Proposed, Accepted, Superseded, or Rejected.
- **Context:** the forces and constraints.
- **Decision:** what was chosen.
- **Consequences:** positive and negative outcomes.
- **Alternatives:** options considered and why they were rejected.

To change an accepted decision, add a new ADR that supersedes it. Do not rewrite
history in place.
