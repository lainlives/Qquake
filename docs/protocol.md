# Qquake Wire Protocol

**Status:** Draft, unimplemented
**Protocol version:** 1.0
**Last updated:** 2026-12-02
**Normative:** yes. If implementation and this document disagree, this document
wins until both are corrected in the same change.

The key words MUST, MUST NOT, REQUIRED, SHOULD, SHOULD NOT, MAY, and OPTIONAL
are used as described in RFC 2119.

---

## 1. Scope

This document specifies how a Qquake client talks to a Qquake daemon. It covers
transport, framing, handshake, attachment, terminal snapshots, live terminal
data, input, resizing, structural workspace operations, errors, flow control,
and versioning.

It does not specify:

- how the daemon stores scrollback on disk;
- the GUI layout or theme format;
- SSH configuration or authentication (OpenSSH owns that);
- the Android client implementation;
- clipboard, notification, or URL-opening policy, except where terminal escape
  sequences cross the protocol boundary.

---

## 2. Transport

### 2.1 Local transport

The daemon listens on a Unix stream socket:

```
$XDG_RUNTIME_DIR/qqk/daemon.sock
```

- If `XDG_RUNTIME_DIR` is unset, the daemon MUST refuse to start rather than
  create a world-writable fallback.
- The runtime directory MUST be mode `0700` and owned by the daemon user.
- The socket MUST be mode `0600`.
- The daemon MUST verify the connecting peer's UID with `SO_PEERCRED` on Linux
  (or the platform equivalent) and reject a different UID.
- `QQK_SOCKET` or `--socket <path>` overrides the path.
- The socket path MUST be shorter than the platform's `sun_path` limit. If it
  is too long, fail with a clear error; do not silently relocate to `/tmp`.

The protocol over this socket is a byte stream. SOCK_DGRAM is not supported.

### 2.2 Remote transport

Remote access uses the system OpenSSH client and a Qquake bridge process:

```
client  ── stdin/stdout ──  ssh -T host  ──  qqk bridge  ── Unix socket ──  daemon
```

The client MUST spawn something equivalent to:

```
ssh -T -o BatchMode=yes -o RequestTTY=no -- <target> qqk bridge
```

The bridge:

- connects to the remote user's daemon socket;
- relays bytes in both directions without parsing frames;
- writes diagnostics only to stderr;
- exits on EOF from either side;
- MAY auto-start the daemon if the socket is absent;
- MUST NOT allocate a TTY for the protocol stream.

OpenSSH performs authentication, host-key verification, agent forwarding
policy, ProxyJump, and encryption. The protocol itself has no password, token,
or key exchange mechanism.

#### Remote preamble

A remote shell may write login banners or startup-file output to stdout before
`qqk bridge` runs. To keep the protocol stream clean, the bridge writes a fixed
10-byte preamble immediately after it connects to the daemon socket and before
relaying any protocol bytes:

```
00 51 51 4B 50 52 4F 54 4F 01     (NUL "QQKPROTO" 0x01)
```

- The preamble is used only for the SSH/bridge transport. Local Unix-socket
  connections do not have it.
- The client MUST discard bytes until it sees this exact sequence, buffering at
  most 64 KiB and waiting at most 10 seconds.
- Framing starts immediately after the preamble.
- The preamble is not a frame and MUST NOT appear inside framed payloads.
- If it is not found, the client MUST fail with a clear
  `transport_preamble_failed` error that includes remote stderr, not a generic
  timeout.
- The bridge MUST write the preamble only after the daemon socket is connected,
  and MUST NOT write anything else to stdout except relayed protocol bytes.
- Output produced after the preamble by a remote startup file or background
  process is a protocol error; users must keep their non-interactive shell
  startup files quiet, or configure an absolute remote command with a forced
  command that bypasses them.

### 2.3 Transport requirements

The protocol assumes a reliable, ordered, full-duplex byte stream. It does not
assume message boundaries, packet sizes, or atomic writes. A connection loss is
equivalent to detach; the daemon MUST keep sessions alive and allow reattach.

The protocol is binary-safe. Implementations MUST NOT apply text encoding
conversion to the stream. JSON frames are UTF-8; binary frames are opaque bytes.

### 2.4 Reconnection

Clients SHOULD reconnect after transport loss with exponential backoff:

```
1 s, 2 s, 4 s, 8 s, 16 s, 30 s, 30 s, ...
```

Reconnection starts a new connection: new `hello`, new `attach`, new snapshots.
There is no resume token in v1. The daemon state is authoritative.

A client MAY cancel reconnection. The daemon MUST NOT terminate panes because a
client disconnected.

---

## 3. Framing

### 3.1 Frame layout

Every frame is:

```
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-------------------------------+-------+
|        length (u32, BE)       | type  |
+-------------------------------+-------+
|            payload ...                |
+---------------------------------------+
```

- `length` is the number of bytes after the length field, including the
  one-byte `type`.
- `length` MUST be at least 1 and at most 16 MiB (`16,777,216`).
- `type` is one of the values in §3.2.
- Multi-byte integers in this document are big-endian unless stated otherwise.
- A frame with `length` larger than the limit, or a truncated frame, is a fatal
  protocol error.

### 3.2 Frame types

| Value | Name | Payload |
| --- | --- | --- |
| `0x01` | JSON | A UTF-8 JSON object. MUST NOT be empty. |
| `0x02` | DATA | `u32 pane_id` followed by raw PTY output bytes. Server → client. |
| `0x03` | SNAPSHOT | `u32 pane_id` followed by ANSI replay bytes. Server → client. |
| `0x04` | INPUT | `u32 pane_id` followed by bytes to write to the PTY. Client → server. |

Unknown frame types are a fatal protocol error.

`pane_id` is an unsigned 32-bit integer assigned by the daemon for its lifetime.
It MUST NOT be reused during the daemon's lifetime.

### 3.3 JSON rules

- JSON frames MUST decode to a single object, not an array or scalar.
- UTF-8 is required; invalid UTF-8 is a fatal error.
- Duplicate object keys are invalid.
- Nesting depth MUST NOT exceed 32.
- A JSON frame MUST be at most 1 MiB.
- Implementations MUST ignore unknown object fields.
- Integers are signed 64-bit unless a field says otherwise. Booleans are not
  integers.
- Floating-point values are IEEE-754 doubles; use them only for ratios.
- Strings are UTF-8 and MUST be valid Unicode scalar sequences.
- Base64, where used, is RFC 4648 standard alphabet with padding.

### 3.4 Limits

| Limit | Value |
| --- | --- |
| Maximum frame length | 16 MiB |
| Maximum JSON frame | 1 MiB |
| Maximum DATA payload | 64 KiB after the pane ID |
| Maximum SNAPSHOT payload | 256 KiB after the pane ID |
| Maximum INPUT payload | 64 KiB after the pane ID |
| Maximum columns per pane | 1000 |
| Maximum rows per pane | 1000 |
| Maximum history lines per pane | 1,000,000 |
| Maximum tabs per workspace | 256 |
| Maximum panes per tab | 64 |
| Maximum attached connections | 32 |

Implementations MAY impose lower limits but MUST advertise a `limits` object in
the `hello` response and MUST reject values above their advertised limits with
`bad_request`.

---

## 4. Message Envelope

### 4.1 Requests

A request is a JSON frame from either peer:

```json
{
  "id": 17,
  "op": "new_tab",
  "params": {
    "profile": "default",
    "cwd": "/srv"
  }
}
```

- `id` is a positive u64 chosen by the sender, unique among that sender's
  outstanding requests on the connection. The first request SHOULD use `1`.
- `op` is a stable string.
- `params` is an object; omitted means `{}`.
- A request MUST receive exactly one response with the same `id`, unless the
  connection closes first.

### 4.2 Responses

Success:

```json
{
  "id": 17,
  "ok": true,
  "result": {
    "tab": "01J8Z4Q9T7Y8V6K5M4N3P2R1S0",
    "pane": 12,
    "revision": 44
  }
}
```

Failure:

```json
{
  "id": 17,
  "ok": false,
  "error": {
    "code": "unknown_profile",
    "message": "No session profile named 'work'",
    "fatal": false,
    "data": {
      "profile": "work"
    }
  }
}
```

- `ok` MUST be present and boolean.
- On success, `result` MUST be an object (it may be empty).
- On failure, `error` MUST be present; `code` is stable, `message` is
  human-readable and not stable, `fatal` defaults to false.
- Responses MAY arrive out of order. Correlate by `id`.

### 4.3 Events

An event is an unsolicited JSON frame:

```json
{
  "event": "pane_updated",
  "data": {
    "pane": 12,
    "title": "vim",
    "cwd": "/etc"
  }
}
```

- `event` is a stable string.
- `data` is an object; omitted means `{}`.
- Events have no `id` and MUST NOT be responded to.
- Events and responses share one ordered stream. There is no separate channel
  ordering.

### 4.4 One-way messages

Binary `DATA`, `SNAPSHOT`, and `INPUT` frames are one-way and have no request
ID. Their ordering relative to JSON frames is defined by the byte stream.

---

## 5. State Model

### 5.1 Identifiers

| Entity | Type | Lifetime |
| --- | --- | --- |
| Workspace | UTF-8 string, `main` in v1 | Daemon lifetime |
| Tab | 26-character ULID string | Until tab is closed |
| Layout node | 26-character ULID string | Until node is removed |
| Pane | u32 | Daemon lifetime; never reused |
| Client | UUID string chosen by the client | Persisted per installation |
| Connection | UUID string assigned by the server | One transport connection |

ULIDs are 26 characters from Crockford base32 (`0-9A-HJKMNP-TV-Z`). They MUST be
unique within a workspace. Clients MUST treat them as opaque strings.

### 5.2 Workspace

A workspace is the synchronized unit:

```json
{
  "id": "main",
  "name": "main",
  "revision": 42,
  "active_tab": "01J8Z4Q9T7Y8V6K5M4N3P2R1S0",
  "tabs": [
    {
      "id": "01J8Z4Q9T7Y8V6K5M4N3P2R1S0",
      "title_override": null,
      "title_auto": "bash — /srv",
      "active_pane": 7,
      "layout": {
        "id": "01J8Z4Q9T7Y8V6K5M4N3P2R1S1",
        "type": "leaf",
        "pane": 7
      }
    }
  ]
}
```

- `revision` is a u64 incremented by the daemon on every structural change,
  active-tab/pane change, and pane metadata change. It is monotonic and never
  wraps in practice.
- `tabs` order is display order.
- `active_tab` MUST identify a tab in `tabs`, or be `null` if the workspace has
  no tabs.
- `title_override` is `null` or a user-provided string. `title_auto` is
  daemon-generated and read-only to clients.
- `active_pane` MUST be a pane contained in that tab's layout.

### 5.3 Pane metadata

```json
{
  "id": 7,
  "tab": "01J8Z4Q9T7Y8V6K5M4N3P2R1S0",
  "profile": "default",
  "title": "bash",
  "cwd": "/srv",
  "pid": 1234,
  "size": {
    "cols": 120,
    "rows": 40
  },
  "history_limit": 10000,
  "activity": "idle",
  "bell": false
}
```

- `profile` names a server-side session profile.
- `title`, `cwd`, `pid`, and `activity` are daemon-maintained.
- `activity` is one of `idle`, `activity`, `silence`, `bell`.
- `bell` is a latched flag cleared by a `bell` event acknowledgment? In v1 it
  is a momentary event only; the field is informational and MAY be false.
- `size` is the authoritative terminal grid for the pane.
- `history_limit` is the maximum number of scrollback lines the pane retains.

### 5.4 Layout tree

A layout node is either a leaf or a split.

Leaf:

```json
{
  "id": "01J8Z4Q9T7Y8V6K5M4N3P2R1S1",
  "type": "leaf",
  "pane": 7
}
```

Split:

```json
{
  "id": "01J8Z4Q9T7Y8V6K5M4N3P2R1S2",
  "type": "split",
  "orientation": "row",
  "ratio": 0.5,
  "first": { "...": "layout node" },
  "second": { "...": "layout node" }
}
```

- `orientation: "row"` means children are side by side horizontally; the
  divider is vertical. `orientation: "column"` means children are stacked
  vertically; the divider is horizontal.
- `ratio` is the fraction of available cells assigned to `first`, in
  `[0.05, 0.95]`.
- Every pane in a tab appears exactly once in that tab's layout.
- A pane MUST NOT appear in two tabs.
- Split nodes MUST have exactly two children.

### 5.5 Roles

| Role | Can view | Can input | Can mutate structure |
| --- | --- | --- | --- |
| `view` | yes | no | no |
| `control` | yes | yes | yes |

The default role is `control` for local connections. A remote client MAY request
`view`; the daemon MAY restrict remote connections to `view` by configuration.
A `view` client that sends `INPUT` or a mutation receives `input_rejected` or
`unauthorized`; the connection is not necessarily closed.

### 5.6 Shared versus local state

Shared (daemon-authoritative, synchronized): workspace structure, tab order and
titles, pane layout and sizes, PTY processes, screen/history, pane metadata,
active tab, active pane.

Local (client-only): window geometry, theme, font, opacity, scroll offset,
selection, search query, tab bar presentation, keyboard layout and bindings.

Clients MUST NOT send local state to the daemon except where this document
defines a field.

---

## 6. Lifecycle

### 6.1 Handshake

The first frame from the client MUST be a `hello` request. The server MUST
respond with `hello` result or a fatal error and close.

Client request:

```json
{
  "id": 1,
  "op": "hello",
  "params": {
    "proto": {
      "major": 1,
      "minor": 0
    },
    "client": {
      "id": "3f1c2a9e-7b4d-4f6a-9c1e-2d8b5a7f0c33",
      "name": "qqk",
      "version": "0.1.0",
      "platform": "linux"
    },
    "capabilities": [
      "ansi-snapshot",
      "truecolor",
      "mouse",
      "clipboard-read",
      "control"
    ]
  }
}
```

Server result:

```json
{
  "id": 1,
  "ok": true,
  "result": {
    "proto": {
      "major": 1,
      "minor": 0
    },
    "server": {
      "version": "0.1.0",
      "hostname": "vps",
      "pid": 812,
      "started_at": "2026-12-02T12:00:00Z"
    },
    "capabilities": [
      "ansi-snapshot",
      "truecolor",
      "mouse",
      "clipboard-read",
      "control",
      "resize-policy"
    ],
    "limits": {
      "max_frame": 16777216,
      "max_json": 1048576,
      "max_data_chunk": 65536,
      "max_snapshot_chunk": 262144,
      "max_cols": 1000,
      "max_rows": 1000,
      "max_history": 1000000,
      "max_tabs": 256,
      "max_panes_per_tab": 64,
      "max_connections": 32
    },
    "workspaces": [
      {
        "id": "main",
        "name": "main",
        "revision": 42
      }
    ]
  }
}
```

Handshake rules:

- The server MUST reject a different protocol major with
  `protocol_mismatch` and `fatal: true`.
- Within the same major, the server SHOULD accept any minor and rely on
  capability negotiation. The client MUST NOT use a capability the server did
  not advertise.
- `ansi-snapshot` is REQUIRED in v1. If either side lacks it, the connection
  MUST fail with `unsupported_capability`.
- The client SHOULD send `hello` within 10 seconds; the server MAY close idle
  unauthenticated connections.
- There is no authentication message. Local peer credentials and SSH transport
  provide identity.

### 6.2 Attach

After `hello`, the client requests a workspace:

```json
{
  "id": 2,
  "op": "attach",
  "params": {
    "workspace": "main",
    "role": "control",
    "size": {
      "cols": 120,
      "rows": 40
    }
  }
}
```

Server result:

```json
{
  "id": 2,
  "ok": true,
  "result": {
    "connection_id": "8d7e6f5a-4b3c-2d1e-0f9a-8b7c6d5e4f3a",
    "workspace": "main",
    "role": "control"
  }
}
```

Then the server sends, in order:

1. `workspace_state` event.
2. For each pane, `snapshot_begin`, zero or more `SNAPSHOT` frames,
   `snapshot_end`.
3. `ready` event.

After `attach` and before `ready`, the client MUST NOT send `INPUT` or
workspace mutation requests; the server MUST reject them with `not_attached`.
`hello`, `attach`, `ping`, and `detach` are the only operations allowed during
this window. After `ready`, normal operation begins.

If the workspace does not exist, the server returns `unknown_workspace`. In v1
the only valid workspace is `main`; a daemon MAY create it on first attach.

If the client is already attached on this connection, the server returns
`already_attached`.

### 6.3 Workspace state event

```json
{
  "event": "workspace_state",
  "data": {
    "workspace": {
      "id": "main",
      "name": "main",
      "revision": 42,
      "active_tab": "01J8Z4Q9T7Y8V6K5M4N3P2R1S0",
      "tabs": [
        {
          "id": "01J8Z4Q9T7Y8V6K5M4N3P2R1S0",
          "title_override": null,
          "title_auto": "bash — /srv",
          "active_pane": 7,
          "layout": {
            "id": "01J8Z4Q9T7Y8V6K5M4N3P2R1S1",
            "type": "leaf",
            "pane": 7
          }
        }
      ]
    },
    "panes": [
      {
        "id": 7,
        "tab": "01J8Z4Q9T7Y8V6K5M4N3P2R1S0",
        "profile": "default",
        "title": "bash",
        "cwd": "/srv",
        "pid": 1234,
        "size": {
          "cols": 120,
          "rows": 40
        },
        "history_limit": 10000,
        "activity": "idle",
        "bell": false
      }
    ]
  }
}
```

`workspace_state` is authoritative and replaces the client's entire structural
model. Clients MUST discard panes and tabs not present, create local emulation
for new panes, and destroy local emulation for removed panes. Terminal contents
are not part of this event; they arrive via snapshots or live data.

The daemon sends `workspace_state` after every structural mutation and after
recovery from a revision gap. It MAY coalesce multiple mutations into one
event; the final state is what matters.

### 6.4 Snapshots

For each pane, the server sends:

```json
{
  "event": "snapshot_begin",
  "data": {
    "pane": 7,
    "cols": 120,
    "rows": 40,
    "history_lines": 10000,
    "screen_lines": 40,
    "alternate": false,
    "encoding": "UTF-8",
    "revision": 42
  }
}
```

Then zero or more `SNAPSHOT` binary frames:

```
u32 pane_id = 7
bytes       = ANSI replay chunk
```

Then:

```json
{
  "event": "snapshot_end",
  "data": {
    "pane": 7
  }
}
```

Rules:

- The client MUST create a fresh emulation for the pane with the given size,
  history limit, and encoding before feeding snapshot data.
- The client MUST NOT send `INPUT` for a pane until that pane's
  `snapshot_end` has been received. The server MUST queue input for a pane
  whose snapshot is in progress.
- The server MUST NOT send DATA frames for a pane until that pane's
  `snapshot_end` has been sent. Output produced while a snapshot is being
  generated MUST be queued and delivered after `snapshot_end`, in order.
- The snapshot byte stream is exactly the concatenation of the chunk payloads,
  in frame order.
- The server MUST NOT interleave DATA frames for the same pane inside a
  snapshot. DATA for other panes MAY interleave.
- The server MUST send snapshots for different panes sequentially, never
  interleaved.
- The server MUST generate the snapshot and enqueue it atomically with respect
  to that pane's output: bytes produced after the snapshot point follow the
  snapshot, never precede it.
- The client MUST suppress bells, notifications, clipboard writes, and other
  side effects while feeding snapshot data. The server SHOULD strip those
  sequences; the client MUST still be defensive.
- If a pane is on the alternate screen, `alternate` is true and the replay
  includes alternate-screen content, not primary scrollback.
- `history_lines` is the number of scrollback lines included. `screen_lines`
  is the visible height. Both are informational; the replay itself is
  authoritative.

### 6.5 Ready

```json
{
  "event": "ready",
  "data": {
    "workspace": "main",
    "connection_id": "8d7e6f5a-4b3c-2d1e-0f9a-8b7c6d5e4f3a"
  }
}
```

After `ready`, the client may send input and expect live output. `ready` is
sent once per attachment, after all pane snapshots.

### 6.6 Detach

Client request:

```json
{
  "id": 9,
  "op": "detach",
  "params": {}
}
```

The server responds success, then closes the transport. Sessions remain alive.
The server MAY close a connection that sends no frames for a configured idle
timeout, but MUST keep sessions.

### 6.7 Server shutdown

Before terminating, the server SHOULD send:

```json
{
  "event": "server_shutdown",
  "data": {
    "reason": "sigterm",
    "retry_after_ms": 0
  }
}
```

Then flush and close. Clients MUST show a disconnected state and MUST NOT
assume sessions survived a daemon restart. If `retry_after_ms` is non-zero, the
client MAY reconnect after that delay.

---

## 7. Terminal Data

### 7.1 Live output

PTY output is sent as `DATA` binary frames:

```
u32 pane_id
bytes pane output
```

- Bytes are exactly what the PTY produced, in the pane's configured encoding.
- The server MAY split or coalesce output arbitrarily; the concatenation of
  bytes for a pane, in frame order, is the PTY byte stream.
- The server MUST preserve byte order.
- The client feeds bytes into the pane's emulation in order.
- The server SHOULD coalesce small writes for up to 16 ms and SHOULD NOT split
  a frame at a UTF-8/escape sequence boundary unnecessarily. Correctness does
  not depend on either optimization.

### 7.2 Input

Client input is sent as `INPUT` binary frames:

```
u32 pane_id
bytes terminal input
```

- The client MUST encode key presses, mouse events, focus events, and paste
  according to the terminal modes it has mirrored.
- The client MUST apply bracketed paste (`?2004`) itself, including the start
  and end sequences, because only the client knows which action is a paste.
- The client MUST respect application cursor keys, keypad mode, and mouse
  tracking modes when encoding.
- The server writes the bytes to the PTY master. It MUST NOT add, remove, or
  translate bytes. PTY writes may be partial; the daemon MUST queue the
  remainder and preserve byte order.
- The server MUST NOT echo input; the PTY and the application handle echo.
- If the pane is closed, the server sends `input_rejected` with
  `reason: "pane_closed"` and discards the bytes.
- If the client role is `view`, the server sends `input_rejected` with
  `reason: "view_only"` and discards the bytes.
- If input is rate-limited, the server sends `input_rejected` with
  `reason: "rate_limited"`. It MUST NOT silently drop without notifying once
  per burst.

Input frames are capped at 64 KiB of payload after the pane ID. Large pastes
MUST be chunked by the client. Chunk boundaries are not semantic; the
concatenation is written in order.

### 7.3 Resize

The client requests a workspace viewport size:

```json
{
  "id": 21,
  "op": "resize",
  "params": {
    "size": {
      "cols": 140,
      "rows": 45
    }
  }
}
```

- `size` is the client's terminal content area, excluding tab bars, title bars,
  and other chrome.
- The server computes each pane's grid from the workspace layout and the
  workspace's size policy. It resizes the PTY (generating `SIGWINCH`) and its
  own emulation, then broadcasts `pane_resized` for each changed pane.
- The response result is
  `{"applied": <bool>, "size": {"cols": <int>, "rows": <int>}, "revision": <u64>}`,
  where `size` is the workspace viewport size the server is actually using.
  It may differ from the request because of clamping, the size policy, or
  another client's concurrent request.
- A `view` client's resize request does not change PTY sizes. The server
  responds with `applied: false` and the current effective size; the client
  renders the server grid scaled or letterboxed.
- If no control client is attached, the daemon keeps the last size.
- Size policy is a workspace setting: `smallest`, `largest`, `latest`, or
  `manual`. The default is `smallest` across attached `control` clients.
  `manual` ignores client requests and uses the workspace's stored size.
- The server MUST clamp dimensions to its advertised limits and to a minimum
  of 2 columns by 2 rows per pane.
- Split arithmetic: available cells are divided according to the layout ratio.
  The first child receives `max(2, floor(total * ratio))`; the second receives
  the remainder, with a minimum of 2. If the total is too small, the server
  reduces the ratio or collapses the split according to its layout policy and
  reports the resulting `workspace_state`.

Server event:

```json
{
  "event": "pane_resized",
  "data": {
    "pane": 7,
    "size": {
      "cols": 100,
      "rows": 32
    },
    "revision": 45
  }
}
```

Clients MUST apply `pane_resized` to their local emulation before processing
subsequent DATA or SNAPSHOT bytes for that pane. If a client cannot reproduce
the server's reflow exactly, it MUST request a resync for that pane.

---

## 8. Structural Operations

All structural operations require the `control` role. Successful mutations
increment the workspace revision and cause a `workspace_state` event. The
response to the request contains identifiers for convenience, but clients MUST
treat `workspace_state` as authoritative.

### 8.1 New tab

```json
{
  "id": 30,
  "op": "new_tab",
  "params": {
    "profile": "default",
    "cwd": "/srv",
    "title": null,
    "activate": true
  }
}
```

- `profile` is optional; default is the daemon's default profile.
- `cwd` is optional; if omitted, the profile's working directory is used.
- `title` is optional; `null` or omitted means automatic.
- `activate` is optional and defaults to true. It sets the shared active tab.
- The daemon creates a tab with one pane and a leaf layout.

Result:

```json
{
  "tab": "01J8Z4Q9T7Y8V6K5M4N3P2R1S0",
  "pane": 12,
  "revision": 44
}
```

If the profile is unknown, return `unknown_profile`. If the tab/panes limit is
reached, return `resource_exhausted`.

### 8.2 Close tab

```json
{
  "id": 31,
  "op": "close_tab",
  "params": {
    "tab": "01J8Z4Q9T7Y8V6K5M4N3P2R1S0"
  }
}
```

The daemon closes all panes in the tab, terminating their processes according
to its shutdown policy (SIGHUP first, then SIGTERM after a grace period).
Clients are responsible for user confirmation; the protocol has no
`force` flag. Closing the last tab leaves an empty workspace; the daemon keeps
running.

Result: `{ "revision": 45 }`.

### 8.3 Rename tab

```json
{
  "id": 32,
  "op": "rename_tab",
  "params": {
    "tab": "01J8Z4Q9T7Y8V6K5M4N3P2R1S0",
    "title": "deploy"
  }
}
```

An empty string or `null` clears the override and restores `title_auto`.
`title` MUST be at most 1024 UTF-8 bytes and MUST NOT contain control
characters other than tab. Result: `{ "revision": 46 }`.

### 8.4 Move tab

```json
{
  "id": 33,
  "op": "move_tab",
  "params": {
    "tab": "01J8Z4Q9T7Y8V6K5M4N3P2R1S0",
    "index": 2
  }
}
```

`index` is zero-based in the post-move tab list. Out-of-range indices are
clamped. Result: `{ "revision": 47 }`.

### 8.5 Activate tab

```json
{
  "id": 34,
  "op": "activate_tab",
  "params": {
    "tab": "01J8Z4Q9T7Y8V6K5M4N3P2R1S0"
  }
}
```

Sets the shared active tab and broadcasts `active_changed`. Result:
`{ "revision": 48 }`.

### 8.6 Focus pane

```json
{
  "id": 35,
  "op": "focus_pane",
  "params": {
    "pane": 12
  }
}
```

Sets the shared active pane, activates its tab, and broadcasts
`active_changed`. Result: `{ "revision": 49 }`.

### 8.7 New pane

```json
{
  "id": 36,
  "op": "new_pane",
  "params": {
    "tab": "01J8Z4Q9T7Y8V6K5M4N3P2R1S0",
    "target": 12,
    "split": "row",
    "profile": "default",
    "cwd": null,
    "ratio": 0.5
  }
}
```

- `target` is optional; default is the tab's active pane.
- `split` is `row` or `column`; see layout orientation.
- `ratio` is optional and clamped to `[0.05, 0.95]`; default is 0.5.
- The new pane becomes the active pane and the tab becomes active.

Result:

```json
{
  "pane": 13,
  "node": "01J8Z4Q9T7Y8V6K5M4N3P2R1S3",
  "revision": 50
}
```

The daemon creates the PTY, adds the leaf, broadcasts `workspace_state`, then
sends a snapshot for the new pane (possibly empty) before live output. Clients
MUST wait for `workspace_state` before creating the local pane; the snapshot
MUST follow that state.

### 8.8 Close pane

```json
{
  "id": 37,
  "op": "close_pane",
  "params": {
    "pane": 12
  }
}
```

The daemon terminates the pane process and removes its leaf. If it was the last
pane in the tab, the tab is removed. If it was the last tab, the workspace
becomes empty. Result: `{ "revision": 51 }`.

### 8.9 Resize split

```json
{
  "id": 38,
  "op": "resize_split",
  "params": {
    "node": "01J8Z4Q9T7Y8V6K5M4N3P2R1S2",
    "ratio": 0.35
  }
}
```

`node` MUST identify a split node. `ratio` is clamped to `[0.05, 0.95]`.
Result: `{ "revision": 52 }`.

### 8.10 Get state

```json
{
  "id": 39,
  "op": "get_state",
  "params": {}
}
```

Result is the same payload as the `workspace_state` event:

```json
{
  "workspace": { "...": "..." },
  "panes": [ "...": "..." ]
}
```

Clients use this after a revision gap or when they suspect divergence. It does
not include terminal contents; a client that needs terminal contents must
re-attach or request a resync.

### 8.11 List profiles

```json
{
  "id": 40,
  "op": "list_profiles",
  "params": {}
}
```

Result:

```json
{
  "profiles": [
    {
      "name": "default",
      "program": "/bin/bash",
      "args": [],
      "cwd": "/home/user",
      "term": "xterm-256color"
    }
  ]
}
```

Profile editing is not part of protocol v1. Clients select profiles by name.

### 8.12 Ping

Either peer MAY send:

```json
{
  "id": 41,
  "op": "ping",
  "params": {
    "t": 1764676800123
  }
}
```

The receiver MUST respond:

```json
{
  "id": 41,
  "ok": true,
  "result": {
    "t": 1764676800123,
    "server_time": 1764676800124
  }
}
```

`t` is opaque to the receiver and echoed unchanged. The sender computes RTT.
Clients SHOULD ping after 15 seconds of inactivity; a peer that receives no
frames for 45 seconds SHOULD consider the connection dead. Transport-level
keepalives may make this unnecessary but do not replace protocol liveness if
the bridge is wedged.

---

## 9. Events

### 9.1 Workspace and pane events

| Event | Data | Meaning |
| --- | --- | --- |
| `workspace_state` | `{workspace, panes}` | Authoritative structural state; replace local model |
| `tab_updated` | `{tab, title_auto, title_override?, revision}` | Tab title metadata changed |
| `pane_updated` | `{pane, title?, cwd?, pid?, activity?, history_limit?, revision}` | Metadata changed; merge fields |
| `pane_resized` | `{pane, size:{cols,rows}, revision}` | Authoritative pane grid changed |
| `active_changed` | `{tab, pane, revision}` | Shared active tab/pane changed |
| `bell` | `{pane}` | Terminal bell; UI may flash/notify |
| `input_rejected` | `{pane, reason}` | Input discarded; reason is `view_only`, `pane_closed`, or `rate_limited` |
| `client_joined` | `{connection_id, client:{id,name}, role}` | Another client attached |
| `client_left` | `{connection_id, reason}` | Another client detached |
| `resync_required` | `{reason}` | Client must re-attach; reason is diagnostic |
| `server_shutdown` | `{reason, retry_after_ms}` | Daemon is terminating |
| `ready` | `{workspace, connection_id}` | Attach complete |

`pane_updated` with `activity: "activity"` means output was received while the
pane was not focused/visible; `silence` means no output for the configured
interval. `bell` is also delivered as a separate event for momentary UI
feedback.

### 9.2 Event ordering

- `workspace_state` precedes any snapshot for panes it introduces.
- `snapshot_begin` precedes all `SNAPSHOT` frames for that pane, and
  `snapshot_end` follows them.
- `pane_resized` precedes DATA generated after the resize.
- Size changes are authoritative only via `pane_resized`; `pane_updated` never
  carries a grid size.
- `tab_updated` is sent when `title_auto` or `title_override` changes; it does
  not replace `workspace_state` for layout or order changes.
- `client_joined` and `client_left` are advisory.

### 9.3 Revision gaps

Every structural event carries the resulting workspace revision, directly or
inside `workspace_state`. If a client sees a revision more than one greater than
its local revision, it SHOULD send `get_state` and apply the result. If the
gap involves a pane whose terminal content cannot be reconciled, it MUST
re-attach.

---

## 10. Snapshot Replay Format

This section is normative for the byte stream between `snapshot_begin` and
`snapshot_end`.

### 10.1 Preparation

The client MUST create a fresh emulation for the pane with:

- `cols` and `rows` from `snapshot_begin`;
- `history_limit` from the pane metadata;
- the named `encoding`;
- no inherited screen content, modes, or scrollback.

The server MUST snapshot from a stable point: it pauses output delivery for the
pane, captures history and screen, and enqueues the snapshot frames before any
subsequent DATA for that pane.

The server MAY generate the replay from an authoritative screen model or from
captured PTY output. The client MUST treat the snapshot as an opaque ANSI
stream. The reference daemon generates it from Konsole's headless
`Vt102Emulation`/`Screen` model through `src/core/ansidecoder.*`; the wire
contract is unchanged by that implementation choice.

### 10.2 Replay sequence

The stream is text in the pane's encoding, with ASCII escape sequences.

1. Emit `ESC c` (RIS, full reset).
2. If `alternate` is true, emit `ESC [ ? 1049 h` to enter the alternate screen.
   `history_lines` MUST be 0 in this case; only the visible screen rows are
   replayed. If `alternate` is false, the emulation remains on the primary
   screen.
3. Replay the rows in terminal order: every scrollback row from oldest to newest,
   then every visible screen row from top to bottom.
   - Emit each row's cells with their SGR attributes.
   - If the row's line property is wrapped, do not emit a line break; the next
     row continues the same logical line.
   - If the row is not wrapped, emit `CR LF`, except after the final visible
     screen row.
   - Do not clear the screen between scrollback and the visible screen. The
     linear replay reconstructs both; clearing would discard scrollback rows
     that are still on screen at the transition.
   - Emit interior blank cells as spaces. Trailing blank cells MAY be omitted
     unless they carry attributes (for example, a background color), in which
     case emit spaces with those attributes.
   - Do not emit a trailing line break after the final row.
4. Do not use absolute cursor positioning to draw the screen. Row order and
   wrap flags are authoritative; absolute positioning is used only to place
   the cursor in step 6.
5. Restore terminal modes and cursor:
   - cursor visibility (`?25`), cursor style (`ESC [ n SP q` if known);
   - bracketed paste (`?2004`);
   - mouse tracking (`?1000`, `?1002`, `?1003`, `?1006` as active);
   - application cursor keys (`?1`);
   - origin mode (`?6`);
   - auto-wrap (`?7`);
   - insert mode (`4`);
   - newline mode (`20`);
   - application keypad (`ESC =` or `ESC >`);
   - scroll region (`ESC [ top ; bottom r`), or full-screen region;
   - tab stops: if non-default, emit `ESC [ 3 g` and set stops with
     `ESC [ <col> G ESC H`;
   - character set designations if active (`ESC ( 0`, `ESC ) 0`, etc.).
6. Position the cursor at the authoritative row/column with
   `ESC [ <row> ; <col> H`.
7. Emit `ESC [ 0 m` (SGR reset).
8. Do not emit a trailing newline.

### 10.3 Cell encoding

- Each cell is the Unicode text of the cell, encoded in the pane encoding.
- A wide character occupies two cells; emit it once and do not emit a padding
  space for the second cell.
- Combining marks follow their base character.
- The second half of a wide character is never emitted as a standalone cell.
- Colors and attributes are emitted with SGR:
  - basic foreground/background: `30–37`, `90–97`, `40–47`, `100–107`;
  - 256-color: `38;5;n` / `48;5;n`;
  - truecolor: `38;2;r;g;b` / `48;2;r;g;b`;
  - bold `1`, dim `2`, italic `3`, underline `4`, blink `5`, reverse `7`,
    hidden `8`, strikethrough `9`;
  - underline style/color (`4:x`, `58;...`) MAY be emitted if the client
    advertises support; otherwise approximate with plain underline.
- Reset SGR at the start of each row and after attribute changes. Minimal
  output is preferred, but semantic fidelity is required, not byte identity.

### 10.4 Stripped and sanitized content

The server MUST NOT emit, in a snapshot:

- BEL (`0x07`) or any sequence whose effect is an audible/visual bell;
- OSC 52 (clipboard write);
- OSC 9, OSC 777, or other desktop-notification sequences;
- title-setting OSC sequences (pane metadata already carries the title);
- queries that expect a response from the client;
- the device-control string that changes the window title outside the
  protocol;
- arbitrary OSC 8 hyperlink data unless the implementation explicitly supports
  it. URL detection is a client-side filter over text in v1.

The server SHOULD avoid emitting private or unknown escape sequences. If a
terminal state cannot be represented safely, it MUST omit the state rather than
emit an unsafe sequence. The client MUST ignore bells and side effects while
`in_snapshot` is true, even if the server fails to strip them.

### 10.5 Fidelity requirements

The following MUST be reconstructed:

- visible characters, including wide and combining characters;
- foreground/background colors and common attributes;
- cursor position and visibility;
- primary versus alternate screen;
- scroll region;
- wrapped-line behavior for scrollback;
- bracketed paste, mouse tracking, application cursor/ keypad, origin,
  auto-wrap, insert, and newline modes.

The following MAY be approximated:

- cursor shape details beyond the common DECSCUSR values;
- uncommon underline styles and underline colors;
- DEC double-width/double-height line attributes (characters still render at
  normal width if omitted);
- character set designations for legacy charsets;
- tab stops beyond the first 256 columns;
- hyperlink metadata;
- sixel/kitty graphics, inline images, and other graphics protocols;
- selection state.

If an approximation would corrupt subsequent input encoding or screen layout,
the server MUST NOT silently approximate; it MUST send a resync or refuse the
attachment with a clear error.

### 10.6 Golden tests

The reference test generates a pane with known content (SGR, 256/truecolor,
wide characters, combining marks, wrapped lines, alternate screen, custom tabs,
and each supported mode), snapshots it, feeds the snapshot to a fresh
emulation, and compares:

- all visible cell characters and attributes;
- cursor position and modes;
- scrollback line count and line properties;
- subsequent input encoding for a fixed key sequence.

Byte-for-byte equality of the snapshot is not required. Semantic equality is.

---

## 11. Flow Control and Backpressure

- The server MUST bound each client's outgoing queue (recommended: 8 MiB).
- If a client's queue exceeds the bound, the server MUST stop queuing DATA for
  that client, send `resync_required` with `reason: "queue_overflow"`, and
  close that client's connection. Other clients MUST be unaffected.
- The server MUST NOT block PTY reads on a slow client. It may drop a slow
  client instead.
- The client MUST NOT block the GUI thread waiting for socket writes.
- The client SHOULD coalesce input when appropriate but MUST NOT reorder it.
- The server SHOULD coalesce output per pane for up to 16 ms.
- The protocol has no per-frame ACK. Transport reliability is provided by
  Unix sockets and SSH.
- A peer that cannot keep up with JSON state (for example, a client receiving
  many `workspace_state` events) may be coalesced by the server; only the last
  state matters.

---

## 12. Errors

### 12.1 Error object

```json
{
  "code": "unknown_pane",
  "message": "No pane with id 99",
  "fatal": false,
  "data": {
    "pane": 99
  }
}
```

- `code` is stable and machine-readable.
- `message` is human-readable, localized or English, and not stable.
- `fatal: true` means the server closes the connection after sending the
  response.
- `data` is optional and operation-specific.

### 12.2 Error codes

| Code | Meaning | Typical fatal |
| --- | --- | --- |
| `bad_frame` | Framing, length, truncation, or unknown frame type | yes |
| `bad_json` | Invalid UTF-8, invalid JSON, duplicate keys, depth/size | yes |
| `bad_request` | Missing/ill-typed/out-of-range field | no |
| `unknown_op` | Unknown operation | no |
| `unknown_pane` | Pane ID does not exist | no |
| `unknown_tab` | Tab ID does not exist | no |
| `unknown_workspace` | Workspace does not exist | no |
| `unknown_profile` | Profile name does not exist | no |
| `not_attached` | Operation requires an attached connection | no |
| `already_attached` | Connection is already attached | no |
| `unauthorized` | Role or policy forbids the operation | no |
| `unsupported_capability` | Required capability not negotiated | yes |
| `protocol_mismatch` | Incompatible protocol major | yes |
| `conflict` | Stale revision or invalid layout conflict | no |
| `resource_exhausted` | Tab/pane/connection/history limit reached | no |
| `pane_closed` | Pane closed during the operation | no |
| `rate_limited` | Client exceeded a mutation/input rate | no |
| `internal` | Unexpected daemon error | maybe |
| `server_shutting_down` | Daemon is terminating | yes |

`bad_frame` and `bad_json` SHOULD be sent only if the connection is still
usable; otherwise close immediately. Never continue parsing after a framing
error.

### 12.3 Revision conflicts

If a request includes a `revision` precondition (not defined in v1), the server
rejects stale values with `conflict`. In v1, mutations do not take
preconditions; the server serializes them and broadcasts the resulting state.
Clients MUST NOT assume their local revision is current when sending a
mutation.

---

## 13. Versioning and Compatibility

- Protocol versions are `major.minor` integers.
- **Major** changes are incompatible: framing, envelope, required semantics,
  or removal of a base feature. A new major requires a new document revision,
  new golden fixtures, and a product release note.
- **Minor** changes are additive and backward compatible: new optional fields,
  new events, new operations gated by capabilities, new error codes.
- Within a major, a server MUST accept any lower minor client. A client MUST
  inspect advertised capabilities and MUST NOT use a feature the server did not
  advertise.
- Unknown JSON fields MUST be ignored.
- Unknown event names MUST be ignored.
- Unknown response fields MUST be ignored.
- Unknown operations MUST return `unknown_op`, not crash.
- An old client connecting to a new server sees the old fields and events it
  understands. A new client connecting to an old server must degrade or fail
  with a clear `unsupported_capability` error.
- The daemon SHOULD support the current major and, during a transition, the
  previous major on the same socket via negotiation. In v1 only major 1 exists.

### 13.1 Capability names

| Capability | Meaning |
| --- | --- |
| `ansi-snapshot` | Supports the snapshot replay format in §10 (required) |
| `truecolor` | Supports 24-bit SGR |
| `mouse` | Supports mouse input encoding |
| `clipboard-read` | May request clipboard content through terminal sequences |
| `clipboard-write` | May accept OSC 52 writes (still subject to policy) |
| `control` | May request the `control` role |
| `resize-policy` | Understands and honors `pane_resized` and size policy |
| `scrollback-reflow` | Can reproduce server-side reflow on resize |
| `multi-workspace` | Can select workspaces other than `main` |

Capabilities not listed are unsupported. A capability name is stable once
published.

### 13.2 Change process

Any change to this document requires:

1. A protocol changelog entry with date and version.
2. A version bump in `src/proto/version.h` (or equivalent).
3. Updated golden fixtures.
4. A compatibility statement: old client behavior, old server behavior.
5. An ADR for architectural changes.

---

## 14. Security Considerations

- Transport authentication is external: Unix peer credentials locally, SSH
  remotely. The protocol MUST NOT be exposed on a network listener in v1.
- The daemon MUST validate every field before acting. Reject oversized frames
  before allocating their payload.
- The daemon MUST NOT interpolate client strings into a shell, a filename
  pattern, or a command line. Profiles use explicit argv arrays.
- Pane IDs, tab IDs, and layout node IDs are capability-like: possessing a
  valid ID authorizes operations on that object, subject to role. Do not leak
  IDs to unauthorized clients.
- Terminal output is untrusted. OSC 52, OSC 8, notifications, and title changes
  are policy-controlled on the client.
- Snapshot replay MUST NOT include side-effect sequences. Clients MUST suppress
  side effects while replaying.
- Clients MUST NOT auto-open URLs or auto-run commands from terminal output.
- The bridge MUST NOT log protocol bytes. Daemon logs MUST NOT contain terminal
  output at normal levels.
- A compromised client with `control` can type into any pane, create processes
  as the daemon user, and close tabs. This is equivalent to SSH access; do not
  grant `control` to untrusted devices. Use `view` for monitoring/read-only
  clients.
- The daemon runs as the user, never root. Systemd hardening must not break
  interactive shells (do not set `NoNewPrivileges`, `ProtectHome`, or
  `ProtectSystem` by default; users need `sudo`, builds, and package managers
  inside their terminals). Rely on user isolation, socket permissions, and
  transport authentication.

---

## 15. Examples

### 15.1 Local attach (abridged)

```
C→S  JSON   {"id":1,"op":"hello","params":{"proto":{"major":1,"minor":0},
              "client":{"id":"...","name":"qqk","version":"0.1.0",
              "platform":"linux"},"capabilities":["ansi-snapshot","truecolor"]}}
S→C  JSON   {"id":1,"ok":true,"result":{"proto":{"major":1,"minor":0},
              "server":{...},"capabilities":[...],"limits":{...},
              "workspaces":[{"id":"main","name":"main","revision":42}]}}

C→S  JSON   {"id":2,"op":"attach","params":{"workspace":"main",
              "role":"control","size":{"cols":120,"rows":40}}}
S→C  JSON   {"id":2,"ok":true,"result":{"connection_id":"...",
              "workspace":"main","role":"control"}}

S→C  JSON   {"event":"workspace_state","data":{"workspace":{...},"panes":[...]}}
S→C  JSON   {"event":"snapshot_begin","data":{"pane":7,"cols":120,"rows":40,
              "history_lines":10000,"screen_lines":40,"alternate":false,
              "encoding":"UTF-8","revision":42}}
S→C  BIN    [0x03][pane=7][ESC c ... history ... screen ... ESC [ 0 m]
S→C  JSON   {"event":"snapshot_end","data":{"pane":7}}
S→C  JSON   {"event":"ready","data":{"workspace":"main","connection_id":"..."}}

S→C  BIN    [0x02][pane=7]["$ "]
C→S  BIN    [0x04][pane=7]["ls\r"]
S→C  BIN    [0x02][pane=7]["file1  file2\r\n$ "]
```

### 15.2 Remote attach

```
qqk connect vps
  → ssh -T -o BatchMode=yes -o RequestTTY=no -- vps qqk bridge
  → qqk bridge connects to /run/user/1000/qqk/daemon.sock on vps
  → protocol as above
```

### 15.3 Create a tab and split it

```
C→S  JSON {"id":30,"op":"new_tab","params":{"profile":"default","cwd":"/srv"}}
S→C  JSON {"id":30,"ok":true,"result":{"tab":"01J...","pane":12,"revision":43}}
S→C  JSON {"event":"workspace_state","data":{...}}
S→C  JSON {"event":"snapshot_begin","data":{"pane":12,...}}
S→C  BIN  [0x03][pane=12][...]
S→C  JSON {"event":"snapshot_end","data":{"pane":12}}

C→S  JSON {"id":36,"op":"new_pane","params":{"tab":"01J...","target":12,
             "split":"column","profile":"default","ratio":0.5}}
S→C  JSON {"id":36,"ok":true,"result":{"pane":13,"node":"01J...","revision":44}}
S→C  JSON {"event":"workspace_state","data":{...}}
S→C  JSON {"event":"snapshot_begin","data":{"pane":13,...}}
S→C  BIN  [0x03][pane=13][...]
S→C  JSON {"event":"snapshot_end","data":{"pane":13}}
```

### 15.4 Resize

```
C→S  JSON {"id":21,"op":"resize","params":{"size":{"cols":80,"rows":24}}}
S→C  JSON {"event":"pane_resized","data":{"pane":7,"size":{"cols":80,"rows":24},
             "revision":45}}
S→C  JSON {"event":"pane_resized","data":{"pane":13,"size":{"cols":80,"rows":11},
             "revision":45}}
```

---

## 16. Open Issues

These are unresolved and MUST be decided before the related feature ships.
Changing any of them is a protocol change.

1. **Snapshot fidelity for graphics protocols.** Sixel, kitty graphics, and
   inline images are not covered. Decide whether v1 refuses panes using them,
   approximates, or adds a graphics capability.
2. **History paging.** v1 replays full history at attach. For very large
   histories or mobile links, add an on-demand `history_fetch` operation.
3. **Per-client active tab.** v1 shares active tab/pane. If independent focus
   is adopted, `activate_tab`/`focus_pane` become local and new events are
   needed for "who is viewing what".
4. **Resize reflow divergence.** Confirm that all supported clients can
   reproduce the server's Konsole reflow. Otherwise mandate a full snapshot
   after resize.
5. **Clipboard.** Define whether `clipboard-read`/`clipboard-write` are
   capabilities, policy settings, or both, and how confirmations work over a
   remote connection.
6. **Profile editing.** Decide whether clients can create/edit server profiles
   over the protocol or only by editing files on the daemon host.
7. **Multiple workspaces.** v1 has one. Decide the workspace creation/deletion
   operations and whether they are per-client or global.
8. **Transport for Android.** Keep SSH-only or add an authenticated direct
   transport. A direct transport requires a threat model and new security
   review.
9. **Compression.** SSH compression is optional. Decide whether the protocol
   adds a compressed frame type for history on slow links.
10. **Session persistence across daemon restart.** v1 does not resurrect
    processes. If a supervisor model is added, the protocol needs a generation
    identifier and a reattach handshake.

---

## Appendix A. Protocol Changelog

| Version | Date | Change |
| --- | --- | --- |
| 1.0-draft | 2026-12-02 | Initial draft: framing, handshake, attach, snapshots, input, resize, structure, events, errors, versioning, security. Unimplemented. |
| 1.0-draft | 2026-12-02 | Clarify that snapshot generation may use captured PTY output; M1 uses a sanitized 4 MiB replay. |
| 1.0-draft | 2026-12-02 | M2 reference daemon emits the canonical screen-model ANSI snapshot; wire messages unchanged. |
| 1.0-draft | 2026-12-02 | M2 daemon implements tab and split-pane structural operations from §8; wire messages unchanged. |

When this document changes, add a row here and bump the protocol version in the
implementation. Do not edit history silently.
