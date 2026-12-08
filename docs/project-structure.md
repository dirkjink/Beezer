# Project structure at a glance

A CMake workspace of independent packages in the layout of P1204R0
(Canonical Project Structure). This page is the short version; the reasons
and the tests behind every rule are in the
[CMake structure guide](cmake-project-structure-p1204r0-guide.md), the rules
for the code in
[CONVENTION.md](https://github.com/dirkjink/Beezer/blob/master/CONVENTION.md).

## Layout

```
workspace/
├── CMakeLists.txt          # composes the packages, nothing else
├── CMakePresets.json       # all build policy: warnings, -Werror, static/shared, sanitizers
├── vcpkg.json              # the dependencies of all packages
├── libbeezer/               # library package
│   ├── CMakeLists.txt      # lists every source and header
│   ├── libbeezer/           # sources and headers side by side = include prefix
│   │   ├── beezer.hpp       # #include <libbeezer/beezer.hpp>
│   │   ├── beezer.cpp
│   │   ├── beezer.test.cpp  # unit test next to the code
│   │   ├── core/           # public sub-area: namespace beezer::core
│   │   ├── details/        # installed, but no API promise
│   │   └── private/        # never installed
│   └── tests/              # functional tests, a project of their own
├── beezer/                  # program package: main() + OBJECT library
├── third_party/<name>/     # git submodule: foreign code, pinned to a release tag
├── external/<name>/        # git submodule: an own repository, pinned to a release tag
└── build/<preset>/         # everything a build creates; ignored
```

## Rules in brief

- **The package is the unit.** It holds one library or one program, has its
  own `project()`, and configures, builds, tests and installs on its own.
- **Includes always with the package prefix**, also inside the package:
  `#include <libbeezer/core/text.hpp>`.
- **File sets decide visibility:** public headers in `FILE_SET HEADERS`,
  generated ones in `generated`, internal ones in `private`, which is never
  installed. What is not installed is not API.
- **Names:** target `libbeezer`, file `libbeezer.a`, export and alias
  `beezer::beezer`, macros `LIBBEEZER_*`, namespace `beezer`; a program uses a
  namespace of its own (`beezer_app`).
- **Packages know each other only by export name:**
  `if(NOT TARGET beezer::beezer) find_package(libbeezer ...)`. The same code then
  works in the workspace and against an installation.
- **Build policy lives in presets, never in a package `CMakeLists.txt`:** no
  warning flags, no `-Werror`, no `CMAKE_CXX_STANDARD`
  (`target_compile_features` instead).
- **Tests:**
  - unit tests are `*.test.cpp` next to the code, one executable each; for
    libraries they run in static builds;
  - functional tests in `tests/` use only the public API and also run
    against the installation;
  - code that processes outside data gets a `*.fuzz.cpp` target;
  - every test opens with a rationale block (*What is tested*, *Success
    criteria*, *Why it matters*).
- **Dependencies** come from vcpkg (manifest in the root) and reach a
  package only through `find_package`.
- **Submodules** live in `third_party/<name>` (foreign code) or
  `external/<name>` (own repositories used at a release), are pinned to a
  release tag and are added only by the workspace root. No changes inside
  them; this workspace does not check them against the conventions or
  with its warnings. A repository
  developed together with this one is a package here, not a submodule
  ([THIRD_PARTY.md](THIRD_PARTY.md)).

## Presets

| Preset | For |
| --- | --- |
| `dev` | daily work, clangd (`.clangd` points here) |
| `ci` | Release, warnings as errors, as a workflow: `cmake --workflow --preset ci` |
| `shared` | shared libraries: exports and RPATH |
| `multi` | Debug and Release in one tree |
| `tidy` | clang-tidy on every file |
| `asan` | AddressSanitizer + UndefinedBehaviorSanitizer |
| `docs` | coverage, test report and API reference for the docs site |
| `fuzz` | libFuzzer targets (Clang) |

```sh
export VCPKG_ROOT=~/vcpkg
cmake --workflow --preset ci
cmake --preset tidy && cmake --build --preset tidy
```

## Adding code

- **A source or header:** list it in the package `CMakeLists.txt`; no
  `file(GLOB)`.
- **A subdirectory:** sources are listed in the package's
  `CMakeLists.txt`. A subdirectory gets a `CMakeLists.txt` of its own only
  if it is added conditionally. It opens a nested namespace only if it is a
  public part of the API, and only one level deep.
- **A package:** follow the checklist at the end of the
  [CMake structure guide](cmake-project-structure-p1204r0-guide.md#checklist-for-a-new-package).
