#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

"""Checks repository documentation for missing files, broken links, and version drift."""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

REQUIRED_FILES = [
    "AGENTS.md",
    "CMakeLists.txt",
    "CMakePresets.json",
    "README.md",
    "REUSE.toml",
    "LICENSES/GPL-2.0-or-later.txt",
    "LICENSES/GPL-3.0-only.txt",
    "data/color-schemes/QquakeDark.colorscheme",
    "data/keyboard-layouts/default.keytab",
    "data/systemd/qqk.service",
    "docs/protocol.md",
    "docs/upstream-konsole.md",
    "docs/decisions/README.md",
    "docs/decisions/ADR-0001-daemon-client-split.md",
    "docs/decisions/ADR-0002-ssh-stdio-bridge.md",
    "docs/decisions/ADR-0003-single-binary.md",
    "docs/decisions/ADR-0004-konsole-core-reuse.md",
    "docs/decisions/ADR-0005-ansi-snapshot-replay.md",
    "docs/decisions/ADR-0006-one-workspace-v1.md",
    "docs/decisions/ADR-0007-gpl-3.0-only.md",
    "src/main.cpp",
    "src/proto/version.h",
    "tests/protocol/frame_test.cpp",
    "tests/protocol/golden/hello_frame.hex",
]

LINK_RE = re.compile(r"\[[^\]]*\]\(([^)]+)\)")
IGNORED_PARTS = {".git", "build", "third_party", ".cache"}
IGNORED_TARGET_PREFIXES = ("http://", "https://", "mailto:", "#")


def fail(errors: list[str], message: str) -> None:
    errors.append(message)


def check_required_files(errors: list[str]) -> None:
    for relative in REQUIRED_FILES:
        if not (ROOT / relative).is_file():
            fail(errors, f"missing required file: {relative}")


def check_markdown_links(errors: list[str]) -> None:
    for markdown in sorted(ROOT.rglob("*.md")):
        if any(part in IGNORED_PARTS for part in markdown.parts):
            continue
        text = markdown.read_text(encoding="utf-8")
        for match in LINK_RE.finditer(text):
            target = match.group(1).strip()
            if target.startswith(IGNORED_TARGET_PREFIXES):
                continue
            target = target.split("#", 1)[0]
            if not target:
                continue
            resolved = (markdown.parent / target).resolve()
            try:
                resolved.relative_to(ROOT)
            except ValueError:
                fail(errors, f"{markdown.relative_to(ROOT)}: link escapes repository: {target}")
                continue
            if not resolved.exists():
                fail(errors, f"{markdown.relative_to(ROOT)}: broken link: {target}")


def check_protocol_version(errors: list[str]) -> None:
    protocol_doc = (ROOT / "docs/protocol.md").read_text(encoding="utf-8")
    doc_match = re.search(r"\*\*Protocol version:\*\*\s*(\d+)\.(\d+)", protocol_doc)
    if not doc_match:
        fail(errors, "docs/protocol.md: missing '**Protocol version:** major.minor'")
        return

    version_header = (ROOT / "src/proto/version.h").read_text(encoding="utf-8")
    major_match = re.search(r"ProtocolMajor\s*=\s*(\d+)", version_header)
    minor_match = re.search(r"ProtocolMinor\s*=\s*(\d+)", version_header)
    if not major_match or not minor_match:
        fail(errors, "src/proto/version.h: missing ProtocolMajor/ProtocolMinor constants")
        return

    doc_version = (int(doc_match.group(1)), int(doc_match.group(2)))
    code_version = (int(major_match.group(1)), int(minor_match.group(1)))
    if doc_version != code_version:
        fail(
            errors,
            f"protocol version drift: docs/protocol.md says {doc_version[0]}.{doc_version[1]}, "
            f"src/proto/version.h says {code_version[0]}.{code_version[1]}",
        )


def check_protocol_changelog(errors: list[str]) -> None:
    protocol_doc = (ROOT / "docs/protocol.md").read_text(encoding="utf-8")
    if "## Appendix A. Protocol Changelog" not in protocol_doc:
        fail(errors, "docs/protocol.md: missing protocol changelog appendix")
    if "| Version | Date | Change |" not in protocol_doc:
        fail(errors, "docs/protocol.md: protocol changelog table is missing")


def main() -> int:
    errors: list[str] = []
    check_required_files(errors)
    check_markdown_links(errors)
    check_protocol_version(errors)
    check_protocol_changelog(errors)

    if errors:
        for error in errors:
            print(f"docs check: {error}", file=sys.stderr)
        return 1

    print("docs check: passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
