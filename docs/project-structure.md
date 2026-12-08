# Project structure at a glance

A CMake workspace of independent packages in the layout of
[P1204R0](https://wg21.link/P1204R0) (Canonical Project Structure), taken
from the template
[cmake-canonical](https://github.com/dirkjink/cmake-canonical). This page is
the short version. The rules for the code and Beezer's deviations from the
template are in
[CONVENTION.md](https://github.com/dirkjink/Beezer/blob/master/CONVENTION.md)
(section "Beezer"), the reasons behind the layout in the
[CMake structure guide](cmake-project-structure-p1204r0-guide.md).

## Layout

```
Beezer/
├── CMakeLists.txt             # composes the packages; carries the release version
├── CMakePresets.json          # build policy: warnings, -Werror, static/shared, sanitizers
├── vcpkg.json                 # the dependencies of all packages, test dependencies in the feature tests
├── vcpkg-configuration.json   # baseline of the registry, overlay ports from external/NewGUI
├── external/NewGUI/           # submodule: NewGUI, only its package libngui is built
├── libhaiku_kits/             # library package: Haiku's Storage and Support Kits
│   ├── headers/               # Haiku's header tree (<Entry.h>, <String.h>)
│   ├── src/                   # Haiku's sources, with Beezer's changes
│   └── tests/                 # functional tests (libhaiku_kits-tests.<Name>)
├── libbeezer/                 # library package: the core, beezer::beezer
│   ├── CMakeLists.txt         # lists every source and header
│   ├── libbeezer/             # sources and headers side by side = include prefix
│   │   ├── archiver.hpp       # #include <libbeezer/archiver.hpp>
│   │   ├── archiver.cpp
│   │   ├── archiver.test.cpp  # unit test next to the code
│   │   └── archivers/         # the archivers, internal (FILE_SET private)
│   │       ├── zip_archiver.cpp
│   │       └── zip_archiver.fuzz.cpp   # fuzz target next to the code
│   ├── fuzz/                  # scaffolding of the fuzz targets, corpora in fuzz/corpus/<target>/
│   ├── tests/                 # test data and helpers of the unit tests
│   ├── cmake/                 # package configuration, API reference
│   └── docs/                  # main page of the API reference
├── beezer/                    # program package: the program beezer
│   ├── beezer/                # windows as the OBJECT library beezer_objects, main.cpp
│   │   ├── main_window.cpp
│   │   ├── main_window.test.cpp
│   │   └── RegExString/       # Open Tracker's regular expressions, own license
│   ├── data/                  # desktop file, icons, images, manual (HTML)
│   ├── tests/                 # installation test, test helpers, snapshots
│   └── cmake/                 # installation (component beezer)
├── docs/                      # project documents, sources of the docs site
└── build/<preset>/            # everything a build creates; ignored
```

## Rules in brief

- **The package is the unit.** It holds one library or one program, has its
  own `project()`, and configures, builds, tests and installs on its own. The
  dependencies: `libbeezer` builds on `libngui` and `libhaiku_kits`, the
  program `beezer` on `libbeezer`.
- **Includes always with the package prefix**, also inside the package:
  `#include <libbeezer/archiver.hpp>`, `#include <beezer/main_window.hpp>`,
  `#include <libngui/Window.hpp>`. Haiku's code keeps its own paths
  (`#include <Entry.h>`), so that it stays comparable with Haiku.
- **File sets decide visibility:** public headers in `FILE_SET HEADERS`,
  generated ones (`libbeezer/export.hpp`, `libbeezer/version.hpp`) in
  `generated`, internal ones (the archivers) in `private`, which is never
  installed. What is not installed is not API.
- **Names:** target `libbeezer`, file `libbeezer.a`, export and alias
  `beezer::beezer`; target `libhaiku_kits`, alias `haiku_kits::haiku_kits`.
  Options `LIBBEEZER_*`, export macro `LIBBEEZER_EXPORT` (hidden
  visibility). File names follow the class in PascalCase, the names in the
  code Haiku's style, without a namespace.
- **Packages know each other only by export name:**
  `if(NOT TARGET beezer::beezer) find_package(libbeezer ...)`. The same code
  then works in the workspace and against an installation (job
  `standalone`).
- **Build policy lives in the presets, not in the packages' CMake files:** no
  warning flags, no `-Werror`, no `CMAKE_CXX_STANDARD` (C++23 through
  `target_compile_features`, as NewGUI requires).
- **Tests:**
  - unit tests are `*.test.cpp` next to the code, one test program per file,
    named after its path (`libbeezer.archiver.test`,
    `beezer.main_window.test`); the window tests compare snapshots from
    `beezer/tests/snapshots/`;
  - functional tests use only the public API: Haiku's kits in
    `libhaiku_kits/tests/`, the installation of the program in
    `beezer/tests/installation/`;
  - the archivers read the output of outside programs and therefore each
    have a target `*.fuzz.cpp` with `LLVMFuzzerTestOneInput`; it runs in every
    test run as a regression over its corpus and nightly with libFuzzer;
  - every test opens with a rationale block (*What is tested*, *Success
    criteria*, *Why it matters*), from which the page
    [Test evidence](tests/test-evidence.md) is generated.
- **Dependencies** come from vcpkg (manifest in the root) and reach a package
  only through `find_package` ([vcpkg](VCPKG.md)).
- **Submodules:** only `external/NewGUI`, with a relative URL and added only
  by the workspace. Unlike the template, it stays on a commit of `main` until
  NewGUI's next release ([THIRD_PARTY.md](THIRD_PARTY.md)). No changes inside
  it; the workspace checks it neither against the conventions nor with its
  warnings.
- **Foreign code in the tree:** Haiku's code in `libhaiku_kits` and Open
  Tracker's code in `beezer/beezer/RegExString` keep their style; the
  formatter and clang-tidy skip both, codespell skips Haiku's code, compiler
  warnings skip neither.

## Presets

| Preset | For |
| --- | --- |
| `dev` | daily work: Debug, static, unit and functional tests |
| `ci` | Release, warnings as errors, as a workflow: `cmake --workflow --preset ci` |
| `package` | the program as it ships: Release, stripped, without tests |
| `shared` | shared libraries: exports and RPATH |
| `multi` | Debug and Release in one tree |
| `tidy` | clang-tidy on every compiled file |
| `asan` | AddressSanitizer + UndefinedBehaviorSanitizer |
| `docs` | coverage, test report and API reference for the docs site |
| `fuzz` | fuzz targets as libFuzzer programs (Clang only) |

```sh
git submodule update --init --recursive
export VCPKG_ROOT=~/vcpkg
cmake --workflow --preset ci
cmake --preset tidy && cmake --build --preset tidy
clang-format --dry-run --Werror $(git ls-files '*.hpp' '*.cpp')   # formatting check
```

A build directory from before this layout breaks configuring
(`configure_file … Not a directory`); then delete `build/`.

## Adding code

- **A source or header:** list it in the package's `CMakeLists.txt`; no
  `file(GLOB)`. A unit test gets its line `libbeezer_add_unit_test()` or
  `beezer_add_unit_test()`, a fuzz target `libbeezer_add_fuzz_target()`.
- **An archiver:** sources in `libbeezer/libbeezer/archivers/`, as `private`
  headers, a factory function in the list in `archivers.cpp`; with a fuzz
  target and corpus.
- **A package:** follow the checklist at the end of the
  [CMake structure guide](cmake-project-structure-p1204r0-guide.md#checklist-for-a-new-package).
