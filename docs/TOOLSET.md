# Toolset

Supported versions of the toolchain. *Supported* means: the workspace
configures, builds, tests and passes every check with that version. The
versions in the *Tested* column were run against the template
cmake-canonical on Ubuntu 24.04.5 LTS in December 2026; where Beezer needs
more, its row says so and names the CI job that checks it (Beezer locally:
GCC 13.3.0, Clang 20.1.2, clang-tidy 20.1.2, Doxygen 1.9.8, CMake 4.5.1).
A lower bound is given with the reason a test showed for it.

## Build tools

| Tool | Supported | Tested | Lower bound because |
| --- | --- | --- | --- |
| CMake | 3.28 or newer (policies up to 4.4) | 3.28.3, 3.30.0, 4.4.5, 4.5.1 | `cmake_minimum_required(VERSION 3.28...4.4)`; C++ modules without experimental flags |
| CMake for the `tidy` preset | 3.30 or newer | 3.28.3 (fails), 3.29.6 (fails), 3.30.0, 4.4.5, 4.5.1 | Before 3.30, `GenerateExportHeader` writes `#if 0` without `NOLINT`, which clang-tidy reports |
| CMake presets schema | 6 | 6 | Workflow presets (`cmake --workflow`) |
| Ninja | 1.11 or newer | 1.11.1 | C++ module scanning needs Ninja 1.11 |
| Git | 2.14 or newer, with current security fixes | 2.43.0 (Ubuntu package 1:2.43.0-1ubuntu7.4) | Release notes, not tested: `shallow` in `.gitmodules` since 2.10, `submodule.recurse` since 2.14 |
| vcpkg | tested version only | tool 2026-11-30, registry commit `0e54c56` (2026-12-05) | Not determined; see [VCPKG.md](VCPKG.md) |

Git and submodules: recursive clones had a critical vulnerability
(CVE-2024-32002), fixed upstream in 2.39.4, 2.40.2, 2.41.1, 2.42.2, 2.43.4,
2.44.1 and 2.45.1. Distributions backport such fixes without changing the
upstream version (Ubuntu 24.04: from package 1:2.43.0-1ubuntu7.1), so check the
package version, not only `git --version`. Rules and recipes for submodules:
[THIRD_PARTY.md](THIRD_PARTY.md).

The source archive of a release with submodules
(`.github/scripts/source-archive.sh`) needs more than that:

- Git 2.19 or newer: the script uses `$displaypath` of
  `git submodule foreach`, documented in 2.19 and not yet in 2.14; the
  versions in between were not checked, and only 2.43 was tested;
- GNU tar for `--concatenate` (tested: 1.35), and `realpath -m` from GNU
  coreutils (tested: 9.4).

Ubuntu, the tested platform ([Platforms](#platforms)), ships both.

## Compilers

| Compiler | Supported | Tested | Notes |
| --- | --- | --- | --- |
| GCC | 13, 14 | 13.3.0, 14.2.0; Beezer: CI (jobs `Linux (gcc-13)`, `Linux (gcc-14)`) | Beezer uses no C++ modules: the presets switch the scan off (`CMAKE_CXX_SCAN_FOR_MODULES=OFF`, as NewGUI) |
| Clang | 19, 20 | Beezer: CI (jobs `Linux (clang-19)`, `Linux (clang-20)`) | NewGUI needs Clang 19: 17 and 18 have no `std::expected` with GNU's standard library. Without the module scan, `clang-scan-deps` is not needed |
| MSVC | not supported | – | Presets use GCC/Clang flags; see README, *IDE notes* |

## Code quality tools

| Tool | Supported | Tested | Lower bound because |
| --- | --- | --- | --- |
| clang-tidy | 20 | Beezer: 20.1.2, CI (preset `tidy`) and locally | The version Beezer's code is free of findings with (NewGUI's `.clang-tidy`, CONVENTION.md, section "Beezer") |
| codespell | 2.3 or newer | 2.3.0, 2.4.3 | 2.2.6 does not know the inline `codespell:ignore` comment |
| clangd | 18 | 18.1.3 | – |
| ccache (optional) | – | 4.9.1 | Only used through a user preset |
| libFuzzer (preset `fuzz`) | Clang 20 | 20.1.2 (Ubuntu: `libclang-rt-20-dev`) | The version the Fuzz workflow uses; GCC has no libFuzzer, its test runs replay the corpus instead |

## Documentation tools

The docs site (preset `docs`, `.github/workflows/docs.yml`). The Python tools
are pinned by hash in `.github/docs-requirements.txt` and
`.github/mkdocs-requirements.txt`; CI uses exactly those versions.

| Tool | Supported | Tested | Lower bound because |
| --- | --- | --- | --- |
| Doxygen | 1.9.8 or newer | 1.9.8 | Not determined below; 1.9.8 is the Ubuntu 24.04 package CI uses, and `libbeezer/cmake/libbeezer-api-docs.cmake` asks for it |
| gcovr | pinned version | 8.9 | Reads the coverage notes through the `gcov` of the compiler that wrote them (`gcov-13` for GCC 13) |
| Zensical | pinned version | 0.1.5 | Builds and publishes the site from `mkdocs.yml` |
| MkDocs Material | pinned version, until its end of life (2027-05-05) | 9.8.2 | Builds the same `mkdocs.yml` as a check only |

## IDEs

Documented by the vendors, not tested here.

| IDE | Status | Notes |
| --- | --- | --- |
| CLion | usable | Preset versions 2 to 10, configure and build presets only |
| VS Code with CMake Tools | 1.17 or newer | Preset version 6 including workflow presets |
| Visual Studio | not supported | Documented preset schema up to version 5; no MSVC presets |

Details: README, *IDE notes*.

## Platforms

| Platform | Status |
| --- | --- |
| Linux (Ubuntu 24.04.5 LTS) | tested |
| macOS | not tested |
| Windows | not tested |

## Changing a version

Run every check in README, *Usage* (presets `ci`, `multi`, `dev`, `shared`,
`asan`, `tidy`, `docs`, `fuzz`, the formatting check and `codespell`) and the standalone build
against an installation, then update this file. For Git, also run the recipes
in [THIRD_PARTY.md](THIRD_PARTY.md) against a test server; for vcpkg, the
recipes in [VCPKG.md](VCPKG.md).
