<!--
SPDX-FileCopyrightText: 2026 The Qquake Authors
SPDX-License-Identifier: GPL-3.0-only
-->

# ADR-0004: Reuse and Vendor the Konsole Terminal Core

- **Status:** Accepted
- **Date:** 2026-12-02
- **Deciders:** Qquake maintainers
- **Related:** [AGENTS.md](../../AGENTS.md) §4.10, §5

## Context

A terminal emulator's VT parser, screen model, scrollback, character widths,
keyboard translation, color handling, and PTY integration are large,
security-sensitive, and full of compatibility edge cases. Reimplementing them
would delay the product and reproduce years of bug fixes. The existing
`../konsole/` checkout is a mature Qt6/KF6 implementation.

However, Konsole's `konsoleprivate` library is an internal, uninstalled target
with no stable ABI. Linking against a distro copy is not viable for a product
that must control its own daemon behavior.

## Decision

Reuse a pinned subset of Konsole's terminal core, vendored into
`third_party/konsole-core/`:

- `Emulation`, `Vt102Emulation`
- `Screen`, `ScreenWindow`
- `HistoryScroll*`, `HistoryType*`
- `Character*`
- `Pty`
- `Profile` reader/writer
- `ColorScheme`
- `KeyboardTranslator`
- `ProcessInfo` / `UnixProcessInfo`

Rules:

- Pin the upstream commit in `docs/upstream-konsole.md`.
- Preserve upstream SPDX headers and copyright notices.
- Keep local changes as small, marked patches.
- Prefer adapters in `src/terminal/` over editing imported files.
- Use a developer-only `QQK_KONSOLE_SOURCE_DIR` build option during bootstrap;
  release builds use the vendored copy.
- Do not link a system-installed `konsoleprivate`.
- Do not import Konsole's application UI, KXmlGui menus, KParts plumbing, or
  branding.

## Consequences

Positive:

- Mature terminal behavior from day one.
- Shared implementation between daemon and reference client.
- Upstream compatibility work remains possible.

Negative:

- Vendor sync work on every upstream security or VT fix.
- GPL obligations and attribution requirements.
- Some Konsole classes assume Qt/KF6 and need a headless audit.
- The vendored core must be tested independently in Qquake's CI.

## Alternatives considered

- **Link system `konsoleprivate`.** Rejected: no stable ABI, headers not
  installed, distribution variance.
- **Use KonsolePart/KParts.** Rejected: a part spawns a local terminal and is
  tied to a widget application; the daemon must be headless and protocol-owned.
- **Write a VT emulator from scratch.** Rejected: too large and risky for v1.

## References

- [AGENTS.md](../../AGENTS.md) §4.10, §5.6
- [protocol.md](../protocol.md) §10
