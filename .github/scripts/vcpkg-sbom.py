#!/usr/bin/env python3
# Copyright (c) 2026 dirkjink
# Distributed under the terms of the MIT License.
# SPDX-License-Identifier: MIT
"""Write the SBOM of the workspace: its packages and their vcpkg dependencies.

The root package is the workspace (beezer), versioned by the
project() call in the top-level CMakeLists.txt. It CONTAINS every package the
workspace adds with add_subdirectory(), each with the version of its own
project() call, and DEPENDS_ON every vcpkg port.

vcpkg writes an SPDX 2.3 document for every installed port
(<installed>/<triplet>/share/<port>/vcpkg.spdx.json): the port itself (with a
pkg:vcpkg purl), the binary it generates and the upstream sources it was
built from (downloadLocation git+https://github.com/<owner>/<repo>@<ref> ...).
This script folds them into a single SPDX 2.3 document - the SBOM of what
ships. Beezer also ships code that vcpkg does not install: NewGUI (the git
submodule external/NewGUI, at the commit the superproject records), Haiku's
Storage and Support Kit (the package libhaiku_kits, Haiku's code at the
commit in OWN_LICENSES) and OpenTracker's RegExp (beezer/beezer/RegExString).
They are packages of their own with their licenses, NewGUI with its git
commit, so that the scan can look it up.

Only the ports of a vcpkg install WITHOUT test-only features belong in it:
test-only dependencies such as GoogleTest reach no consumer. Build tools are
not shipped either and are left out: vcpkg's helper ports (vcpkg-cmake,
vcpkg-cmake-config ... by their name prefix) and the host tools in
BUILD_TOOL_PORTS. They land in the same installed tree because the host
triplet equals the target triplet.

The output is deterministic: sorted packages, and the creation time is
SOURCE_DATE_EPOCH (the commit time if unset), so the same commit gives the
same SBOM byte for byte.

Usage: python3 .github/scripts/vcpkg-sbom.py <installed>/<triplet> <output.spdx.json>
"""

import hashlib
import json
import os
import re
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

NAME = "Beezer"
REPO_URL = "https://github.com/dirkjink/Beezer"
LICENSE = "BSD-3-Clause"
COPYRIGHT = (
    "Copyright (c) 2009, Ramshankar (aka Teknomancer); Copyright (c) 2011, Chris Roberts; "
    "Copyright 2026, Beezer contributors"
)
# The workspace's packages under another license than Beezer's: Haiku's code
# (libhaiku_kits/README.md names the commit).
OWN_LICENSES = {
    "libhaiku_kits": (
        "MIT",
        "Copyright Haiku, Inc. and its contributors",
        "Haiku's code from https://github.com/haiku/haiku at commit "
        "b1d497bb69d2f560a99e4c4f8e648b70a5c3efc7, with Beezer's changes",
    ),
}
# Code from elsewhere inside a package of Beezer's: name, SPDX id, license,
# copyright, where it lies.
VENDORED = [
    (
        "OpenTracker RegExp",
        "SPDXRef-RegExString",
        "LicenseRef-OpenTracker",
        "Copyright (c) 1991-2000, Be Incorporated",
        "beezer/beezer/RegExString",
    ),
]
BUILD_TOOL_PREFIX = "vcpkg-"
# Host-only dependencies of ports, used while building, not linked.
BUILD_TOOL_PORTS = {"pkgconf"}
PROJECT_RE = re.compile(r"^\s*project\(\s*([\w-]+)\s+VERSION\s+([0-9][0-9.]*)", re.MULTILINE)
SUBDIRECTORY_RE = re.compile(r"^\s*add_subdirectory\(\s*([\w./-]+)", re.MULTILINE)


def project_version(cmake_lists: Path) -> tuple[str, str]:
    """The name and version of the project() call in a CMakeLists.txt."""
    m = PROJECT_RE.search(cmake_lists.read_text(encoding="utf-8"))
    if m is None:
        sys.exit(f"error: {cmake_lists} has no project(<name> VERSION <x.y.z> ...)")
    return m.group(1), m.group(2)


def creation_time() -> str:
    epoch = os.environ.get("SOURCE_DATE_EPOCH")
    if epoch is None:
        epoch = subprocess.run(
            ["git", "log", "-1", "--format=%ct"], capture_output=True, text=True, check=True
        ).stdout.strip()
    return datetime.fromtimestamp(int(epoch), tz=timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def own_package(name: str, version: str, spdx_id: str) -> dict:
    license_id, copyright_text, comment = OWN_LICENSES.get(name, (LICENSE, COPYRIGHT, None))
    package = {
        "name": name,
        "SPDXID": spdx_id,
        "versionInfo": version,
        "downloadLocation": f"git+{REPO_URL}.git",
        "licenseConcluded": license_id,
        "licenseDeclared": license_id,
        "copyrightText": copyright_text,
        "filesAnalyzed": False,
    }
    if comment is not None:
        package["comment"] = comment
    return package


def submodule_commit(path: str) -> str:
    """The commit the superproject records for the submodule at path."""
    entry = subprocess.run(
        ["git", "ls-tree", "HEAD", path], capture_output=True, text=True, check=True
    ).stdout.split()
    return entry[2]


def external_packages(root_id: str) -> tuple[list, list]:
    """NewGUI and the vendored code, with the root's DEPENDS_ON / CONTAINS."""
    packages, relationships = [], []
    newgui_commit = submodule_commit("external/NewGUI")
    _, newgui_version = project_version(Path("external/NewGUI/CMakeLists.txt"))
    packages.append(
        {
            "name": "NewGUI",
            "SPDXID": "SPDXRef-NewGUI",
            "versionInfo": f"{newgui_version}+{newgui_commit[:12]}",
            "downloadLocation": f"git+https://github.com/dirkjink/NewGUI@{newgui_commit}",
            "licenseConcluded": "MIT",
            "licenseDeclared": "MIT",
            "copyrightText": "Copyright 2026, The NewGUI Authors",
            "filesAnalyzed": False,
            "externalRefs": [
                {
                    "referenceCategory": "PACKAGE-MANAGER",
                    "referenceType": "purl",
                    "referenceLocator": f"pkg:github/dirkjink/NewGUI@{newgui_commit}",
                }
            ],
        }
    )
    relationships.append(
        {"spdxElementId": root_id, "relationshipType": "DEPENDS_ON", "relatedSpdxElement": "SPDXRef-NewGUI"}
    )
    for name, spdx_id, license_id, copyright_text, path in VENDORED:
        packages.append(
            {
                "name": name,
                "SPDXID": spdx_id,
                "versionInfo": "NOASSERTION",
                "downloadLocation": "NOASSERTION",
                "licenseConcluded": license_id,
                "licenseDeclared": license_id,
                "copyrightText": copyright_text,
                "filesAnalyzed": False,
                "comment": f"Carried in Beezer's tree under {path}",
            }
        )
        relationships.append(
            {"spdxElementId": root_id, "relationshipType": "CONTAINS", "relatedSpdxElement": spdx_id}
        )
    return packages, relationships


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    triplet_dir = Path(sys.argv[1])
    output = Path(sys.argv[2])
    top = Path("CMakeLists.txt")
    _, version = project_version(top)

    root_id = "SPDXRef-workspace"
    root = own_package(NAME, version, root_id)
    root["externalRefs"] = [
        {
            "referenceCategory": "PACKAGE-MANAGER",
            "referenceType": "purl",
            "referenceLocator": f"pkg:github/dirkjink/Beezer@v{version}",
        }
    ]
    packages = [root]
    relationships = [
        {"spdxElementId": "SPDXRef-DOCUMENT", "relationshipType": "DESCRIBES", "relatedSpdxElement": root_id}
    ]

    # The workspace's own packages, in the order the top-level CMakeLists.txt
    # adds them; the submodules follow below.
    for subdir in SUBDIRECTORY_RE.findall(top.read_text(encoding="utf-8")):
        if subdir.startswith("external/"):
            continue
        name, package_version = project_version(Path(subdir) / "CMakeLists.txt")
        package_id = f"SPDXRef-package-{name}"
        packages.append(own_package(name, package_version, package_id))
        relationships.append(
            {"spdxElementId": root_id, "relationshipType": "CONTAINS", "relatedSpdxElement": package_id}
        )

    external, external_relationships = external_packages(root_id)
    packages += external
    relationships += external_relationships

    ports = sorted(triplet_dir.glob("share/*/vcpkg.spdx.json")) if triplet_dir.is_dir() else []
    for spdx in ports:
        port = spdx.parent.name
        if port.startswith(BUILD_TOOL_PREFIX) or port in BUILD_TOOL_PORTS:
            continue
        doc = json.loads(spdx.read_text(encoding="utf-8"))
        # The IDs are unique per document only; prefixed with the port they
        # stay unique in the aggregate.
        rename = {p["SPDXID"]: f"SPDXRef-{port}-{p['SPDXID'].removeprefix('SPDXRef-')}" for p in doc["packages"]}
        for package in doc["packages"]:
            copied = {k: v for k, v in package.items() if k != "hasFiles"}
            copied["SPDXID"] = rename[package["SPDXID"]]
            copied.setdefault("filesAnalyzed", False)
            packages.append(copied)
        for rel in doc.get("relationships", []):
            if rel["spdxElementId"] in rename and rel["relatedSpdxElement"] in rename:
                relationships.append(
                    {
                        "spdxElementId": rename[rel["spdxElementId"]],
                        "relationshipType": rel["relationshipType"],
                        "relatedSpdxElement": rename[rel["relatedSpdxElement"]],
                    }
                )
        port_id = rename.get("SPDXRef-port")
        if port_id is not None:
            relationships.append(
                {"spdxElementId": root_id, "relationshipType": "DEPENDS_ON", "relatedSpdxElement": port_id}
            )

    packages[1:] = sorted(packages[1:], key=lambda p: p["SPDXID"])
    relationships.sort(key=lambda r: (r["spdxElementId"], r["relationshipType"], r["relatedSpdxElement"]))
    content = json.dumps({"packages": packages, "relationships": relationships}, sort_keys=True)
    document = {
        "spdxVersion": "SPDX-2.3",
        "dataLicense": "CC0-1.0",
        "SPDXID": "SPDXRef-DOCUMENT",
        "name": f"{NAME}-{version}",
        # Unique per content, as SPDX requires, and still deterministic.
        "documentNamespace": f"{REPO_URL}/sbom/{version}-{hashlib.sha256(content.encode()).hexdigest()[:16]}",
        "creationInfo": {
            "created": creation_time(),
            "creators": [f"Tool: {NAME} .github/scripts/vcpkg-sbom.py", "Tool: vcpkg"],
        },
        "packages": packages,
        "relationships": relationships,
    }
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(document, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    own = sum(1 for r in relationships if r["relationshipType"] == "CONTAINS")
    shipped = sum(1 for r in relationships if r["relationshipType"] == "DEPENDS_ON")
    print(f"wrote {output}: {own} workspace packages, {shipped} shipped vcpkg ports, {len(packages)} packages")


if __name__ == "__main__":
    main()
