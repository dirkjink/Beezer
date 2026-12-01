#!/usr/bin/env bash
# Copyright 2026, Beezer contributors.
# Distributed under the terms of the MIT License.
#
# Builds the release assets of Beezer from the checked-out commit (with the
# submodule external/NewGUI), reproducibly: every timestamp comes from the
# commit (SOURCE_DATE_EPOCH), the archives are packed in a fixed order with
# fixed owners and modes, and the program is built twice at different paths
# and compared before it is packed.
#
#   beezer-<version>.tar.gz              the sources, NewGUI included
#   beezer-<version>-linux-x86_64.tar.gz the program as built by the preset
#                                        "package", with its icons, pictures,
#                                        manual and the licenses
#
# Usage: .github/scripts/release-assets.sh <version> <output directory>
# Needs VCPKG_ROOT, and the compiler in CC/CXX (the release uses gcc-13).

set -euo pipefail

version=$1
out=$(realpath -m "$2")
mkdir -p "$out"
export SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-$(git log -1 --format=%ct)}"

# A tar of the files listed (NUL-separated) on stdin, below <prefix>/, the
# same bytes for the same files: names in order, owner root, modes 644/755,
# the commit's time, gzip without its own name and time.
pack() {
	local prefix=$1 archive=$2
	LC_ALL=C sort -z | tar -c -f - --format=gnu \
		--owner=0 --group=0 --numeric-owner --mode='u+rw,go+r,go-w' \
		--mtime="@$SOURCE_DATE_EPOCH" --transform="s,^,$prefix/," \
		--no-recursion --null --files-from=- \
		| gzip -9n > "$archive"
}

# The sources: every file git knows, the submodule's too
git ls-files -z --recurse-submodules | pack "beezer-$version" "$out/beezer-$version.tar.gz"

# The program: from two copies of the sources at different paths, which must
# give the same bytes (as the job "reproducible" of build.yml checks)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
for dir in "$work/a/beezer" "$work/b/other/place/beezer"; do
	mkdir -p "$dir"
	tar -xzf "$out/beezer-$version.tar.gz" -C "$dir" --strip-components=1
	(cd "$dir" && cmake --preset package > /dev/null && cmake --build --preset package)
done
cmp "$work/a/beezer/build/package/beezer" "$work/b/other/place/beezer/build/package/beezer"

# Beside the program: what it loads (icons, pictures, the manual) and the
# licenses of everything in it - Beezer's, NewGUI's, Haiku's kits,
# OpenTracker's RegExp and the vcpkg ports' (their copyright files)
build="$work/a/beezer/build/package"
source="$work/a/beezer"
stage="$work/stage"
mkdir -p "$stage/licenses/vcpkg"
cp "$build/beezer" "$stage/"
cp -r "$build/icons" "$build/images" "$build/docs" "$stage/"
cp "$source/Source/License.txt" "$stage/licenses/Beezer.txt"
cp "$source/external/NewGUI/LICENSE" "$stage/licenses/NewGUI.txt"
cp "$source/Source/HaikuKits/License.md" "$stage/licenses/Haiku.md"
cp "$source/Source/Beezer/RegExString/License.txt" "$stage/licenses/OpenTracker.txt"
for copyright in "$build"/vcpkg_installed/x64-linux/share/*/copyright; do
	port=$(basename "$(dirname "$copyright")")
	case "$port" in vcpkg-*|pkgconf|gtest) continue ;; esac
	cp "$copyright" "$stage/licenses/vcpkg/$port.txt"
done
(cd "$stage" && find . -mindepth 1 -printf '%P\0') \
	| (cd "$stage" && pack "beezer-$version-linux-x86_64" "$out/beezer-$version-linux-x86_64.tar.gz")

(cd "$out" && sha256sum beezer-"$version".tar.gz beezer-"$version"-linux-x86_64.tar.gz)
