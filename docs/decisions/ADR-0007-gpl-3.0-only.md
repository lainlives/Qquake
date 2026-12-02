<!--
SPDX-FileCopyrightText: 2026 The Qquake Authors
SPDX-License-Identifier: GPL-3.0-only
-->

# ADR-0007: License Qquake Under GPL-3.0-only

- **Status:** Accepted
- **Date:** 2026-12-02
- **Deciders:** Qquake maintainers
- **Related:** [AGENTS.md](../../AGENTS.md) §9.6, [protocol.md](../protocol.md)

## Context

Qquake intends to reuse terminal-core code from Konsole and to study and
possibly adapt behavior from Yakuake.

- Konsole is licensed `GPL-2.0-or-later`.
- Yakuake files are offered as `GPL-2.0-only OR GPL-3.0-only OR
  LicenseRef-KDE-Accepted-GPL`.
- A combined work must satisfy every incorporated component's license.

Using Yakuake code under its GPL-2.0-only option would require the combined work
to remain GPLv2, which is incompatible with GPLv3-only code and with some
future dependencies. Using the GPLv3 option for Yakuake code and GPLv3 for
Konsole code (permitted by `GPL-2.0-or-later`) gives a consistent target.

## Decision

Qquake is licensed **GPL-3.0-only**.

- New Qquake files carry the GPL-3.0-only SPDX license identifier.
- Imported Konsole files keep their original `GPL-2.0-or-later` headers; the
  combined distribution is GPL-3.0-only as permitted by the "or later" clause.
- If Yakuake code is ever copied, it must be taken under its GPL-3.0-only
  option. GPL-2.0-only Yakuake code is not compatible and must not be copied.
- Branding, icons, and application metadata are not copied from upstream.
- Every vendored file records its upstream path and pinned commit.

This is an engineering decision, not legal advice. A maintainer review is
required before the first public release or App Store distribution.

## Consequences

Positive:

- Compatible with Konsole's GPL-2.0-or-later core.
- Compatible with Yakuake's GPL-3.0-only option.
- Strong patent and anti-tivoization terms for users.
- One license expression for Qquake-authored files.

Negative:

- The combined work cannot be distributed under GPLv2-only terms.
- Some corporate or app-store distribution policies may be incompatible.
- Vendored GPL-2.0-or-later files retain their original headers, so license
  scanners and downstream packagers need the REUSE metadata to understand the
  combined work.
- An Android client may need to comply with GPL source-distribution obligations.

## Alternatives considered

- **GPL-2.0-or-later.** Compatible with Konsole and Yakuake's GPL-2.0-only
  option, but gives up GPLv3 terms and conflicts with future GPLv3-only code.
- **GPL-3.0-or-later.** Compatible with Konsole, but cannot combine with
  Yakuake's GPL-3.0-only option without accepting "only" for that part; the
  combined work would effectively be GPL-3.0-only anyway.
- **Permissive license.** Impossible while reusing GPL terminal-core code.

## References

- [AGENTS.md](../../AGENTS.md) §9.6
- [LICENSES/GPL-3.0-only.txt](../../LICENSES/GPL-3.0-only.txt)
