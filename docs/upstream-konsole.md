<!--
SPDX-FileCopyrightText: 2026 The Qquake Authors
SPDX-License-Identifier: GPL-3.0-only
-->

# Upstream Konsole Pin

Qquake vendors a pinned subset of Konsole's terminal core. This file is the
authoritative record of what was imported and why.

## Pin

| Field | Value |
| --- | --- |
| Repository | `https://invent.kde.org/utilities/konsole` |
| Local reference checkout | `../konsole/` |
| Commit | `355211572f6811c7bbbbb475e0cf5e7e538ee9cc` |
| Commit date | 2026-12-02 |
| Upstream describe | `v24.01.90-1206-g355211572` |
| License | GPL-2.0-or-later |

## Imported core

The following upstream files are vendored under `third_party/konsole-core/`.
They retain their original SPDX headers and the `Konsole` namespace.

| Area | Upstream files | Purpose |
| --- | --- | --- |
| PTY | `src/Pty.*` | Linux PTY process wrapper |
| Emulation | `src/Emulation.*`, `src/Vt102Emulation.*` | VT/xterm parser and screen state |
| Screen | `src/Screen.*`, `src/ScreenWindow.*` | Character grid, cursor, scrollback view |
| Characters | `src/characters/*` | Cell model, width tables, Hangul, extended chars |
| Decoders | `src/decoders/*` | Plain text/HTML decoding surface |
| History | `src/history/HistoryScroll.*`, `HistoryType.*`, `HistoryScrollNone.*`, `HistoryTypeNone.*` | Abstract history API; Qquake supplies its own capped scrollback |
| Keyboard | `src/keyboardtranslator/*` | Keyboard translator model and loaders |
| URLs | `src/EscapeSequenceUrlExtractor.*` | OSC 8/URL extraction |
| Kitty keys | `src/KittyKeyMap.*`, `src/WinKeys.h` | Kitty/win32 keyboard protocol support |
| Enums | `src/Enumeration.h` | Cursor/terminal enums |
| Colors | `src/colorscheme/ColorScheme.cpp` table | Replaced with a minimal default palette in Qquake |

## Compatibility layer (Qquake-authored)

The upstream core expects the Konsole application/widget stack. Qquake provides
small GPL-3.0-only stubs or replacement headers:

- `config-konsole.h`: feature macros; XKB, DBus, X11, Kapsule, and libssh off.
- `konsoleprivate_export.h`: empty export macro.
- `konsoledebug.h` / `charactersdebug.h`: QLoggingCategory shims.
- `KonsoleSettings.h`: headless defaults.
- `terminalDisplay/TerminalDisplay.h`, `TerminalColor.h`, `TerminalFonts.h`:
  compile-only widget surface. The daemon never instantiates a display; all
  calls into the widget layer are guarded to null.
- `session/SessionController.h`: compile-only monitor-prompt stub.
- `colorscheme/ColorScheme.*`: minimal default palette used by ANSI encoding
  and the Qquake renderer.

## Local patches

- `Emulation`: public `currentScreen()` and `isAlternateScreen()` accessors.
- `Screen`: `writeToStream()` made public; widget/session notification calls
  null-guarded; zsh reflow heuristic removed because it depends on
  `SessionController`.
- `Vt102Emulation`: removed `Session`/`SessionController`/`SessionManager`
  includes and the profile-change session lookup; notification, clipboard,
  cursor-color, and cursor-shape paths are guarded or skipped when headless;
  `terminalMode()` exposes the mode array for snapshot restoration;
  `_charset` is zero-initialized (fixes an upstream UBSan warning).
- `CharacterColor`: `termColor()` marked `const`.
- XKB support disabled; UTF-8 decoding used by the daemon.
- `Pty`: Windows/Flatpak/KSandbox paths removed; environment layering and a
  5-second launch timeout; utmp disabled.

Qquake's capped in-memory scrollback is in `src/core/terminalhistory.*`, not
imported from Konsole's file-backed history implementation.

## M2 snapshot and rendering

- `src/core/ansidecoder.*` converts `Screen` rows into canonical ANSI SGR with
  a cursor-position suffix.
- `src/core/terminalmodel.*` owns `Vt102Emulation`, the history, and a
  `ScreenWindow`; it feeds PTY output and produces snapshots.
- `src/ui/terminalview.*` paints `ScreenWindow::getImage()` cells with QPainter;
  Qquake does not vendor Konsole's `TerminalDisplay` implementation yet.
- `src/ui/colorscheme.*` parses Konsole `.colorscheme` files; the bundled
  `QquakeDark` scheme is Qquake-authored.
- `src/ui/keyboardlayout.*` and `data/keyboard-layouts/default.keytab` load
  Konsole-compatible keytabs for client-side input encoding.
- `src/core/profiles.*` reads Konsole-compatible `.profile` files for
  server-side program/cwd/environment selection.
- The daemon uses the same core as the client mirror, so both sides share cell
  width, SGR, and reflow behavior.

## Deliberately not imported

- `MainWindow`, `Application`, `Part`, `Session`, `SessionManager`,
  `SessionController`, `TerminalDisplay` implementation, settings dialogs,
  profiles, color-scheme manager, filters, plugins, and branding.
- File-backed history and profile/keytab UI. Qquake will add compatible
  loaders incrementally.

## Sync procedure

1. Update `../konsole/` to the intended upstream commit (do not modify it).
2. Diff imported files against the pinned commit.
3. Port only daemon/client-relevant changes; keep patches small and documented
   here.
4. Preserve upstream headers; update the pin and this file in the same change.
5. Run `ctest --preset debug`, including the terminal-model replay and GUI
   renderer tests.
6. Run `reuse lint`; imported files stay GPL-2.0-or-later, Qquake stubs are
   GPL-3.0-only.
