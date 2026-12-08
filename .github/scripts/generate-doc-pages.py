#!/usr/bin/env python3
# Copyright 2026, The NewGUI Authors. All rights reserved.
# Distributed under the terms of the MIT License.
# SPDX-License-Identifier: MIT
#
# Taken from NewGUI (.github/scripts/generate-doc-pages.py); Beezer's documents
# also live in subdirectories, whose relative links are resolved from there,
# and images link to their raw file.
"""Copy the project documents into the MkDocs docs_dir.

The README files live where GitHub and the sources expect them (the
repository root, libhaiku_kits, beezer/tests ...). This script copies them to
docs/project/<same path> for the site and rewrites their relative links: to
another copied document onto its copy, to a document in docs/ onto its page
of the site, to any other file not on the site (LICENSE, sources ...) onto
its GitHub URL (an image onto its raw file).

The copies are GENERATED - they must never be checked in or edited by hand,
otherwise they drift from the originals. MkDocs' --strict build fails if this
script did not run first, which is the intended guard.

Usage: python3 .github/scripts/generate-doc-pages.py [output_dir]
"""

import posixpath
import re
import sys
from pathlib import Path

OUTPUT = Path(sys.argv[1] if len(sys.argv) > 1 else "docs/project")
REPO_URL = "https://github.com/dirkjink/Beezer"
RAW_URL = "https://raw.githubusercontent.com/dirkjink/Beezer/master"
DOCUMENTS = [
    "README.md",
    "CONVENTION.md",
    "SECURITY.md",
    "libhaiku_kits/README.md",
    "beezer/data/desktop/README.md",
    "beezer/data/icons/beezer/README.md",
    "beezer/tests/README.md",
]
# Inline Markdown links and images: [text](target) - the target without a
# title; reference-style links are not used in the documents.
LINK_RE = re.compile(r"(!?\[[^\]]*\]\()([^)\s]+)(\))")


def rewriter(document: str):
    """Rewrites the links of the copy of document (a path in the repository)."""
    base = posixpath.dirname(document)

    def rewrite(match: re.Match) -> str:
        target = match.group(2)
        if re.match(r"^[a-z][a-z0-9+.-]*:", target) or target.startswith("#"):
            return match.group(0)
        path, _, anchor = target.partition("#")
        suffix = f"#{anchor}" if anchor else ""
        in_repo = posixpath.normpath(posixpath.join(base, path))
        if in_repo in DOCUMENTS:
            return f"{match.group(1)}{posixpath.relpath(in_repo, base or '.')}{suffix}{match.group(3)}"
        # a document in docs/: its page, from docs/project/<base> up to docs/
        if in_repo.startswith("docs/") and Path(in_repo).is_file():
            page = posixpath.relpath(in_repo, posixpath.join("docs/project", base))
            return f"{match.group(1)}{page}{suffix}{match.group(3)}"
        if match.group(1).startswith("!"):
            return f"{match.group(1)}{RAW_URL}/{in_repo}{match.group(3)}"
        kind = "tree" if Path(in_repo).is_dir() else "blob"
        return f"{match.group(1)}{REPO_URL}/{kind}/master/{in_repo}{suffix}{match.group(3)}"

    return rewrite


def main() -> None:
    for name in DOCUMENTS:
        text = Path(name).read_text(encoding="utf-8")
        note = (
            f"> Kopie von [`{name}`]({REPO_URL}/blob/master/{name}) im Repository,"
            " vom Docs-Workflow erzeugt.\n\n"
        )
        # The note goes below the first heading, so the page title stays.
        heading, sep, rest = text.partition("\n")
        body = LINK_RE.sub(rewriter(name), rest)
        target = OUTPUT / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(f"{heading}{sep}\n{note}{body.lstrip(chr(10))}", encoding="utf-8")
    print(f"wrote {len(DOCUMENTS)} documents to {OUTPUT}")


if __name__ == "__main__":
    main()
