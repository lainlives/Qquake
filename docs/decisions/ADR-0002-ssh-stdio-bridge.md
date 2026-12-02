<!--
SPDX-FileCopyrightText: 2026 The Qquake Authors
SPDX-License-Identifier: GPL-3.0-only
-->

# ADR-0002: SSH-Only Remote Transport Through a Bridge

- **Status:** Accepted
- **Date:** 2026-12-02
- **Deciders:** Qquake maintainers
- **Related:** [AGENTS.md](../../AGENTS.md) §4.4–§4.5, [protocol.md](../protocol.md) §2

## Context

Remote terminal access needs authentication, encryption, host verification, and
a usable path through NAT and firewalls. Building these correctly is a large
security surface. Users already have OpenSSH configured with keys, hardware
tokens, agents, `ProxyJump`, and `known_hosts`.

A direct `ssh host qqk daemon --stdio` would create a new daemon per SSH
connection, defeating shared state. The remote daemon must be long-lived and
independent of any one connection.

## Decision

- The daemon listens only on a local Unix stream socket.
- Remote access runs `ssh -T <target> qqk bridge`.
- `qqk bridge` connects the SSH process's stdin/stdout to the remote user's
  existing daemon socket. It does not parse frames.
- The remote daemon runs as a systemd user unit, normally with lingering.
- No Qquake TCP listener, password store, or custom cryptography exists in v1.
- The bridge writes a fixed preamble so the client can skip remote shell
  startup noise before framed protocol bytes.

## Consequences

Positive:

- Authentication and transport security are delegated to OpenSSH.
- Works through existing SSH configuration, bastions, and hardware keys.
- No inbound network port on the VPS.
- The same daemon can serve local and remote clients.

Negative:

- OpenSSH must be installed on the client and server.
- The remote command must be in the non-interactive SSH `PATH`, and remote
  shell startup files must not write to stdout after the preamble.
- GUI connections require non-interactive authentication (`BatchMode=yes`);
  first-time host-key and key setup must happen in a normal terminal.
- An Android client must embed or provide an SSH implementation.

## Alternatives considered

- **TLS/TCP listener with Qquake authentication.** Rejected for v1: new attack
  surface, certificate/password UX, and no benefit over SSH.
- **libssh.** Rejected: bypasses the system SSH agent/config/ProxyJump behavior
  users already rely on and adds a library dependency.
- **WireGuard/Tailscale plus a plain socket.** Rejected: an extra network layer
  users must install and manage; SSH is already the common denominator.

## References

- [protocol.md](../protocol.md) §2.2
- [AGENTS.md](../../AGENTS.md) §4.15
