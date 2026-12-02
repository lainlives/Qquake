# Qquake — Project Handbook and Agent Instructions

**Status:** M2 complete. The daemon and desktop client support tabs, split
panes, canonical snapshots, input, resize, scrollback, search, copy/paste,
profiles, color schemes, and keyboard layouts. M3 is next.
**Product binary:** `qqk`
**Canonical repository:** this directory (`Qquake/`), private GitHub repo `lainlives/Qquake`.
**Upstream reference checkouts:** `../konsole/` and `../yakuake/` (read-only).
**Last updated:** 2026-12-02

This file is the operating manual for every agent working on Qquake. Read it
before planning or editing. When architecture, protocol, or repository policy
changes, update this file in the same change.

---

## 0. Read This First

1. Qquake is a **network-transparent terminal emulator and multiplexer**: a
   Konsole-class local terminal, a Yakuake-class drop-down window, and a
   tmux-class persistent session server in one product.
2. The **daemon owns the sessions**: PTYs, terminal emulation, tab/layout
   state, and scrollback. Clients are renderers and input sources. A client
   crash or disconnect must never kill a session.
3. There is **one installed executable: `qqk`**. The daemon is
   `qqk daemon`; the SSH relay is `qqk bridge`; the GUI is `qqk`. Do not add a
   `qqkd` binary without an explicit decision in this file.
4. **Remote access is SSH-only.** Qquake authenticates with the user's existing
   OpenSSH setup. There is no Qquake TCP listener, no custom password store,
   and no custom cryptography in v1.
5. **Any wire change is a protocol change.** Update `docs/protocol.md`, bump
   the protocol version, update golden fixtures, and add a changelog entry
   before or with the code. Never change framing or message semantics silently.
6. `../konsole/` and `../yakuake/` are **read-only upstream checkouts**.
   Never edit, format, build-clean, or commit inside them. Qquake lives only in
   this repository.
7. Commits and pushes are allowed **only** inside this repository
   (`Qquake/`). Never force-push.

---

## 1. What Qquake Is

### 1.1 Product statement

Qquake is a terminal emulator with the feature set of Konsole, extended with
Yakuake-style drop-down behavior, backed by a headless daemon that can run
locally or on a remote host. The daemon keeps tabs, pane layouts, processes,
and scrollback alive. Any authorized client can attach and see the same
workspace; a desktop client can be the primary drop-down terminal while a
second client attaches over SSH to a VPS daemon and immediately sees that
daemon's tabs and history.

The user-visible result replaces three separate tools:

| Replaced tool | Qquake capability |
| --- | --- |
| Yakuake | Drop-down terminal, global shortcut, per-screen geometry, keep-above |
| tmux | Persistent sessions, tabs/splits, detach/reattach, shared scrollback |
| ssh + terminal | Remote attach through the system OpenSSH client, no extra port |

### 1.2 Primary user stories

- **Desktop daily driver.** A daemon starts at login. `qqk` opens (or focuses)
  the drop-down window. `F12` toggles it. Closing the window does not kill
  shells.
- **Remote workspace.** `qqk connect vps` opens a window bound to the daemon on
  the VPS. The window populates with the VPS daemon's current tabs, pane
  layout, and per-pane history.
- **Multiple clients.** Desktop, laptop, and (later) Android attach to the same
  daemon. Structural state is synchronized; each client keeps its own theme,
  font, window geometry, and scroll position.
- **No tmux tax.** Users get tabs, splits, scrollback, copy/search, profiles,
  color schemes, and keyboard handling directly, without nesting inside tmux.
- **Offline resilience.** Network loss detaches a client; the daemon and its
  shells keep running. Reconnect performs a fresh snapshot.

### 1.3 v1 scope

- Linux desktop client (Wayland first, X11 supported).
- Headless daemon on Linux, systemd user unit, one workspace per daemon.
- Local Unix-socket transport with auto-discovery and optional auto-start.
- Remote transport through `ssh -T <host> qqk bridge`.
- Tabs, split panes, per-pane PTY, scrollback replay, detach/reattach.
- Konsole-compatible profiles, color schemes, and keyboard layouts where
  practical.
- Drop-down mode with global shortcut and multi-monitor geometry.
- Protocol with version negotiation, snapshots, live output, input, resize,
  and structural events.

### 1.4 Non-goals for v1

- Windows or macOS daemon/client.
- A Qquake TCP/TLS listener.
- Web client.
- File transfer (use `scp`/`sftp`).
- Shell integration beyond what Konsole provides.
- Android client (design the protocol so it is possible later; do not block v1
  on it).
- Reimplementing SSH. OpenSSH is the authentication and transport layer.

---

## 2. Names and Identifiers

These are current decisions. Change them only with a documented decision.

| Item | Value |
| --- | --- |
| Product name | Qquake |
| Installed binary | `qqk` |
| Daemon invocation | `qqk daemon` |
| SSH stdio relay | `qqk bridge` |
| GUI invocation | `qqk` / `qqk connect <target>` |
| Desktop application ID | `io.github.lainlives.Qquake` (provisional) |
| D-Bus control interface | `io.github.lainlives.Qquake.Control` (optional, later) |
| Config file | `$XDG_CONFIG_HOME/qqk/qqkrc` |
| Data directory | `$XDG_DATA_HOME/qqk/` |
| State directory | `$XDG_STATE_HOME/qqk/` |
| Runtime directory | `$XDG_RUNTIME_DIR/qqk/` |
| Local socket | `$XDG_RUNTIME_DIR/qqk/daemon.sock` |
| Socket override | `QQK_SOCKET` environment variable or `--socket <path>` |
| systemd units | `qqk.service` (user unit); `qqk.socket` later |
| License | GPL-3.0-only (see §9.6) |

**Path-length rule:** Unix socket paths are limited to roughly 108 bytes. Use
`$XDG_RUNTIME_DIR/qqk/daemon.sock`; if that exceeds 100 bytes, fail with a
clear error and tell the user to set `QQK_SOCKET` to a shorter path. Do not
silently fall back to `/tmp`.

---

## 3. Workspace Topology

The working directory is a workspace containing three independent Git
checkouts:

| Path | What it is | Agent policy |
| --- | --- | --- |
| `konsole/` | Upstream KDE Konsole source, Qt6/KF6. Reference and source of the terminal core. | **Read-only.** Never modify, commit, or push. Do not run destructive build commands that write into the source tree. |
| `yakuake/` | Upstream KDE Yakuake source, Qt6/KF6/KWayland. Reference for drop-down behavior. | **Read-only.** Never modify, commit, or push. |
| `Qquake/` | The Qquake product repository and the top level of the Git repo. | **Writable.** Build here, commit here, push here. |

Relative paths from this handbook: upstream is `../konsole/` and
`../yakuake/`; the product root is `.` (this directory).

### 3.1 Current repository state

```
Qquake/
├── AGENTS.md
├── CMakeLists.txt
├── CMakePresets.json
├── README.md
├── REUSE.toml
├── LICENSES/
│   ├── GPL-2.0-or-later.txt
│   └── GPL-3.0-only.txt
├── docs/
│   ├── protocol.md
│   ├── upstream-konsole.md
│   └── decisions/                 # ADR-0001 ... ADR-0007
├── data/
│   ├── color-schemes/             # bundled QquakeDark
│   ├── keyboard-layouts/          # bundled default keytab
│   └── systemd/                   # qqk.service
├── src/
│   ├── main.cpp                   # qqk command dispatch
│   ├── bridge/                    # stdin/stdout ↔ socket relay
│   ├── cli/                       # doctor and CLI helpers
│   ├── client/                    # daemon connection and client mirror
│   ├── core/                      # pane, workspace, terminal model, snapshots
│   ├── daemon/                    # Unix server, client connections, logging
│   ├── proto/                     # frames, JSON messages, version
│   └── ui/                        # main window, terminal view, GUI entry
├── third_party/
│   └── konsole-core/              # pinned terminal core + compatibility stubs
├── tests/
│   ├── integration/               # daemon, client, resize, reattach, bridge
│   ├── protocol/                  # frame codec and golden fixture
│   ├── ui/                        # offscreen terminal-view rendering/input
│   └── unit/                      # ULID, sanitizer, terminal-model replay
├── tools/
│   └── check_docs.py
├── .github/workflows/ci.yml
└── .clang-format
```

M2 currently provides the headless daemon, canonical ANSI snapshots from a
vendored Konsole `Vt102Emulation`/`Screen` model, a tabbed/split Qt client, and a
custom QPainter terminal renderer with search, copy/paste, scrollback,
profiles, color schemes, and keyboard layouts. The drop-down window is M3.

### 3.2 Target repository layout

Create directories only when the corresponding milestone needs them.

```
Qquake/
├── AGENTS.md
├── CMakeLists.txt
├── CMakePresets.json
├── README.md
├── LICENSES/
├── cmake/
├── docs/
│   ├── protocol.md             # normative wire specification
│   ├── architecture.md         # component and data-flow detail
│   ├── upstream-konsole.md     # pinned upstream SHA, imported files, sync notes
│   ├── upstream-yakuake.md     # behaviors studied, files not copied
│   └── decisions/              # ADR-NNNN-*.md
├── src/
│   ├── main.cpp                # single entry point, subcommand dispatch
│   ├── cli/                    # option parsing and command handlers
│   ├── proto/                  # framing, JSON schema, versioning, errors
│   ├── core/                   # workspace, tab, layout, pane, profile models
│   ├── daemon/                 # Unix server, fanout, bridge, systemd, persistence
│   ├── client/                 # connection, mirror, reconnect, state sync
│   ├── terminal/               # Konsole-core adapter, ANSI snapshot encoder
│   ├── ui/                     # main window, tab bar, terminal view, settings
│   ├── ui/dropdown/            # drop-down window, shortcut, screen tracking
│   └── platform/               # Wayland/X11, notifications, single instance
├── data/
│   ├── systemd/                # qqk.service, qqk.socket
│   ├── desktop/                # .desktop, appdata, notifyrc
│   ├── icons/
│   ├── profiles/
│   ├── color-schemes/
│   ├── keyboard-layouts/
│   └── layouts/                # saved UI layout presets
├── tests/
│   ├── unit/
│   ├── protocol/               # golden frames and fuzz corpus
│   ├── integration/            # daemon + client over a temporary socket
│   └── manual/                 # terminal-rendering and drop-down checklists
├── third_party/
│   └── konsole-core/           # vendored GPL core, pinned and attributed
└── tools/                      # qqk-proto-dump, vendor-konsole-core, dev helpers
```

### 3.3 Source-of-truth rules

- `docs/protocol.md` is normative for the wire.
- `docs/decisions/` records why, not what. The code records what.
- This file records agent policy and the current state ledger.
- README is for users/builders; do not duplicate protocol details there.

---

## 4. Architecture

### 4.1 Component diagram

```
┌───────────────────────────── qqk GUI client ─────────────────────────────┐
│ tab/pane widgets · terminal renderer · input encoding · settings · tray  │
│ local mirror of workspace structure and per-pane emulation                │
└───────────────┬───────────────────────────────────────────┬──────────────┘
                │ framed protocol                           │ framed protocol
                │ Unix SOCK_STREAM                          │ over SSH stdio
                ▼                                           ▼
     $XDG_RUNTIME_DIR/qqk/daemon.sock          ssh -T host qqk bridge
                │                                           │
                │                                           ▼
                │                              remote daemon socket
                ▼                                           │
┌──────────────────────────── qqk daemon ───────────────────┴──────────────┐
│ workspace model: tabs → layout tree → panes                              │
│ pane: PTY master/slave + Konsole emulation + history + process metadata  │
│ fanout to clients · authorization · snapshots · systemd notify           │
└──────────────────────────────────────────────────────────────────────────┘
```

### 4.2 Daemon responsibilities (`qqk daemon`)

The daemon is the only component that owns a PTY or a terminal process.

- Create, resize, signal, and reap PTY children.
- Feed PTY output into a Konsole-derived emulation (`Vt102Emulation`,
  `Screen`, `HistoryScroll`).
- Maintain the authoritative workspace: tabs, split tree, pane metadata,
  titles, current working directory, activity/bell state.
- Serialize canonical snapshots for attaching clients.
- Fan out live output and structural events to all attached clients.
- Enforce authorization and validate every client-supplied field.
- Persist configuration and optional scrollback metadata.
- Run headless: no `QWidget`, no display connection, no GUI toolkit window.
- Provide a systemd user service lifecycle. M1 ships `Type=simple`; `sd_notify`
  and `Type=notify` are later work.

The daemon must be usable with `QT_QPA_PLATFORM=offscreen` and without
`DISPLAY`/`WAYLAND_DISPLAY`.

### 4.3 Client responsibilities (`qqk`)

- Connect to a daemon (local by default, remote with `connect`).
- Perform protocol handshake and attach.
- Render the workspace: tab bar, split layout, terminal grids, scrollbars.
- Maintain a local emulation per pane, fed by the canonical snapshot and then
  by live PTY bytes.
- Encode keyboard, mouse, and paste input into terminal byte sequences using
  the local keyboard translator and emulation modes.
- Keep view-local state: window geometry, theme, font, scroll position,
  selection, search state, notification preferences.
- Reconnect with backoff and re-attach after transport loss.
- Never spawn shells for remote sessions. Only the daemon spawns processes.
- In local mode, may auto-start the daemon if the socket is absent.

### 4.4 The bridge (`qqk bridge`)

`qqk bridge` is a dumb, bidirectional relay:

```
stdin/stdout  ←→  Unix socket to the user's daemon
```

- It is a dumb, bidirectional relay for protocol frames, with one exception: on
  a remote/stdio transport it writes a fixed preamble before relaying so the
  client can skip remote shell startup noise (see `docs/protocol.md` §2.2).
- It never writes logs to stdout; stdout is protocol only. Diagnostics go to
  stderr.
- It connects to `$QQK_SOCKET` or the default socket.
- If the socket is absent, it may auto-start `qqk daemon --detach` (default),
  unless `--no-spawn` is given. Prefer `systemctl --user start qqk.service`
  when the unit is installed, then fall back to direct spawn. A singleton lock
  in the daemon prevents duplicates. Wait for the socket with a bounded
  timeout.
- It exits when either side reaches EOF. It is restarted by a new SSH
  connection; the client handles reconnection.
- It is the only command a remote `ssh` invocation needs:
  `ssh -T -- user@host qqk bridge`.

This indirection is mandatory: a plain `ssh host qqk daemon --stdio` would
create a fresh daemon per SSH connection and destroy state sharing. The bridge
connects every SSH session to the one long-running daemon.

### 4.5 Remote transport rules

- Use the system `ssh` executable, not libssh, so the user's `~/.ssh/config`,
  agent, hardware keys, `known_hosts`, ProxyJump, and 2FA keep working.
- Command shape: `ssh -T -o BatchMode=yes -o RequestTTY=no -- <target> qqk bridge`.
- `BatchMode=yes` is the default for the GUI because stdin/stdout carry a
  binary protocol and cannot host an interactive password prompt. First-time
  host-key acceptance and key installation happen outside the GUI
  (`ssh <target> qqk version` in a normal terminal).
- Do not allocate a TTY (`-tt`); it would corrupt the protocol stream.
- Do not pass secrets on the command line or environment.
- Optional keepalives (`ServerAliveInterval=15`, `ServerAliveCountMax=3`) are
  allowed and should be configurable.
- The remote daemon must run as the logged-in user, normally as a systemd user
  unit with `loginctl enable-linger` so it survives logout.
- The remote command resolves through the non-interactive SSH `PATH`. Install
  `qqk` in a standard location (`/usr/bin`, `/usr/local/bin`) or configure an
  absolute remote command such as `/home/user/.local/bin/qqk bridge`. GUI
  errors must surface the remote stderr, not just "connection failed".
- Remote shell startup files MUST NOT write to stdout. The bridge writes a
  fixed preamble before protocol frames so the client can skip login banners
  printed before it; output after the preamble is a protocol error. Document
  `ForceCommand`/clean-rc workarounds for unusual hosts.
- No Qquake network listener exists. If a future version adds one, it requires
  a new ADR, a threat model, TLS or Noise, and a protocol major bump.

### 4.6 State ownership matrix

"Shared" means the daemon is authoritative and all clients converge. "Local"
means each client may differ.

| State | Owner | Notes |
| --- | --- | --- |
| PTY processes, PIDs, exit status | Shared (daemon) | Clients never spawn remote shells |
| Tab set, order, user titles | Shared (daemon) | Revisioned structural state |
| Split tree and split ratios | Shared (daemon) | Layout tree with stable node IDs |
| Active tab and active pane | Shared (daemon) | Last writer wins in v1; see §4.7 |
| Per-pane screen, cursor, modes | Shared (daemon) | Mirrored by clients for rendering |
| Per-pane scrollback | Shared (daemon) | Replayed at attach; history limit is per pane |
| Pane title, cwd, process, activity, bell | Shared (daemon) | Metadata events |
| Font, color scheme, opacity, blur | Local (client) | Per-device appearance |
| Window and drop-down geometry | Local (client) | Per-screen, per-device |
| Scroll position, selection, search | Local (client) | View state |
| Keyboard layout and key bindings | Local (client) | Input is encoded client-side |
| Tab bar position, compact mode | Local (client) | View preference |
| Session profiles (program, argv, env) | Shared (daemon) | Server-side execution policy |
| View profiles (font, colors) | Local (client) | Client-side appearance |

**Rationale:** a shared active tab is the tmux model and keeps tab titles,
input focus, and "what everyone sees" deterministic. Per-client viewports
(scroll, selection) remain independent. If per-client active tabs are added
later, that is a protocol and UX decision, not an implementation detail.

### 4.7 Synchronization and conflict rules

- The daemon serializes all mutations on one event loop. There are no
  concurrent writers to workspace state.
- Structural changes broadcast a full `workspace_state` event. Clients replace
  their structural model; they do not apply speculative local mutations.
- Every workspace state carries a monotonically increasing `revision`. A
  client that sees an unexpected revision requests a fresh state or re-attach.
- Active tab/pane changes are last-writer-wins and are broadcast.
- Input bytes from any control client are accepted and written to the target
  PTY. The daemon does not implement per-keystroke arbitration in v1; clients
  are expected to be used by one person. A future exclusive-input lock is a
  protocol feature, not a hidden behavior.
- View-only clients may not mutate structure or send input.
- If two clients resize concurrently, the daemon applies the configured size
  policy over the current set of attached control clients and broadcasts the
  resulting pane sizes.
- Clients never "fix up" shared state locally. If the mirror and server
  disagree, the server wins and the client resyncs.

### 4.8 Connection lifecycle

1. Client opens transport (Unix socket or SSH + bridge).
2. `hello` / response: negotiate protocol major/minor and capabilities.
3. `attach`: select workspace, declare role (`control` or `view`), declare the
   client's terminal grid size.
4. Server sends `workspace_state` (tabs, panes, layout, active IDs).
5. For each pane, server sends `snapshot_begin`, binary snapshot chunks,
   `snapshot_end`. The snapshot contains history plus the current screen as a
   silent ANSI replay.
6. Server sends `ready`. Live output frames may follow immediately.
7. Client sends binary `input` frames, resize requests, and control commands.
8. On transport loss, the client reconnects and repeats from step 1. The
   daemon keeps all state.
9. `detach` is a clean client-initiated close. `server_shutdown` announces
   daemon termination; clients show a clear status and may reconnect later.

### 4.9 Snapshot model (summary)

The daemon generates a canonical, self-contained ANSI replay of each pane:

- Full terminal reset at the start.
- Scrollback lines in order, followed by the current screen.
- SGR attributes, wide/combining characters, scroll region, cursor position,
  alternate-screen state, and common DEC private modes restored.
- Clipboard-writing, bell, and notification escape sequences are stripped.
- Snapshot bytes are delivered in binary frames and fed to the client's
  emulation exactly like terminal output, but they are marked as a snapshot so
  the client can suppress bells/notifications during replay.
- The server serializes snapshot generation with output fanout so no live
  bytes interleave inside a pane snapshot.

The daemon now generates this replay from Konsole's headless screen model
(`Vt102Emulation`/`Screen`) through `src/core/ansidecoder.*`. The old M1
captured-output replay is gone.

The full normative rules are in `docs/protocol.md`.

### 4.10 Terminal core strategy

Do **not** reimplement VT parsing, screen storage, or PTY handling from
scratch. Reuse the Konsole core under GPL-3.0-compatible terms.

Plan:

1. **M1 (done):** vendor Konsole's Linux `Pty` wrapper into
   `third_party/konsole-core/` with a pinned SHA. The daemon uses it headless.
2. **M2 (core done):** vendor `Emulation`/`Vt102Emulation`,
   `Screen`/`ScreenWindow`, characters, decoders, and keyboard translation;
   replace raw-output replay with the canonical ANSI encoder. The remaining
   M2 work is the tab/split UI and profile import.
3. **Never** link against a distro-installed `konsoleprivate`: it is not a
   stable public ABI, headers are not installed, and behavior varies by
   version.
4. Keep Qquake-specific changes to the core in small, clearly marked patches
   so upstream syncs stay possible. Prefer adapters in `src/terminal/` over
   editing imported files.
5. The client renders with the same core through `TerminalModel` and a
   Qquake-specific `TerminalView` built on `ScreenWindow`. Konsole's full
   `TerminalDisplay` widget is not imported yet.

Reuse map:

| Need | Konsole component |
| --- | --- |
| VT/xterm emulation | `Emulation`, `Vt102Emulation` |
| Character grid, scroll region, selection | `Screen`, `ScreenWindow`, `Character` |
| Scrollback | `HistoryScroll*`, `HistoryType*` |
| PTY process | `Pty` (wraps `KPtyProcess`) |
| Process/cwd metadata | `ProcessInfo`, `UnixProcessInfo`, `SSHProcessInfo` |
| Profiles | `Profile`, `ProfileReader`, `ProfileWriter`, `ProfileManager` |
| Color schemes | `ColorScheme`, `ColorSchemeManager` |
| Keyboard translation | `KeyboardTranslator*`, `KittyKeyMap` |
| URL/file/hotspot detection | `filterHotSpots/` |
| Terminal rendering | `terminalDisplay/` |
| Tabs/splits | `ViewManager`, `ViewSplitter`, `ViewContainer` (concepts, may reimplement) |
| Embedding | `Part` (KParts) — not required for Qquake |

Do not import Konsole application-only pieces (menus, KXmlGui windows,
configuration dialogs) into the daemon.

### 4.11 Failure semantics

- **Client crash/disconnect:** sessions survive. The daemon logs the detach and
  keeps the pane state. Other clients continue.
- **Network loss:** client reconnects with exponential backoff (1 s, 2 s, 4 s,
  ... capped at 30 s). A manual cancel stops retries.
- **Daemon crash/restart:** PTY children terminate when their master closes.
  Running shells cannot be resurrected. Persist workspace metadata and,
  optionally, scrollback, but do not claim session survival across daemon
  restart.
- **systemd stop:** send SIGTERM/SIGHUP to children, close PTYs, flush state,
  exit within `TimeoutStopSec`. Do not leave orphaned processes in the
  service cgroup.
- **Slow client:** bounded per-client output queue. On overflow, drop the
  client into `resync_required` and disconnect if it cannot recover. Never let
  one client block the daemon or other clients.
- **Malformed frame:** close the connection after logging a protocol error.
  No partial state mutation.
- **Version mismatch:** refuse attach with `protocol_mismatch`; do not attempt
  best-effort translation across majors.

### 4.12 Security model

- Daemon runs as the invoking user, never as root.
- Local socket directory mode `0700`, socket mode `0600`.
- On Linux, verify `SO_PEERCRED` UID equals the daemon UID. Reject others.
- Remote authorization is OpenSSH's job. Qquake does not implement passwords,
  key storage, or host-key verification.
- All protocol input is untrusted: validate lengths, JSON types, ranges, IDs,
  and paths. Clamp terminal sizes (for example columns 1–1000, rows 1–1000)
  and history limits.
- Never pass client strings to a shell. Spawn with `QProcess`/`Pty` argv
  arrays. Profile `program` and `arguments` are explicit fields.
- Client-supplied `cwd` must be absolute and must not escape a configured
  allowlist if one is enabled.
- Terminal output is untrusted data. Never execute it, never auto-open URLs,
  and treat OSC 8 links as display-only until the user clicks.
- OSC 52 clipboard writes are disabled by default. If enabled, cap size and
  require confirmation.
- Strip dangerous sequences from snapshots (bell, clipboard, notifications).
- Rate-limit structural mutations per client and log them at info level with
  client ID and operation.
- No secrets in the repository, logs, or command lines.

### 4.13 Threading and I/O model

- Daemon: one main event loop; non-blocking PTY masters integrated with
  `QSocketNotifier`; per-connection buffered readers/writers; no blocking I/O.
- Client: GUI thread owns the connection and mirror; terminal emulation runs
  in the GUI thread initially. If profiling shows a problem, move parsing to a
  worker with a clear ownership boundary, not ad hoc locks.
- Use Qt signals/slots for cross-object notifications. Avoid shared mutable
  state between threads.
- Coalesce small PTY writes in the client-to-server direction only if
  profiling justifies it; keyboard latency is the priority.
- Coalesce server-to-client output per pane with a short timer (for example
  5–16 ms) to reduce framing overhead without harming interactivity.

### 4.14 Deployment topology

The intended deployment has one daemon per host and any number of clients:

```
Desktop host                                      VPS host
┌──────────────────────┐                 ┌──────────────────────┐
│ qqk daemon           │                 │ qqk daemon           │
│ workspace: main      │                 │ workspace: main      │
│ tabs · panes · PTYs  │                 │ tabs · panes · PTYs  │
└──────────┬───────────┘                 └──────────┬───────────┘
           │ Unix socket                            │ Unix socket
┌──────────┴───────────┐                 ┌──────────┴───────────┐
│ qqk GUI (dropdown)   │                 │ qqk bridge           │
│ primary terminal     │◀── ssh -T ──────│ (per SSH connection) │
└──────────────────────┘                 └──────────────────────┘
```

- The desktop client attaches to the desktop daemon by default. It is the
  primary drop-down terminal.
- `qqk connect vps` starts a second GUI instance bound to the VPS daemon. That
  window shows the VPS daemon's tabs and history; it does not open a local
  shell.
- The VPS daemon runs as a systemd user service with lingering enabled so it
  survives logout and SSH disconnects.
- A future Android client speaks the same protocol through an SSH library or an
  approved transport; it is not a special server mode.

### 4.15 systemd units

Ship `qqk.service` as a user unit in `data/systemd/` now. `qqk.socket` is
documented for a later release; do not install it until socket activation is
implemented. The exact hardening options should be conservative because the
daemon intentionally spawns arbitrary user shells.

`qqk.service`:

```ini
[Unit]
Description=Qquake terminal daemon
Documentation=man:qqk(1)
After=default.target

[Service]
Type=simple
ExecStart=/usr/bin/qqk daemon --foreground
Restart=on-failure
RestartSec=2
TimeoutStopSec=15
KillMode=mixed

# Do NOT add NoNewPrivileges=yes: it breaks sudo and other setuid tools that
# users legitimately run inside their terminal sessions. Likewise, ProtectHome
# and ProtectSystem settings break shells, builds, and package managers.
# This service intentionally runs arbitrary user processes.

[Install]
WantedBy=default.target
```

`qqk.socket` (optional, for socket activation):

```ini
[Unit]
Description=Qquake terminal daemon socket

[Socket]
ListenStream=%t/qqk/daemon.sock
SocketMode=0600
DirectoryMode=0700
Service=qqk.service

[Install]
WantedBy=sockets.target
```

Rules:

- Prefer the user service for v1; the daemon creates and owns its socket. If
  socket activation is enabled, the daemon MUST accept the inherited listening
  file descriptor (`sd_listen_fds`) and MUST NOT unlink or recreate the socket.
- M1 ships `Type=simple`. Add `sd_notify` support and switch to `Type=notify`
  when watchdog/startup readiness is implemented.
- `qqk.socket` is not installed yet: socket activation is not implemented in
  M1. Do not enable the socket unit until `sd_listen_fds` handling exists.
- Do not run the daemon as root. On a VPS, enable lingering:
  `loginctl enable-linger "$USER"`.
- A daemon restart terminates PTY children. Do not advertise session survival
  across daemon restarts; only across client disconnects.
- The GUI/dropdown client is not a systemd service. Start it from the desktop
  autostart directory; the daemon unit is independent so the GUI can restart
  without killing shells.

---

## 5. Konsole Source Map (`../konsole/`)

Konsole is the upstream terminal core and feature reference. This section is a
navigation aid, not a promise that every file is reused.

### 5.1 Top level

```
konsole/
├── CMakeLists.txt        # Qt 6.6+, KF6 6.12+, C++20, ICU, optional DBus/libssh/X11
├── CMakePresets.json     # upstream build presets
├── BUILD.md              # dependency install and build steps
├── README.md             # upstream directory overview
├── src/                  # terminal core, app, widgets, tests
├── data/                 # color schemes, keyboard layouts, icons, konsolerc, layouts
├── desktop/              # .desktop files, appdata, notifyrc, KXmlGui rc files
├── doc/                  # user/developer docs and the Konsole manual
├── po/                   # translations
├── tests/                # manual terminal test cases (not the unit suite)
├── tools/                # konsoleprofile, uni2characterwidth
├── LICENSES/             # SPDX license texts
└── .git/                 # upstream history; never commit here
```

### 5.2 `src/` directory map

| Path | Contents | Relevance to Qquake |
| --- | --- | --- |
| `src/*.cpp/.h` | Application bootstrap, MainWindow, Part, ViewManager, Emulation, Screen, ScreenWindow, Pty, process info, dialogs, key maps | Primary reuse and architecture reference |
| `src/session/` | `Session`, `SessionController`, `SessionManager`, `SessionGroup`, `SessionListModel`, `SessionTask`, `SessionDisplayConnection` | Session lifecycle and PTY↔emulation binding; `Session` is headless-capable |
| `src/terminalDisplay/` | `TerminalDisplay`, `TerminalPainter`, `TerminalFonts`, `TerminalColor`, `TerminalScrollBar`, `TerminalBell`, `extras/` | Client rendering; may be reused or wrapped |
| `src/widgets/` | `ViewSplitter`, `ViewContainer`, `TerminalHeaderBar`, `DetachableTabBar`, `IncrementalSearchBar`, profile editing pages, print manager, accessibility | Tab/split UI concepts and search/accessibility |
| `src/history/` | Abstract `HistoryScroll`, file/none implementations, `compact/` | Scrollback storage and replay source |
| `src/characters/` | `Character`, `CharacterColor`, `CharacterWidth`, `ExtendedCharTable`, `Hangul`, `LineBlockCharacters` | Cell model, wide/combining characters |
| `src/decoders/` | `PlainTextDecoder`, `HTMLDecoder`, `TerminalCharacterDecoder` | Snapshot encoder base; add an ANSI decoder in Qquake |
| `src/colorscheme/` | `ColorScheme`, manager, editor, wallpaper, HSLuv | Theme import/export and rendering |
| `src/profile/` | `Profile`, reader/writer, manager, model, command parser | Session profiles and Konsole profile compatibility |
| `src/keyboardtranslator/` | `KeyboardTranslator`, manager, reader/writer | Key sequence translation |
| `src/settings/` | KConfigXT `konsole.kcfg`, settings pages | Configuration patterns; do not copy the whole dialog |
| `src/searchtabs/` | Cross-tab search UI/model | Feature parity reference |
| `src/filterHotSpots/` | URL/file/color filters and hotspots | Link detection and context actions |
| `src/containers/` | Distrobox/Toolbox/Kapsule detection | Optional later feature; not v1 |
| `src/plugins/` | `QuickCommands`, `SSHManager` plugins | Extension model reference; not v1 |
| `src/pluginsystem/` | Plugin interface and manager | Extension model reference |
| `src/delegates/` | Profile shortcut delegate | Minor UI reference |
| `src/ptyqt/` | Windows ConPTY backend | Out of scope for Linux-first v1 |
| `src/autotests/` | Unit and integration tests for core classes | Test patterns and fixtures |
| `src/tests/` | Manual Part test | Manual test reference |

### 5.3 High-value classes

| Class/file | Role | Qquake use |
| --- | --- | --- |
| `Emulation` (`src/Emulation.*`) | Base terminal emulation: receive bytes, maintain screen/history, emit `sendData`, activity state | Daemon-side parser and client-side mirror |
| `Vt102Emulation` (`src/Vt102Emulation.*`) | VT102/xterm implementation, escape sequences, modes | The actual terminal behavior |
| `Screen` (`src/Screen.*`) | Character image, cursor, scroll region, selection, URL extraction, `writeToStream` | Authoritative screen and snapshot generation |
| `ScreenWindow` (`src/ScreenWindow.*`) | Scrollable window onto `Screen`, selection, output notifications | Client viewport rendering |
| `Session` (`src/session/Session.*`) | PTY + emulation + profile + views + monitoring; emits data/title/activity | Daemon's per-pane session object; verify headless usage |
| `Pty` (`src/Pty.*`) | Start a program on a PTY, resize, flow control, signals | Daemon PTY ownership |
| `HistoryScroll` (`src/history/HistoryScroll.*`) | Abstract scrollback: lines, cells, line properties, reflow | History replay and limit enforcement |
| `HistoryType` (`src/history/HistoryType.*`) | History policy (none/file/unlimited) | Per-pane configuration |
| `Character` (`src/characters/Character.h`) | Cell text + rendition + width | Snapshot attribute encoding |
| `Profile` (`src/profile/Profile.*`) | Session profile: program, args, env, cwd, colors, keyboard, history | Server session profiles |
| `ColorScheme` (`src/colorscheme/ColorScheme.*`) | Palette and rendering colors | Client themes |
| `KeyboardTranslator` (`src/keyboardtranslator/KeyboardTranslator.*`) | Key event → byte sequence | Client input encoding |
| `ViewManager` (`src/ViewManager.*`) | Tab/view/split mapping, DBus window API, split creation | Layout model reference; Qquake uses its own shared model |
| `ViewSplitter` (`src/widgets/ViewSplitter.*`) | Recursive splitter tree | Layout behavior reference |
| `TerminalDisplay` (`src/terminalDisplay/TerminalDisplay.*`) | Rendering widget: paints screen, handles input events, search, links | Client renderer candidate |
| `ProcessInfo` (`src/ProcessInfo.*`, `UnixProcessInfo.*`) | Foreground process and cwd detection | Pane metadata |
| `Part` (`src/Part.*`) | KParts read-only part embedding Konsole | Not required; useful reference for embedding |
| `Application` (`src/Application.*`) | Single-instance, DBus activation, CLI | Desktop integration reference |

### 5.4 Data, desktop, docs, tools

| Path | Contents | Qquake use |
| --- | --- | --- |
| `data/color-schemes/` | `.colorscheme` files | Import/export compatible themes |
| `data/keyboard-layouts/` | `.keytab` files | Reuse keyboard layouts |
| `data/layouts/` | JSON tab layouts | Layout preset format reference |
| `data/icons/`, `data/data.qrc` | Icons and resources | Replace with Qquake assets; do not copy branding |
| `data/konsolerc` | Default config | Config naming reference |
| `desktop/` | `.desktop`, appdata, notifyrc, `konsoleui.rc`, `sessionui.rc`, `partui.rc` | Desktop integration reference |
| `doc/user/` | Fonts, keyboard, Linux console, color docs | Behavior documentation |
| `doc/manual/` | Konsole handbook | Feature parity checklist |
| `doc/developer/` | Older architecture notes | Historical context only; prefer code |
| `tools/` | `konsoleprofile`, `uni2characterwidth` | Utility reference |

### 5.5 Build targets and dependency notes

- `konsoleprivate`: shared library containing the core and most widgets.
  Qquake cannot rely on it as a stable system dependency; import sources or
  vendor a pinned subset.
- `konsoleapp`: application-layer UI and settings.
- `konsole`: the GUI executable.
- `konsolepart`: a KParts plugin for embedding (`src/Part.cpp`).
- Helper libraries: `konsolecolorscheme`, `keyboardtranslator`,
  `konsolecharacters`, `konsoledecoders`, `konsolecontainers`,
  `konsolelogging`.
- Requirements: CMake ≥ 3.16, Qt ≥ 6.6, KF6 ≥ 6.12, C++20, ICU. Optional:
  DBus, X11, libssh (SSH config resolution), Kapsule, xkbcommon.
- Qquake should target the same Qt/KF6 minimums initially to reduce porting
  friction. The current development host is Fedora 44 with Qt 6.11 and KF6
  6.31, which satisfies them.

### 5.6 Reuse guidance

- **Do reuse:** `Vt102Emulation`, `Screen`, `ScreenWindow`, `HistoryScroll`,
  `Character`, `Pty`, `Profile` readers/writers, `ColorScheme`,
  `KeyboardTranslator`, `ProcessInfo`.
- **Study and reimplement:** tab/split management, session grouping, menus,
  settings dialogs, DBus surface. Konsole's UI is tied to `KXmlGuiWindow` and
  a desktop-only model; Qquake needs a network-aware model.
- **Do not reuse:** application startup, KParts plumbing, platform-specific
  Windows PTY code, Konsole branding, upstream `.desktop` files.
- **Headless check:** before adopting a class in the daemon, verify it does
  not construct widgets, require a `QApplication` GUI platform, or depend on
  `ViewManager`. `Session` is designed to work with zero or more views, but
  audit each method used.

---

## 6. Yakuake Source Map (`../yakuake/`)

Yakuake is the drop-down UX reference. It is a comparatively thin shell around
Konsole's KParts embedding: each terminal is a Konsole part, each tab is a
session containing a splitter tree, and the window is a custom drop-down frame.
Qquake should borrow the behavior, not the KParts architecture.

### 6.1 Top level

```
yakuake/
├── CMakeLists.txt        # Qt 6.5+, KF6 6.3+, C++20, KWayland, Plasma protocols
├── app/                  # all application source
├── data/
│   ├── icons/            # app icons
│   ├── skins/            # default, legacy, plastik_dark, plastik_light
│   ├── org.kde.yakuake.desktop
│   ├── org.kde.yakuake.appdata.xml
│   └── yakuake.notifyrc
├── po/                   # translations
├── LICENSES/             # SPDX license texts
├── ChangeLog, NEWS, AUTHORS, TODO, README.md
└── .git/                 # upstream history; never commit here
```

### 6.2 `app/` file map

| File | Role | Qquake takeaway |
| --- | --- | --- |
| `main.cpp` | `QApplication`, `KAboutData`, DBus registration, command-line handling | Single-instance and desktop integration pattern |
| `mainwindow.*` | `KMainWindow`: drop-down toggle, geometry, screens, skins, tray icon, global shortcuts, animation, DBus `org.kde.yakuake` | Primary drop-down behavior reference |
| `sessionstack.*` | `QStackedWidget` of sessions (tabs); DBus API for add/remove/split/activate; keyboard-input and activity monitoring | Tab container and split command surface |
| `session.*` | One tab: a `QSplitter` tree of terminals; session types `Single`, `TwoHorizontal`, `TwoVertical`, `Quad`; active terminal tracking | Tab → pane tree model; confirms one PTY per pane |
| `terminal.*` | Wraps a Konsole `KParts::Part`; title, cwd, activity/silence monitors, keyboard input enable, profiles, splitter parent | Per-pane wrapper and metadata; Qquake replaces the part with a protocol-backed terminal view |
| `splitter.*` | `QSplitter` subclass with recursive cleanup | Split-tree lifecycle |
| `tabbar.*` | Custom tab bar behavior | Tab UX reference |
| `titlebar.*` | Custom title bar, drag/move, window buttons | Drop-down chrome reference |
| `skin.*` | Parses `title.skin`/`tabs.skin`, loads pixmaps, provides metrics/colors | Legacy skin engine; Qquake can use style/theme instead |
| `visualeventoverlay.*` | Flash overlay for activity/silence events | Attention feedback |
| `outputorderwatcher.*` | Tracks Wayland output order for per-screen geometry | Multi-monitor edge cases |
| `firstrundialog.*` | First-run configuration | Onboarding reference |
| `config/yakuake.kcfg` | KConfigXT schema: Window, Behavior, Appearance, Animation, AutoOpen, Dialogs | Settings taxonomy reference |
| `config/settings.kcfgc` | KConfigXT code generation | Config pattern |
| `config/*settings.*` | Appearance/window/behavior settings pages | Settings UI reference |
| `config/skinlistdelegate.*` | Skin list rendering | Minor UI reference |
| `config-yakuake.h.in` | Version and build configuration | Version define pattern |
| `yakuake.knsrc` | KNewStuff skin download categories | Optional theme distribution |

### 6.3 Data and configuration

- Default skins use `title.skin` and `tabs.skin` INI files plus SVG/PNG assets.
  This is a bitmap skin system tied to Yakuake's custom chrome. Qquake should
  prefer Qt style + color schemes + a small set of layout tokens; importing
  Yakuake skins is a stretch goal, not a v1 requirement.
- Yakuake settings are KConfigXT under `yakuake.kcfg`. Qquake uses the same
  mechanism (`qqkrc`) but splits server/session settings from client/view
  settings.
- Desktop files and appdata are good references for installation and
  localization, but use Qquake's own application ID, icons, and metadata.
- Yakuake's D-Bus interface (`org.kde.yakuake`) exposes scripting operations
  such as `addSession`, `splitSessionLeftRight`, `runCommand`. Qquake's
  canonical control surface is the local protocol and CLI; an optional D-Bus
  adapter can provide desktop-scripting parity later.

### 6.4 Drop-down behaviors to preserve

- Toggle window visibility with a configurable global shortcut.
- Remember geometry per screen/output; handle output hotplug and order changes.
- Keep above, show on all desktops, optional hide-on-focus-loss, optional
  "toggle to focus".
- Slide/fade animation with configurable duration and easing.
- Per-tab activity, silence, and bell monitoring with visual indicators.
- Optional "keep open after last session closes".
- First-run setup and a tray/status icon.
- Wayland: use the Plasma shell protocol when available (Yakuake's approach),
  with a layer-shell or ordinary-window fallback. Document the fallback matrix
  before implementation.
- X11: `_NET_WM_STATE_ABOVE`, `_NET_WM_DESKTOP`, struts/geometry as needed.

### 6.5 Cautions

- Yakuake is a KParts host. Qquake's client must not instantiate a Konsole
  `Part` per remote pane, because that would spawn a local PTY. Use a
  protocol-backed view; the terminal core can still be Konsole's
  `Screen`/`TerminalDisplay`.
- Yakuake's session model is entirely in-process. Qquake moves it into the
  daemon and must serialize every structural operation.
- Yakuake's skin system assumes a specific chrome geometry. Qquake's layout
  customization should be model-driven (tabs, splits, bars, spacing) rather
  than a bitmap skin engine.
- Do not copy Yakuake code unless its license option is compatible; see §9.6.

---

## 7. Protocol

The normative specification is [`docs/protocol.md`](docs/protocol.md). Summary:

- **Transport:** Unix `SOCK_STREAM` locally; OpenSSH stdio plus `qqk bridge`
  remotely. No TCP listener in v1.
- **Framing:** 4-byte big-endian length, 1-byte type, payload.
  - `0x01` JSON control message (UTF-8).
  - `0x02` binary live output: `u32 pane_id` + raw PTY bytes.
  - `0x03` binary snapshot chunk: `u32 pane_id` + ANSI replay bytes.
  - `0x04` binary input: `u32 pane_id` + bytes to write to the PTY.
- **Handshake:** `hello` → negotiated protocol major/minor and capabilities.
- **Attach:** `attach` → `workspace_state` → per-pane `snapshot_begin` /
  `snapshot_data` / `snapshot_end` → `ready`.
- **Live:** binary output and input; JSON for structure, metadata, resize,
  ping/pong, errors, and lifecycle.
- **IDs:** workspace string, tab ULID/string, layout node ULID/string, pane
  `u32` for the daemon lifetime, client UUID per installation.
- **Versioning:** protocol major/minor; major changes are breaking and require
  a new document revision and golden fixtures.

### 7.1 Protocol change checklist

Any change touching `src/proto/`, frame layout, message fields, semantics, or
state synchronization must do all of the following in one change:

1. Update `docs/protocol.md` (normative text, message tables, examples).
2. Bump `QQK_PROTOCOL_MAJOR`/`QQK_PROTOCOL_MINOR` in the implementation.
3. Add a dated entry to the protocol changelog at the bottom of
   `docs/protocol.md`.
4. Update or add golden fixtures under `tests/protocol/`.
5. Add a compatibility note: what old peers do, what new peers require.
6. Add or update the ADR if the change is architectural.
7. Use a `feat(proto):` or `proto!:` commit subject.

CI should eventually fail when `src/proto/**` changes without a matching
`docs/protocol.md` change. Until that check exists, reviewers enforce it.

---

## 8. Build, Run, Test

### 8.1 Toolchain baseline

- Linux (Fedora 44 development host).
- C++20, CMake ≥ 3.21 (upstream Konsole uses 3.16; Qquake may use newer
  features only with a preset check).
- Qt 6.6+ with Core, Gui, Network, Widgets, and Multimedia; current host Qt
  6.11.2.
- KF6 6.12+ with Pty, I18n, KIO, and Notifications; current host KF6 6.31.
- Ninja, GCC 13+ or Clang 16+.
- ICU (required by the Konsole character/decoder core).
- OpenSSH client at runtime for remote mode.
- Optional: `libsystemd` for `sd_notify`, `xkbcommon`, Wayland/Plasma
  protocols, X11 libraries.

### 8.2 Commands

```sh
cd Qquake
cmake --preset debug
cmake --build --preset debug
ctest --preset debug --output-on-failure
./build/debug/bin/qqk version
```

Available presets: `debug`, `release`, `asan`. The debug preset treats warnings
as errors. Current commands are `qqk` (single-pane GUI), `qqk gui`,
`qqk daemon`, `qqk bridge`, `qqk doctor`, `qqk version`, and `qqk help`.

The Konsole terminal core is vendored in `third_party/konsole-core/` and pinned
in `docs/upstream-konsole.md`. It is built headlessly with compatibility stubs;
the client uses the same core for its mirror emulation.

### 8.3 Runtime commands

```sh
qqk                      # single-pane local GUI (auto-starts daemon if needed)
qqk --gui --socket P     # GUI against a custom daemon socket
qqk daemon               # headless daemon, foreground
qqk daemon --foreground  # explicit foreground mode
qqk daemon --socket P    # custom socket path
qqk bridge               # stdio ↔ socket relay (SSH remote command)
qqk doctor               # socket, Qt, SSH diagnostics
qqk version
```

Target-state commands not implemented yet:

```sh
qqk --dropdown           # drop-down client
qqk connect vps          # GUI bound to a remote daemon
qqk list --json          # workspaces, tabs, panes
```

Exit codes: `0` success, `64` usage error, `65` data/protocol error,
`66` missing input, `69` daemon/transport unavailable, `70` internal error,
`73` cannot create output, `74` I/O error. Document any deviation.

### 8.4 Test strategy

- **Unit:** frame codec (length limits, truncation, endianness, zero-length),
  JSON schema validation, version negotiation, layout tree operations, profile
  parsing, path discovery, history limits.
- **Protocol golden tests:** byte-exact fixtures for every message type and
  error; handshake and attach transcripts.
- **Snapshot tests:** generate a pane with known content (SGR, wide chars,
  combining marks, alternate screen, scrollback, cursor), serialize a
  snapshot, feed it to a fresh emulation, and compare the resulting screen
  cells and history. This is the highest-value correctness test.
- **Fuzz:** frame parser and JSON message parser with libFuzzer; snapshot
  decoder with arbitrary bytes; no crashes, no unbounded allocations.
- **Integration:** start a daemon on a temporary socket, attach two clients,
  create/close/resize tabs, type, disconnect/reconnect, compare state. Test
  the SSH bridge locally with `ssh localhost` when available (skipped by
  default in CI if SSH is not configured).
- **UI:** QTest for tab model, shortcut handling, geometry persistence;
  headless Wayland/Xvfb smoke tests where feasible; manual checklist for
  multi-monitor drop-down behavior.
- **Manual terminal suite:** reuse Konsole's `../konsole/tests/` files as
  rendering inputs, not as automated tests.
- **Labels:** `unit`, `protocol`, `integration`, `ui`, `slow`, `manual`.
- **Sanitizers:** ASan/UBSan CI job; TSan job for the daemon once threading is
  introduced.

### 8.5 CI expectations

- Build on a Fedora KDE container with Qt/KF6 development packages.
- Run `clang-format --dry-run --Werror` on changed files.
- Run `ctest` with `unit,protocol,integration` labels.
- Run REUSE/license checks once `LICENSES/` exists.
- Build with `-DCMAKE_CXX_FLAGS="-Wall -Wextra -Werror"` at least once.
- No network access required for unit/protocol tests.

---

## 9. Engineering Standards

### 9.1 C++ and Qt

- C++20; no compiler extensions.
- Qt 6 and KF6 APIs. Prefer Qt types (`QString`, `QList`, `QHash`) at module
  boundaries.
- Namespace `Qqk` for new code. Imported Konsole code keeps its `Konsole`
  namespace and files.
- KDE code style: 4 spaces, braces on the same line for control flow, one
  class per file, file name matches class.
- Use `QStringLiteral`, `const`, `auto` only where the type is obvious.
- Use `Q_OBJECT`, signals/slots, and `Q_PROPERTY` where they clarify the model.
- No exceptions across Qt event boundaries. Protocol parsing returns a result
  type/`std::optional` plus an error code.
- No raw `new`/`delete` in new code; use values, `std::unique_ptr`, or Qt
  parent ownership.
- Include what you use. Do not rely on transitive includes from Konsole.
- Keep headers self-contained and forward-declare where practical.
- Avoid `qDebug()` in production; use `qCDebug` categories:
  `qqk.daemon`, `qqk.proto`, `qqk.client`, `qqk.ui`, `qqk.terminal`.
- Add SPDX headers to every new file:
  <!-- REUSE-IgnoreStart -->
  `// SPDX-FileCopyrightText: 2026 The Qquake Authors`
  `// SPDX-License-Identifier: GPL-3.0-only`
  <!-- REUSE-IgnoreEnd -->

### 9.2 Error handling and logging

- Every protocol error has a stable machine code and a human message.
- Never log terminal output at info level; it may contain secrets. Log sizes,
  pane IDs, and event types at debug level only.
- Log connection lifecycle, auth failures, daemon start/stop, and structural
  mutations at info level.
- Use journald-friendly single-line logs in daemon mode.
- Do not log client-supplied strings without escaping/truncation.
- Treat partial reads/writes as normal; never assume a frame arrives whole.
- Bound every queue and buffer. Backpressure is a feature, not an optimization.

### 9.3 UI standards

- The terminal is the primary surface: minimal chrome, high contrast, no
  decorative animation that delays input.
- Support keyboard-only operation for every action.
- Respect the system color scheme and font settings by default; allow
  per-profile overrides.
- Drop-down must not steal focus unexpectedly, must restore focus on hide,
  and must behave sanely on multi-monitor and workspace switches.
- Never block the GUI thread on network or SSH; connection and reconnect run
  asynchronously with visible status.
- Show connection state clearly: local, remote host, detached, reconnecting,
  protocol mismatch.
- Destructive actions (close tab with running process, quit with sessions)
  require confirmation or are configurable.
- Accessibility: screen-reader labels for terminal content are a stretch goal,
  but tab/pane controls must be accessible from the start.

### 9.4 Configuration

- Use KConfig (`qqkrc`) for settings; KConfigXT schema when the settings
  surface stabilizes.
- Separate server/session settings from client/view settings in the file:
  `[Daemon]`, `[Session]`, `[View]`, `[Dropdown]`, `[Network]`.
- Support Konsole-compatible profile, color-scheme, and keytab formats.
- Do not invent a new config format unless an ADR explains why.
- Environment overrides: `QQK_SOCKET`, `QQK_CONFIG`, `QQK_DATA_DIR`,
  `QQK_STATE_DIR`, `QQK_LOG_LEVEL`, `QQK_NO_SPAWN`.
- Defaults must be safe: no clipboard writes, no auto-spawn on remote,
  no listening sockets.

### 9.5 Documentation

- Every user-visible feature gets a section in README or the manual.
- Every architectural decision gets an ADR under `docs/decisions/`.
- Every protocol change updates `docs/protocol.md` and its changelog.
- Every imported upstream file gets a note in `docs/upstream-konsole.md`
  with the pinned SHA and local modifications.
- Keep this file's state ledger current at the end of each work session.

### 9.6 Licensing and upstream code

Qquake is licensed **GPL-3.0-only**. The decision and compatibility rationale
are recorded in [ADR-0007](docs/decisions/ADR-0007-gpl-3.0-only.md). Rationale:

- Konsole is `GPL-2.0-or-later`; GPLv3 can incorporate it.
- Yakuake is offered under `GPL-2.0-only OR GPL-3.0-only OR
  LicenseRef-KDE-Accepted-GPL`; choosing GPLv3 is compatible.
- A GPL-3.0-only product can combine both without upgrading to "or later".

Rules:

- Preserve every upstream SPDX header and copyright notice verbatim.
- Keep `LICENSES/GPL-3.0-only.txt` and, for imported GPL-2.0-or-later files,
  the corresponding license text as required by REUSE.
- Keep `REUSE.toml` accurate for generated/configuration files that cannot
  carry an inline SPDX header.
- Do not copy Yakuake code under its GPL-2.0-only option into a GPLv3 work.
- Do not copy Konsole branding, icons, or desktop metadata.
- When in doubt, reimplement the behavior instead of copying the file.
- Record the provenance of every vendored file. "It came from upstream" is
  not sufficient; include the path and commit SHA.

---

## 10. Git and Release Policy

### 10.1 Repository rules

- Work only in `Qquake/`. The upstream checkouts are not ours.
- Keep `.gitignore` current; never commit build directories, IDE files,
  compiled artifacts, logs, or secrets.
- Commit small, focused changes. Do not mix refactors with behavior changes.
- Do not rewrite published history. No force-push.
- Push to `origin main` only after the build and relevant tests pass.
- If a push fails due to credentials/network, report it; do not fake success.

### 10.2 Commit format

Use Conventional Commits:

```
<type>(<scope>): <imperative summary>

<body: why, not what; protocol/version notes; tests run>
```

Types: `feat`, `fix`, `docs`, `refactor`, `test`, `build`, `ci`, `chore`,
`perf`, `style`. Scopes: `proto`, `daemon`, `client`, `ui`, `dropdown`,
`terminal`, `core`, `build`, `docs`. Breaking protocol changes use `proto!:`.

Examples:

```
feat(proto): add pane resize request and size-policy event
docs(protocol): specify ANSI snapshot replay rules
fix(daemon): reject frames whose declared length exceeds the limit
```

### 10.3 Versioning

- Product version: SemVer, starting at `0.1.0` for the first usable daemon.
- Protocol version: independent `major.minor`.
- Milestone tags: `v0.1.0-m1`, `v0.2.0-m2`, etc. until 1.0.
- A protocol major bump does not require a product major bump, but both must
  be documented in the release notes.

### 10.4 Release checklist

- [ ] Clean build from a fresh directory.
- [ ] `ctest` green (unit, protocol, integration).
- [ ] `clang-format` clean.
- [ ] License/REUSE check clean.
- [ ] `docs/protocol.md` matches the implementation and fixtures.
- [ ] `AGENTS.md` state ledger updated.
- [ ] systemd units install and start on a clean Fedora user account.
- [ ] Local attach, remote attach, reconnect, and drop-down manual checks pass.
- [ ] No secrets, logs, or build artifacts in the commit.

---

## 11. Roadmap

Milestones are sequential. Do not start a later milestone while an earlier
one's acceptance criteria are unmet, except for documentation/design work that
unblocks it.

### M0 — Bootstrap and decisions

- Repository skeleton, CMake project, presets, `.clang-format`, `LICENSES/`.
- ADRs for: daemon/client split, SSH-only transport, single binary, Konsole
  core reuse, snapshot model, one workspace per daemon.
- Protocol v1 draft and golden-test harness skeleton.
- CI: build and documentation checks.

**Acceptance:** `cmake --preset debug` configures an empty-but-valid project;
CI green; docs complete.

**Status:** met 2026-12-02. CI run `46824895020` passed all jobs (build/test,
clang-format, documentation, REUSE).

### M1 — Headless daemon and raw protocol

- Vendored Konsole core subset with pinned SHA.
- PTY creation, output read, input write, resize.
- Unix socket, peer-UID check, framing, handshake.
- One workspace, one tab, one pane; no UI.
- Snapshot encoder and replay test.
- CLI: `qqk daemon`, `qqk bridge`, `qqk doctor`, `qqk version`.

**Acceptance:** integration test starts a daemon, attaches a raw test client,
runs `printf`, receives output, resizes, and survives client disconnect.

**Status:** met 2026-12-02. CI run `46833464516` passed build/test,
clang-format, documentation, and REUSE. The snapshot is the sanitized captured
PTY stream capped at 4 MiB; the canonical screen-model encoder remains M2 work.

### M2 — Desktop GUI

- Main window, tab bar, split layout, terminal rendering via Konsole core.
- Attach to local daemon, state mirror, input encoding, scrollback.
- New/close tab and pane, rename, resize split, search, copy/paste.
- Profiles, color schemes, keyboard layouts.

**Acceptance:** daily-driver local terminal with tabs/splits; no tmux required.

**Status:** met 2026-12-02. Canonical snapshots, client-side emulation, tabs,
splits, search, copy/paste, scrollback, Konsole-compatible profiles, color
schemes, and keyboard layouts are working. CI run `46900302845` passed
build/test, format, docs, and REUSE.

### M3 — Drop-down mode

- Drop-down window, global shortcut, per-screen geometry, keep-above,
  animation, tray icon, settings.
- Autostart and single-instance behavior.

**Acceptance:** replaces Yakuake on Wayland and X11 for a multi-monitor setup.

### M4 — Remote and multi-client

- `qqk connect`, SSH bridge, remote daemon discovery/auto-start.
- Multi-client fanout, view/control roles, reconnection, backoff.
- Conflict/state revision handling.
- Remote systemd user-unit documentation.

**Acceptance:** desktop attaches to a VPS daemon and sees its tabs/history;
two clients stay consistent; network loss recovers without killing sessions.

### M5 — Hardening and packaging

- Fuzzing, sanitizers, backpressure, slow-client resync.
- Optional scrollback persistence.
- Packaging: RPM/spec or Flatpak, desktop file, appdata, systemd units.
- Manual test matrix, crash reporting hooks.

**Acceptance:** release candidate installs and runs on a clean Fedora KDE
system; documented failure modes are tested.

### M6 — Mobile and advanced layout

- Android client speaking the documented protocol.
- Saved layout presets, per-tab layout customization, tab grouping.
- Optional D-Bus control surface.
- Evaluate per-client active tabs, multi-host sidebar, session sharing links.

**Acceptance:** Android client attaches read/write over SSH or an approved
transport, with no protocol forks.

---

## 12. Decisions and Open Questions

| ID | Decision | Status | Notes |
| --- | --- | --- | --- |
| ADR-0001 | Daemon owns PTYs/emulation; clients mirror | Accepted | Core architecture |
| ADR-0002 | SSH stdio + bridge for remote; no TCP listener | Accepted | Uses OpenSSH auth |
| ADR-0003 | Single `qqk` binary with subcommands | Accepted | User requirement |
| ADR-0004 | Reuse Konsole terminal core, vendored and pinned | Accepted | GPL-compatible |
| ADR-0005 | ANSI snapshot replay + live PTY stream | Accepted | Allows thin clients later |
| ADR-0006 | One workspace per daemon in v1 | Accepted | Protocol carries workspace ID |
| ADR-0007 | GPL-3.0-only license | Accepted | See `docs/decisions/ADR-0007-gpl-3.0-only.md` |
| ADR-0008 | Application ID `io.github.lainlives.Qquake` | Proposed | Can change before packaging |
| ADR-0009 | Default size policy `smallest` | Proposed | Configurable per workspace |
| ADR-0010 | Shared active tab/pane in v1 | Proposed | Per-client focus later |

Open questions to resolve before the relevant milestone:

1. **Snapshot fidelity:** which terminal modes must be restored exactly, and
   which are accepted as best-effort? Build the golden test first.
2. **History transport:** full replay at attach versus on-demand paging. Start
   with full replay capped by history limit; revisit for mobile.
3. **Reflow on resize:** rely on shared Konsole reflow, or send a full resync
   after every resize? Prefer shared core behavior, with resync as a fallback.
4. **Per-client active tab:** keep shared for v1; evaluate independent focus
   for multi-device usability.
5. **Clipboard:** OSC 52 policy, size caps, and user confirmation UX.
6. **Android transport:** SSH library versus a future authenticated transport;
   do not weaken the v1 SSH-only rule without an ADR.
7. **Profile synchronization:** are server profiles editable from a client, and
   how are conflicts resolved? Default: profiles are server-side files;
   clients may select but not edit remotely in v1.
8. **Drop-down on non-KDE Wayland:** layer-shell versus ordinary window
   fallback, and which compositors are supported.

---

## 13. State Ledger

Update this section at the end of every work session. Keep it short and
truthful.

**Last updated:** 2026-12-02

**Done**

- M1 headless daemon: vendored Konsole `Pty` (pinned SHA), workspace/pane
  model, Unix socket with peer-UID check and lockfile, PTY start/read/write/
  resize, frame + JSON handshake/attach/snapshot/input/resize/detach.
- M1 bridge: `qqk bridge` stdin/stdout relay with the fixed remote preamble;
  verified against the daemon through a QProcess integration test.
- M1 CLI: `qqk daemon`, `qqk bridge`, `qqk doctor`, `qqk version`, `qqk help`.
- M1 snapshots: sanitized captured PTY replay (BEL/OSC stripped), capped at
  4 MiB; superseded by the M2 canonical encoder.
- M1 tests: six CTest cases covering CLI, frame codec, ULIDs, snapshot
  sanitization, daemon attach/resize/reattach, and the bridge.
- M2 core: vendored Konsole `Emulation`/`Vt102Emulation`, `Screen`/
  `ScreenWindow`, characters, decoders, keyboard translator, URLs, and Kitty
  keys with a headless compatibility layer.
- M2 snapshots: canonical ANSI encoder from the screen model, including
  scrollback, SGR, cursor, alternate screen, and common terminal modes.
- M2 client: `Connection` performs hello/attach/snapshot/live mirroring and
  forwards input/resize; client-side `TerminalModel` replays snapshots.
- M2 GUI: tabbed `MainWindow`, recursive split layout with `QSplitter`, custom
  QPainter `TerminalView`, local daemon auto-start, key encoding, copy/paste,
  and scrollback wheel.
- M2 workspace: daemon-owned tabs and split trees, `new_tab`, `close_tab`,
  `rename_tab`, `move_tab`, `activate_tab`, `focus_pane`, `new_pane`,
  `close_pane`, and `resize_split`.
- M2 tests: eleven CTest cases, adding split/tab daemon integration, offscreen
  split/tab window tests, terminal-view selection/copy/search, theme loading,
  and profile parsing.
- M2 polish: search bar and match navigation, bundled QquakeDark color scheme,
  bundled default keytab, profile discovery/selection, and View menu selectors.
- M2 CI: runs `46849994779`, `46869278260`, and `46900302845` passed
  build/test, format, docs, and REUSE.
- M1 systemd: `data/systemd/qqk.service` installed as a user unit.
- M1 docs: `docs/upstream-konsole.md`, updated README/AGENTS, protocol
  clarification for captured-output snapshots.
- M1 CI: run `46833464516` passed build/test (including the integration test),
  clang-format, documentation, and REUSE.
- M0 repository skeleton: CMake project, `debug`/`release`/`asan` presets,
  strict warning target, `.clang-format`, and `.gitignore` updates.
- Minimal `qqk` executable with `version` and `help`; other subcommands remain
  unimplemented.
- Protocol framing library (`src/proto/frame.*`) with big-endian length
  validation, known-type checks, and partial-frame handling.
- QtTest protocol suite and golden hello-frame fixture under
  `tests/protocol/`.
- ADRs 0001–0007 covering daemon/client split, SSH bridge, single binary,
  Konsole reuse, ANSI snapshots, one workspace, and GPL-3.0-only licensing.
- `LICENSES/GPL-3.0-only.txt`, `REUSE.toml`, and a passing `reuse lint`.
- `tools/check_docs.py` for required files, relative links, and protocol
  version drift.
- GitHub Actions CI for build/test, clang-format, docs, and REUSE checks;
  run `46824895020` passed all four jobs.
- Updated README, AGENTS source-tree/status sections, and decision table.

**In progress**

- None.

**Next**

- M3: drop-down window, global shortcut, per-screen geometry, animation, tray
  integration, and settings.
- Decide ADR-0008 (application ID) before packaging.

**Blocked**

- None.

**Known risks**

- The daemon still has one tab and one pane; structural protocol operations
  other than resize/get_state return a clear "not implemented in M1" error.
- The vendored Konsole core uses compatibility stubs for the widget/session
  layer. Every new upstream import needs the same headless audit.
- Qquake's capped in-memory history does not yet reflow on resize; the
  upstream file history should be evaluated if reflow fidelity becomes a
  blocker.
- Split-ratio dragging sends `resize_split`, which rebuilds the client tab from
  `workspace_state`; this is correct but visually rougher than an in-place
  resize and should be refined.
- Color schemes and keyboard layouts are client-local; only session profiles are
  server-owned. Per-profile appearance synchronization is future work.
- The drop-down window and global shortcut are M3 work.
- `qqk bridge` does not auto-start the remote daemon yet; the daemon must be
  running or socket-activated.
- The CI container is pinned to Fedora 44. Revisit the image and Qt/KF6
  package set when versions move.
- Konsole's `konsoleprivate` is not a stable library; vendoring must be done
  carefully with license attribution and an upstream sync procedure.
- Snapshot replay fidelity for unusual terminal modes remains the hardest
  correctness problem; the M2 golden tests must precede UI work.
- SSH `BatchMode=yes` requires preconfigured keys/host keys; document the
  first-run path clearly.
- Wayland drop-down positioning is compositor-specific; Yakuake's Plasma
  shell approach is not universal.
