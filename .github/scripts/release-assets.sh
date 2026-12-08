#!/usr/bin/env bash
# Copyright 2026, Beezer contributors.
# Distributed under the terms of the MIT License.
# SPDX-License-Identifier: MIT
#
# Builds the release assets of Beezer from the checked-out commit (with the
# submodule external/NewGUI), reproducibly: every timestamp comes from the
# commit (SOURCE_DATE_EPOCH), the archives are packed in a fixed order with
# fixed owners and modes, and the program is built twice at different paths
# and compared before it is packed.
#
#   beezer-<version>.tar.gz              the sources, NewGUI included
#                                        (source-archive.sh, as in the
#                                        template cmake-canonical)
#   beezer-<version>-linux-x86_64.tar.gz the program as built by the preset
#                                        "package", stripped, and installed
#                                        (component beezer: bin/, share/:
#                                        its icons, pictures, manual, desktop
#                                        file and the licenses)
#
# Usage: .github/scripts/release-assets.sh <version> <output directory>
# Needs VCPKG_ROOT, and the compiler in CC/CXX (the release uses gcc-13).

set -euo pipefail
if (($# != 2)); then
	echo "usage: $0 <version> <output directory>" >&2
	exit 2
fi

version=$1
out=$(realpath -m "$2")
mkdir -p "$out"
cd "$(git rev-parse --show-toplevel)"
export SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-$(git log -1 --format=%ct)}"

# The sources: the commit with the contents of the submodule
.github/scripts/source-archive.sh "beezer-$version" "$out/beezer-$version.tar.gz"

# The program: from two copies of the sources at different paths, which must
# give the same bytes (as the job "reproducible" of build.yml checks)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
for dir in "$work/a/beezer" "$work/b/other/place/beezer"; do
	mkdir -p "$dir"
	tar -xzf "$out/beezer-$version.tar.gz" -C "$dir" --strip-components=1
	(cd "$dir" && cmake --preset package > /dev/null && cmake --build --preset package)
done
cmp "$work/a/beezer/build/package/beezer/beezer" "$work/b/other/place/beezer/build/package/beezer/beezer"

# The installation of the component beezer (beezer/cmake/BeezerInstall.cmake):
# the program in bin/, what it loads in share/beezer/, where it finds it from
# bin/ wherever the archive is unpacked, the desktop file, AppStream metadata
# and icon, and the licenses of everything in it in share/doc/beezer/licenses/.
# The preset links the program stripped, so the compared bytes are the
# shipped ones. The libraries' headers and CMake packages are not part of it.
stage="$work/stage"
cmake --install "$work/a/beezer/build/package" --component beezer --prefix "$stage" > /dev/null
# A tar of the staged files, the same bytes for the same files: names in
# order, owner root, modes 644/755, the commit's time, gzip without its own
# name and time.
(cd "$stage" && find . -mindepth 1 -printf '%P\0') | LC_ALL=C sort -z \
	| tar -c -f - -C "$stage" --format=gnu \
		--owner=0 --group=0 --numeric-owner --mode='u+rw,go+r,go-w' \
		--mtime="@$SOURCE_DATE_EPOCH" --transform="s,^,beezer-$version-linux-x86_64/," \
		--no-recursion --null --files-from=- \
	| gzip -9n > "$out/beezer-$version-linux-x86_64.tar.gz"

(cd "$out" && sha256sum "beezer-$version.tar.gz" "beezer-$version-linux-x86_64.tar.gz")
