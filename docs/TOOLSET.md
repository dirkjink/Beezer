# Toolset

The tools Beezer is built, tested, checked and documented with, and their
versions. *Supported* means: the workspace configures, builds, tests and passes
every check with that version. The *Tested* column names the versions that
actually ran against Beezer in December 2026, on Ubuntu 24.04.5 LTS: in CI
(GitHub's runner image `ubuntu-24.04`, version 20261129) or locally. A lower
bound is given with its reason; where Beezer did not test the bound itself,
the row says where it comes from.

## Build tools

| Tool | Supported | Tested | Lower bound because |
| --- | --- | --- | --- |
| CMake | 3.28 or newer (policies up to 4.4) | CI 3.31.6 (runner image), locally 4.5.1 | `cmake_minimum_required(VERSION 3.28...4.4)` in every package; 3.28 itself is not tested here |
| CMake for the `tidy` preset | 3.30 or newer | CI 3.31.6 | From the template's tests: before 3.30, `GenerateExportHeader` (`libbeezer/export.hpp`) writes `#if 0` without `NOLINT`, which clang-tidy reports |
| CMake presets schema | 6 | 6 | Workflow presets (`cmake --workflow`) |
| Ninja | 1.11 or newer | CI: the runner image's, locally 1.11.1 | The template's bound; Beezer turns the module scan off (`CMAKE_CXX_SCAN_FOR_MODULES=OFF`), the bound is kept |
| Git | 2.14 or newer, with current security fixes | 2.43.0 (Ubuntu package 1:2.43.0-1ubuntu7.5) | Release notes, not tested: `submodule.recurse` since 2.14 (NewGUI is a submodule) |
| vcpkg | tested version only | registry baseline `277978a` (2026-11-22, NewGUI's, `vcpkg-configuration.json`); CI bootstraps the tool at that commit, locally tool 2026-11-30 | Not determined; see [VCPKG.md](VCPKG.md) |
| Python | 3.12 | CI 3.12 (`setup-python` in the docs workflow, Ubuntu's in the other jobs), locally 3.12.3 | The scripts in `.github/scripts` (SBOM, OSV scan, test evidence, docs pages) |

Git and submodules: recursive clones had a critical vulnerability
(CVE-2024-32002), fixed upstream in 2.39.4, 2.40.2, 2.41.1, 2.42.2, 2.43.4,
2.44.1 and 2.45.1. Distributions backport such fixes without changing the
upstream version (Ubuntu 24.04: from package 1:2.43.0-1ubuntu7.1), so check the
package version, not only `git --version`. Rules and recipes for submodules:
[THIRD_PARTY.md](THIRD_PARTY.md).

The source archive of a release with NewGUI inside
(`.github/scripts/source-archive.sh`, called by `release-assets.sh`) needs more:

- Git 2.19 or newer: the script uses `$displaypath` of
  `git submodule foreach`, documented in 2.19; only 2.43 was tested;
- GNU tar for `--concatenate` (tested: 1.35), and `realpath -m` from GNU
  coreutils (tested: 9.4).

## Compilers

| Compiler | Supported | Tested | Notes |
| --- | --- | --- | --- |
| GCC | 13, 14 | CI 13.3.0 (jobs `Linux (gcc-13)`, the presets, `Reproducible`, `Standalone`, the docs site, the release) and 14.2.0 (job `Linux (gcc-14)`); locally 13.3.0 | The release program is built with GCC 13 (preset `package`) |
| Clang | 19, 20 | CI 19.1.1 (job `Linux (clang-19)`) and 20.1.2 (jobs `Linux (clang-20)`, `Reproducible (ci, clang-20)`); locally 20.1.2 | NewGUI needs Clang 19: 17 and 18 have no `std::expected` with GNU's standard library. Without the module scan, `clang-scan-deps` is not needed |
| MSVC, Apple Clang | not supported | – | Beezer is ported to Linux first (README); the presets use GCC/Clang flags |

## Code quality tools

| Tool | Supported | Tested | Lower bound because |
| --- | --- | --- | --- |
| clang-format | 20 | 20.1.2, CI (job `Format, spelling and submodules`) and locally | Only 20 was run on Beezer; the template found identical output from 15 on |
| clang-tidy | 20 | 20.1.2, CI (job `Preset tidy`) and locally; no findings | The version Beezer's code is free of findings with (`.clang-tidy`, CONVENTION.md, section "Beezer"); `ExcludeHeaderFilterRegex` needs 19 or newer |
| codespell | 2.4.3 (pinned) | 2.4.3, CI (job `Format, spelling and submodules`) and locally | Pinned by hash in `.github/requirements.txt`; the template found 2.3 as the lower bound (inline `codespell:ignore`) |
| AddressSanitizer, UBSan (preset `asan`) | GCC 13 | CI 13.3.0 (job `Preset asan`), locally 13.3.0 | The compiler's own sanitizers |
| libFuzzer (preset `fuzz`) | Clang 20 | 20.1.2 (Ubuntu: `libclang-rt-20-dev`), CI (workflow `Fuzz`) and locally | The version the Fuzz workflow uses; GCC has no libFuzzer, its test runs replay the corpus instead |
| CodeQL | the action's pinned release | workflow `CodeQL` (`github/codeql-action`, pinned by SHA) | Analyzes C++ and the workflows |
| OpenSSF Scorecard | the action's pinned release | workflow `Scorecard` | – |

## Documentation tools

The docs site (preset `docs`, `.github/workflows/docs.yml`). The Python tools
are pinned by hash in `.github/docs-requirements.txt` (generated from
`.github/docs-requirements.in`); CI uses exactly those versions.

| Tool | Supported | Tested | Lower bound because |
| --- | --- | --- | --- |
| Doxygen | 1.9.8 or newer | CI 1.9.8 (Ubuntu package 1.9.8+ds-2ubuntu0.1), locally 1.9.8 | Not determined below; `libbeezer/cmake/libbeezer-api-docs.cmake` asks for 1.9.8 |
| gcovr | 8.8 (pinned) | CI 8.8 | Reads the coverage notes through the `gcov` of the compiler that wrote them (`gcov-13` for GCC 13) |
| MkDocs | 1.6.1 (pinned) | CI and locally 1.6.1 | – |
| MkDocs Material | 9.8.2 (pinned), until its end of life (2027-05-05) | CI and locally 9.8.2 | Builds and publishes the site from `mkdocs.yml` (with the hook `.github/scripts/mkdocs_links.py`) |

## Archive programs

Beezer does not unpack archives itself; it calls the system's programs. The
archiver tests run them and skip a format whose programs are missing
(README).

| Format | Program (Ubuntu package) | Tested | Notes |
| --- | --- | --- | --- |
| zip | `zip`, `unzip`, `zipnote` (`zip`, `unzip`) | Zip 3.0, UnZip 6.00; CI and locally | |
| tar, gzip, bzip2, xz | `tar`, `gzip`, `bzip2`, `xz` | GNU tar 1.35, gzip 1.12, bzip2 1.0.8, XZ Utils 5.4.5; CI and locally | |
| 7z | `7za` (`7zip`) | 7-Zip 23.01; CI and locally | 7-Zip 23 names its files only with `-bb1` and converts times with today's UTC offset; Beezer lists in UTC. p7zip is no longer in Ubuntu |
| lha | `lha` (`lhasa`) | lhasa 0.4.0; CI and locally | Lists, tests and extracts only: with it, Beezer offers no lha creation, adding or deleting |
| rar | `unrar` (`unrar`, multiverse) | 7.0.7 in CI; not installed locally (the rar tests are skipped) | Extracts only; Beezer creates no rar archives |

## Desktop integration

| Tool | Supported | Tested | Used for |
| --- | --- | --- | --- |
| desktop-file-validate (`desktop-file-utils`) | Ubuntu 24.04's | 0.27; CI and locally | The installation test checks the installed `.desktop` file ([beezer/data/desktop](../beezer/data/desktop/README.md)) |
| appstreamcli (`appstream`) | Ubuntu 24.04's | 1.0.2 locally; CI installs Ubuntu 24.04's package | The same test checks the AppStream metadata |

## Release

| Tool | Version | Used for |
| --- | --- | --- |
| slsa-github-generator | v2.1.0 (referenced by tag, as SLSA requires) | The signed provenance of the release assets (`release.yml`) |
| slsa-verifier | any current release | Checking a downloaded asset against its provenance ([RELEASE.md](RELEASE.md)) |

## IDEs

Not tested here. `.clangd` points clangd to the `dev` preset's
`compile_commands.json`; any IDE that reads CMake presets of schema 6 (for
example CLion, or VS Code with CMake Tools 1.17 or newer) can use the presets.

## Platforms

| Platform | Status |
| --- | --- |
| Linux (Ubuntu 24.04.5 LTS) | tested, CI and locally |
| macOS, Windows | not supported yet (the port starts on Linux) |

## Changing a version

Run every check in the README (presets `ci`, `multi`, `dev`, `shared`,
`asan`, `tidy`, `docs`, `fuzz`, the formatting check and `codespell`) and the standalone build against
an installation, then update this file. For the archive programs, run the
archiver tests (`ctest --preset dev -R Archiver`) with the new program. For
Git, also run the recipes in [THIRD_PARTY.md](THIRD_PARTY.md); for vcpkg, the
recipes in [VCPKG.md](VCPKG.md).
