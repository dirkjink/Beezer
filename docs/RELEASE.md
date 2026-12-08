# Releases

A release is the whole workspace at a tag `vX.Y.Z`. The workflow
`.github/workflows/release.yml` attaches four assets to the GitHub release:
the source archive, the program for Linux x86_64, the SBOM and a signed SLSA
provenance. For a C++ workspace the source archive is the published
artifact: a vcpkg port or a package build downloads it. Beezer is a program,
so the program is an asset too.

## Making a release

1. **Version commit** (by pull request): set the workspace version in the
   top-level `CMakeLists.txt`, `project(beezer-workspace VERSION X.Y.Z ...)`,
   and in `vcpkg.json` (`version-semver`). The release workflow stops if
   either does not match the tag; a pre-release
   tag `vX.Y.Z-rc.N` releases the version `X.Y.Z`. The packages keep their
   own versions in their `project()` calls; raise them when their API
   changes (`SameMajorVersion` compatibility of the installed package
   configuration). Beezer: the program package `beezer` has the version of
   the release, which its about window shows; the workflow checks
   `beezer/CMakeLists.txt` as well.
2. **Release** on GitHub with the tag `vX.Y.Z` on the merged commit in `master`.
   The workflow builds from the tag:
   - `beezer-X.Y.Z.tar.gz`, the source archive: `git archive` of
     the workspace plus the contents of every submodule
     (`.github/scripts/source-archive.sh`; GitHub's own *Source code*
     archives leave submodules empty, [THIRD_PARTY.md](THIRD_PARTY.md#recipes)),
   - `beezer-X.Y.Z-linux-x86_64.tar.gz`, the program: built with the preset
     `package` (GCC 13, stripped) twice from the source archive at different
     paths, compared, and installed as the component `beezer` (`bin/`,
     `share/`: icons, pictures, manual, desktop file, AppStream metadata and
     the licenses of everything in it; `.github/scripts/release-assets.sh`),
   - `beezer-X.Y.Z.spdx.json`, the SBOM ([VCPKG.md](VCPKG.md#sbom-and-vulnerability-scan)),
   - `beezer-X.Y.Z.intoto.jsonl`, the SLSA provenance of all three,
     signed via Sigstore by the SLSA generator.

   The names carry the full version of the tag without `v`, for a
   pre-release e.g. `beezer-0.1.0-rc.1.tar.gz`; so does the prefix
   inside the archive. A failed or missing upload is repeated with the
   workflow's manual run (input: the existing tag); it replaces the assets
   with identical bytes.

## Reproducibility

All timestamps come from the tagged commit (`SOURCE_DATE_EPOCH`), and the
workflow builds the archive twice and compares the bytes. Every copy of the
source archive can be rebuilt and checked against the release asset:

```sh
git switch --detach vX.Y.Z && git submodule update --init --recursive
.github/scripts/source-archive.sh beezer-X.Y.Z check.tar.gz && sha256sum check.tar.gz
gh release download vX.Y.Z --pattern beezer-X.Y.Z.tar.gz --output - | sha256sum
```

Beezer: the program as well, with GCC 13 and `VCPKG_ROOT` set; the script
writes both archives and their checksums:

```sh
CC=gcc-13 CXX=g++-13 .github/scripts/release-assets.sh X.Y.Z /tmp/assets
gh release download vX.Y.Z --pattern '*.tar.gz' --dir /tmp/release && sha256sum /tmp/release/*
```

Without submodules, the first two lines give the same bytes as
`git archive --format=tar --prefix=beezer-X.Y.Z/ vX.Y.Z | gzip -9n`.

## Verifying the provenance

With [slsa-verifier](https://github.com/slsa-framework/slsa-verifier):

```sh
slsa-verifier verify-artifact beezer-X.Y.Z.tar.gz \
  --provenance-path beezer-X.Y.Z.intoto.jsonl \
  --source-uri github.com/dirkjink/Beezer --source-tag vX.Y.Z
```

The SLSA generator is referenced by its tag, not by a commit SHA like every
other action: its trusted builder supports only tag references. Scorecard's
Pinned-Dependencies check flags this one reference on purpose.
