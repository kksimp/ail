#!/usr/bin/env python3
"""Check that relative links in the Markdown docs resolve to existing files,
and that every fenced block is closed before the next one opens.

Run with `python3 -I tools/check-doc-links.py` from the repository root.
Exits 1 when any link is broken or any block is left open. Anchors are not checked.
"""
import os
import re
import sys

LINK = re.compile(r"\]\(([^)\s]+)\)")
CODE = re.compile(r"`[^`]*`")
ROOTS = ["README.md", "AGENTS.md", "docs"]
PLACEHOLDER = "NNNN-file.md"


def markdown_files():
    for root in ROOTS:
        if os.path.isfile(root):
            yield root
        for dirpath, _, names in os.walk(root):
            for name in names:
                if name.endswith(".md"):
                    yield os.path.join(dirpath, name)


broken = []
open_blocks = []
for path in sorted(markdown_files()):
    with open(path, encoding="utf-8") as f:
        opened = 0
        for lineno, line in enumerate(f, 1):
            if line.startswith("```"):
                if opened and line.strip() != "```":
                    open_blocks.append(f"{path}:{opened}: this block is not closed before line {lineno}")
                    opened = lineno
                else:
                    opened = 0 if opened else lineno
            line = CODE.sub("", line)
            for target in LINK.findall(line):
                if re.match(r"[a-z]+:|#", target) or "." not in target:
                    continue
                file_part = target.split("#", 1)[0]
                if not file_part or file_part == PLACEHOLDER:
                    continue
                resolved = os.path.normpath(os.path.join(os.path.dirname(path), file_part))
                if not os.path.exists(resolved):
                    broken.append(f"{path}:{lineno}: {target}")
        if opened:
            open_blocks.append(f"{path}:{opened}: this block is never closed")

for line in broken + open_blocks:
    print(line)
print(f"broken links: {len(broken)}")
print(f"open blocks: {len(open_blocks)}")
sys.exit(1 if broken or open_blocks else 0)
